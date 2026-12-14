#include "pack.h"
#include "download.h"
#include "files.h"
#include "fds_ext_http.h"
#include "json/json.h"
#include <stdlib.h>
#include <string.h>

// Read pack.json, check the installed files, download what is missing or
// changed, delete what the pack no longer ships and finally remember the
// installed pack.json.

#define STATE_DIR     ".goldensquad"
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

// Relative, '/' separated, without empty, "." or ".." parts: a pack can only
// ever write inside the game folder.
static bool valid_path(SV path)
{
    if (path.count == 0 || path.count >= PATH_CAP)
        return false;
    usize start = 0;
    for (usize i = 0; i <= path.count; i++)
    {
        if (i < path.count && path.data[i] != '/')
        {
            const u8 c = (u8)path.data[i];
            if (c < 0x20 || c == '\\' || c == ':')
                return false;
            continue;
        }
        const SV part = {.count = i - start, .data = path.data + start};
        if (part.count == 0 || sv_eq(part, SV(".")) || sv_eq(part, SV("..")))
            return false;
        start = i + 1;
    }
    return true;
}

static bool valid_sha1(SV sha)
{
    if (sha.count != SHA1_HEX_SIZE - 1)
        return false;
    for (usize i = 0; i < sha.count; i++)
        if (!((sha.data[i] >= '0' && sha.data[i] <= '9') || (sha.data[i] >= 'a' && sha.data[i] <= 'f')))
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
              copy_auth_server(pack->info.auth, sizeof(pack->info.auth), json_get_string(&doc.root, "auth", ""));
    if (ok && files->as.array.count > 0)
        pack->files = fds_alloc(files->as.array.count * sizeof(PackFile));

    for (usize i = 0; ok && i < files->as.array.count; i++)
    {
        const JsonValue *entry = json_array_at_c(files, i);
        const SV path = json_get_string(entry, "path", "");
        const SV sha = json_get_string(entry, "sha1", "");
        const f64 size = json_get_number(entry, "size", -1);
        ok = valid_path(path) && valid_sha1(sha) && size >= 0;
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
        if (!strcmp(pack->files[i].path, path))
            return &pack->files[i];
    return NULL;
}

static bool pack_mirrors(const Pack *pack, const char *path)
{
    for (usize i = 0; i < pack->mirror.size; i++)
    {
        const usize len = strlen(pack->mirror.data[i]);
        if (!strncmp(path, pack->mirror.data[i], len) && path[len] == '/')
            return true;
    }
    return false;
}

// Install steps
// ================================================================================================================

// The pack's files sit in minecraft/ beside pack.json.
static bool file_url(char *out, usize cap, const char *pack_url, const char *path)
{
    const char *slash = strrchr(pack_url, '/');
    if (!slash)
        return false;
    s32 n = snprintf(out, cap, "%.*sminecraft/", (s32)(slash + 1 - pack_url), pack_url);
    if (n <= 0 || (usize)n >= cap)
        return false;
    usize len = (usize)n;
    static const char hex[] = "0123456789ABCDEF";
    for (const u8 *c = (const u8 *)path; *c; c++)
    {
        const bool plain = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') ||
                           *c == '-' || *c == '_' || *c == '.' || *c == '~' || *c == '/';
        if (len + 4 > cap)
            return false;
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
    return true;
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
        const PackFile *file = &pack->files[i];
        char local[PATH_CAP], remote[4096];
        if (!files_join(local, sizeof(local), game_dir, file->path) ||
            !file_url(remote, sizeof(remote), url, file->path))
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
    char local[PATH_CAP];
    if (!files_join(local, sizeof(local), game_dir, path) || fds_file_exists(local) != 0)
        return;
    fds_log(FINFO, "Removing %s, the pack no longer ships it", path);
    if (fds_file_delete_force(local) != 0)
        fds_log(FWARN, "Could not remove %s", local);
}

static void remove_stale(const char *game_dir, const Pack *pack, const Pack *installed)
{
    for (usize i = 0; i < installed->count; i++)
        if (!pack_find(pack, installed->files[i].path))
            remove_file(game_dir, installed->files[i].path);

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

static bool fetch_pack(const char *url, void **data, usize *size, Task *task)
{
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
        return task_fail(task, "Could not start a network connection");
    FdsHttpOptions options = fds_http_options_default();
    options.user_agent = "GoldenSquad-Launcher";
    options.connect_timeout_ms = 15000;
    options.timeout_ms = 30000;
    options.max_download_size = PACK_MAX_SIZE;
    FdsHttpResponse response = fds_http_download_mem(http, url, data, size, &options);
    fds_http_context_destroy(http);
    if (response.result == FDS_HTTP_OK)
        return true;
    free(*data);
    *data = NULL;
    return task_fail(task, "Could not download the build: %s",
                     response.error[0] ? response.error : fds_http_result_string(response.result));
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
    void *data = NULL;
    usize size = 0;
    if (!fetch_pack(url, &data, &size, task))
        return false;
    Pack pack;
    const bool ok = pack_parse((SV){.count = size, .data = data}, &pack);
    free(data);
    if (!ok)
        return task_fail(task, "The build's pack.json is damaged");
    *info = pack.info;
    pack_free(&pack);
    return true;
}

bool pack_install(const char *url, const char *game_dir, PackInfo *info, Task *task)
{
    FDS_ASSERT(url && game_dir && info && task, "Invalid arguments to pack_install()");
    char state_dir[PATH_CAP], state_file[PATH_CAP], download_dir[PATH_CAP];
    if (!files_join(state_dir, sizeof(state_dir), game_dir, STATE_DIR) ||
        !files_join(state_file, sizeof(state_file), state_dir, "pack.json") ||
        !files_join(download_dir, sizeof(download_dir), state_dir, "download"))
        return task_fail(task, "The install folder path is too long");
    if (fds_dir_create_all(game_dir) != 0)
        return task_fail(task, "Could not create %s. Choose another install folder in the settings.", game_dir);

    task_stage(task, "Checking for build updates", 0, false);
    void *data = NULL;
    usize size = 0;
    if (!fetch_pack(url, &data, &size, task))
        return false;
    Pack pack, installed;
    if (!pack_parse((SV){.count = size, .data = data}, &pack))
    {
        free(data);
        return task_fail(task, "The build's pack.json is damaged");
    }
    read_installed(state_file, &installed);

    Downloads needed = {0};
    bool ok = plan(url, game_dir, &pack, &installed, &needed, task);
    if (ok)
    {
        task_stage(task, "Downloading the build", downloads_size(&needed), true);
        ok = downloads_run(&needed, download_dir, task);
    }
    if (ok)
    {
        remove_stale(game_dir, &pack, &installed);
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
