#include "pack.h"
#include "download.h"
#include "files.h"
#include "net.h"
#include "json/json.h"
#include <stdlib.h>
#include <string.h>

// Read pack.json, check the installed files, download what is missing or
// changed, delete what the pack no longer ships and finally remember the
// installed pack.json.

#define STATE_DIR     ".goldensquad"
#define PACK_FILE_MAX ((s64)1 << 40) // 1 TiB: larger "size" values are damage
#define PACK_MAX_SIZE (16 * 1024 * 1024)

typedef struct
{
    char *path; // relative to the game folder, '/' separated, owned
    s64 size;
    char sha1[SHA1_HEX_SIZE];
} PackFile;

typedef struct
{
    PackFile *files; // owned, fds_alloc
    usize count;
    StringArray mirror; // folders that must match the pack exactly
    PackInfo info;
} Pack;

// pack.json
// ================================================================================================================

// A path inside the game folder (files.h) that leaves the launcher's own
// STATE_DIR alone: the pack must not overwrite what it remembers.
static bool valid_path(SV path)
{
    const SV state = SV(STATE_DIR);
    if (path.count >= state.count && (path.count == state.count || path.data[state.count] == '/'))
    {
        char first[sizeof(STATE_DIR)];
        memcpy(first, path.data, state.count);
        first[state.count] = '\0';
        if (files_same_path(first, STATE_DIR))
            return false;
    }
    return files_valid_relative(path);
}

static bool valid_sha1(SV sha)
{
    // Lower case only: it is compared with the digest sha1_file() prints.
    if (sha.count != SHA1_HEX_SIZE - 1 || !sv_is_hex(sha))
        return false;
    for (usize i = 0; i < sha.count; i++)
        if (sha.data[i] >= 'A' && sha.data[i] <= 'F')
            return false;
    return true;
}

// Versions end up in file names and URLs, so only plain ones are accepted.
static bool copy_version(char *out, usize cap, SV version)
{
    if (version.count == 0 || version.count >= cap)
        return false;
    for (usize i = 0; i < version.count; i++)
    {
        const char c = version.data[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-'))
            return false;
    }
    memcpy(out, version.data, version.count);
    out[version.count] = '\0';
    return true;
}

// An http(s) URL without spaces or control characters. Trailing slashes go,
// so "<auth>/api/login" never has two. Missing means no accounts.
static bool copy_auth_server(char *out, usize cap, SV url)
{
    while (url.count > 0 && url.data[url.count - 1] == '/')
        url.count--;
    out[0] = '\0';
    if (url.count == 0)
        return true;
    if (url.count >= cap || !(sv_starts_with(url, SV("http://")) || sv_starts_with(url, SV("https://"))))
        return false;
    for (usize i = 0; i < url.count; i++)
    {
        const u8 c = (u8)url.data[i];
        if (c <= 0x20 || c >= 0x7F)
            return false;
    }
    memcpy(out, url.data, url.count);
    out[url.count] = '\0';
    return true;
}

// A UDP port, or 0 when the field is missing.
static bool copy_port(u16 *out, f64 port)
{
    if (port < 0 || port > 65535 || port != (f64)(s32)port)
        return false;
    *out = (u16)port;
    return true;
}

static void pack_free(Pack *pack)
{
    for (usize i = 0; i < pack->count; i++)
        fds_free(pack->files[i].path);
    fds_free(pack->files);
    sa_free(&pack->mirror);
    *pack = (Pack){0};
}

static bool pack_parse(SV text, Pack *pack)
{
    *pack = (Pack){0};
    Json doc = json_parse_sv(text);
    const JsonValue *files = doc.ok ? json_object_get_c(&doc.root, "files") : NULL;
    const JsonValue *mirror = doc.ok ? json_object_get_c(&doc.root, "mirror") : NULL;
    bool ok = json_is(files, JSON_ARRAY) && json_is(mirror, JSON_ARRAY) &&
              copy_version(pack->info.minecraft, sizeof(pack->info.minecraft),
                           json_get_string(&doc.root, "minecraft", "")) &&
              copy_version(pack->info.neoforge, sizeof(pack->info.neoforge),
                           json_get_string(&doc.root, "neoforge", "")) &&
              copy_auth_server(pack->info.auth, sizeof(pack->info.auth), json_get_string(&doc.root, "auth", "")) &&
              copy_port(&pack->info.discover, json_get_number(&doc.root, "discover", 0));
    if (ok && files->as.array.count > 0)
        pack->files = fds_alloc(files->as.array.count * sizeof(PackFile));

    for (usize i = 0; ok && i < files->as.array.count; i++)
    {
        const JsonValue *entry = json_array_at_c(files, i);
        const SV path = json_get_string(entry, "path", "");
        const SV sha = json_get_string(entry, "sha1", "");
        const f64 size = json_get_number(entry, "size", -1);
        // Whole bytes, and few enough that adding them all up cannot overflow.
        ok = valid_path(path) && valid_sha1(sha) && size >= 0 && size <= (f64)PACK_FILE_MAX && size == (f64)(s64)size;
        if (!ok)
            break;
        PackFile *file = &pack->files[pack->count++];
        *file = (PackFile){.path = sv_to_cstr(path), .size = (s64)size};
        memcpy(file->sha1, sha.data, sha.count);
    }
    for (usize i = 0; ok && i < mirror->as.array.count; i++)
    {
        const JsonValue *dir = json_array_at_c(mirror, i);
        ok = json_is(dir, JSON_STRING) && valid_path(dir->as.string);
        if (ok)
        {
            char *name = sv_to_cstr(dir->as.string);
            sa_push(&pack->mirror, name);
            fds_free(name);
        }
    }

    json_free(&doc);
    if (!ok)
        pack_free(pack);
    return ok;
}

static const PackFile *pack_find(const Pack *pack, const char *path)
{
    for (usize i = 0; i < pack->count; i++)
        if (files_same_path(pack->files[i].path, path))
            return &pack->files[i];
    return NULL;
}

static bool pack_mirrors(const Pack *pack, const char *path)
{
    for (usize i = 0; i < pack->mirror.size; i++)
    {
        const usize len = strlen(pack->mirror.data[i]);
        if (files_same_prefix(path, pack->mirror.data[i], len) && path[len] == '/')
            return true;
    }
    return false;
}

// Install steps
// ================================================================================================================

// The pack's files sit in minecraft/ beside pack.json.
static const char *file_url(const char *pack_url, const char *path)
{
    static const char folder[] = "minecraft/";
    const char *slash = strrchr(pack_url, '/');
    if (!slash)
        return NULL;
    const usize base = (usize)(slash + 1 - pack_url);
    // Room for every byte of the path as "%XX".
    char *out = temp_buf(base + sizeof(folder) + 3 * strlen(path));
    if (!out)
        return NULL;
    memcpy(out, pack_url, base);
    memcpy(out + base, folder, sizeof(folder) - 1);
    usize len = base + sizeof(folder) - 1;
    static const char hex[] = "0123456789ABCDEF";
    for (const u8 *c = (const u8 *)path; *c; c++)
    {
        const bool plain = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') ||
                           *c == '-' || *c == '_' || *c == '.' || *c == '~' || *c == '/';
        if (plain)
            out[len++] = (char)*c;
        else
        {
            out[len++] = '%';
            out[len++] = hex[*c >> 4];
            out[len++] = hex[*c & 15];
        }
    }
    out[len] = '\0';
    return out;
}

static bool needs_download(const char *local, const PackFile *file, const Pack *pack, const Pack *installed)
{
    if (fds_file_exists(local) != 0)
        return true;
    // A player's own change to a config stays until the pack changes that file.
    const PackFile *before = pack_find(installed, file->path);
    if (!pack_mirrors(pack, file->path) && before && !strcmp(before->sha1, file->sha1))
        return false;
    char sha[SHA1_HEX_SIZE];
    return (s64)fds_get_file_size(local) != file->size || !sha1_file(local, sha) || strcmp(sha, file->sha1) != 0;
}

// Lists the files to download. Progress counts bytes: hashing a large mod
// takes long while an unchanged config is skipped at once, so counting files
// would stall and then jump.
static bool plan(const char *url, const char *game_dir, const Pack *pack, const Pack *installed, Downloads *out,
                 Task *task)
{
    s64 total = 0;
    for (usize i = 0; i < pack->count; i++)
        total += pack->files[i].size;
    task_stage(task, "Checking build files", total, true);
    for (usize i = 0; i < pack->count; i++)
    {
        if (task_cancelled(task))
            return false;
        TEMP_SCOPE();
        const PackFile *file = &pack->files[i];
        const char *local = files_temp_path("%s/%s", game_dir, file->path);
        const char *remote = file_url(url, file->path);
        if (!local || !remote)
            return task_fail(task, "The path of %s is too long", file->path);
        task_item(task, file->path);
        if (needs_download(local, file, pack, installed))
            downloads_add(out, remote, local, file->size, file->sha1, false);
        task_add(task, file->size);
    }
    return true;
}

static void remove_file(const char *game_dir, const char *path)
{
    TEMP_SCOPE();
    const char *local = files_temp_path("%s/%s", game_dir, path);
    if (!local || fds_file_exists(local) != 0)
        return;
    fds_log(FINFO, "Removing %s, the pack no longer ships it", path);
    if (fds_file_delete_force(local) != 0)
        fds_log(FWARN, "Could not remove %s", local);
}

// Files the last install had and this pack no longer ships go before
// anything is downloaded: a new file may need their place (a file that
// became a folder, or a folder that became a file).
static void remove_dropped(const char *game_dir, const Pack *pack, const Pack *installed)
{
    for (usize i = 0; i < installed->count; i++)
        if (!pack_find(pack, installed->files[i].path))
            remove_file(game_dir, installed->files[i].path);
}

// Mirrored folders keep only what the pack ships, once it is all in place.
static void remove_stale(const char *game_dir, const Pack *pack)
{
    for (usize i = 0; i < pack->mirror.size; i++)
    {
        StringArray found zeroe;
        files_collect(game_dir, pack->mirror.data[i], &found);
        for (usize j = 0; j < found.size; j++)
            if (!pack_find(pack, found.data[j]))
                remove_file(game_dir, found.data[j]);
        sa_free(&found);
    }
}

// Downloads the pack.json at `url` into `text` (free() it after use) and
// reads it into `pack` (pack_free() it after use).
static bool fetch_pack(const char *url, Pack *pack, void **text, usize *size, Task *task)
{
    char error[256];
    if (!net_fetch(url, PACK_MAX_SIZE, text, size, error, sizeof(error)))
        return task_fail(task, "Could not download the build: %s", error);
    if (pack_parse((SV){.count = *size, .data = *text}, pack))
        return true;
    free(*text);
    *text = NULL;
    return task_fail(task, "The build's pack.json is damaged");
}

static void read_installed(const char *state_file, Pack *installed)
{
    char *text = NULL;
    usize size = 0;
    *installed = (Pack){0};
    if (fds_file_exists(state_file) != 0 || !fds_read_entire_file(state_file, &text, &size))
        return;
    // A damaged record only means every file gets checked again.
    if (!pack_parse((SV){.count = size, .data = text}, installed))
        fds_log(FWARN, "Ignoring damaged %s", state_file);
    fds_free(text);
}

bool pack_info(const char *url, PackInfo *info, Task *task)
{
    FDS_ASSERT(url && info && task, "Invalid arguments to pack_info()");
    Pack pack;
    void *data = NULL;
    usize size = 0;
    if (!fetch_pack(url, &pack, &data, &size, task))
        return false;
    *info = pack.info;
    pack_free(&pack);
    free(data);
    return true;
}

bool pack_install(const char *url, const char *game_dir, PackInfo *info, Task *task)
{
    FDS_ASSERT(url && game_dir && info && task, "Invalid arguments to pack_install()");
    TEMP_SCOPE();
    const char *state_dir = files_temp_path("%s/%s", game_dir, STATE_DIR);
    const char *state_file = files_temp_path("%s/%s/pack.json", game_dir, STATE_DIR);
    const char *download_dir = files_temp_path("%s/%s/download", game_dir, STATE_DIR);
    if (!state_dir || !state_file || !download_dir)
        return task_fail(task, "The install folder path is too long");
    if (fds_dir_create_all(game_dir) != 0)
        return task_fail(task, "Could not create %s. Choose another install folder in the settings.", game_dir);

    task_stage(task, "Checking for build updates", 0, false);
    Pack pack, installed;
    void *data = NULL;
    usize size = 0;
    if (!fetch_pack(url, &pack, &data, &size, task))
        return false;
    read_installed(state_file, &installed);

    remove_dropped(game_dir, &pack, &installed);
    Downloads needed = {0};
    bool ok = plan(url, game_dir, &pack, &installed, &needed, task);
    if (ok)
    {
        task_stage(task, "Downloading the build", downloads_size(&needed), true);
        ok = downloads_run(&needed, download_dir, task);
    }
    if (ok)
    {
        remove_stale(game_dir, &pack);
        if (fds_dir_create_all(state_dir) != 0 || !fds_file_write_bytes(state_file, data, size))
            fds_log(FWARN, "Could not save %s, the next start checks every file again", state_file);
        fds_log(FINFO, "Build up to date in %s: %zu files, %zu downloaded", game_dir, pack.count, needed.count);
        *info = pack.info;
    }

    downloads_free(&needed);
    pack_free(&installed);
    pack_free(&pack);
    free(data);
    return ok;
}
