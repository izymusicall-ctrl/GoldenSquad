#include "minecraft.h"
#include "download.h"
#include "version.h"
#include "fds_ext_http.h"
#include "FdsJson/fds_json.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define VERSION_LIST "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
#define JAVA_LIST    "https://launchermeta.mojang.com/v1/products/java-runtime/2ec0cc96c44e5a76b9c8b7c39df7210883d12871/all.json"
#define ASSETS_URL   "https://resources.download.minecraft.net"
#define NEOFORGE_URL "https://maven.neoforged.net/releases/net/neoforged/neoforge"
#define JSON_MAX_SIZE (32 * 1024 * 1024)

#ifdef _WIN32
#define OS_NAME       "windows"
#define JAVA_PLATFORM "windows-x64"
#define JAVA_BINARY   "bin/javaw.exe" // no console window
#define PATH_LIST_SEP ";"
#else
#define OS_NAME       "linux"
#define JAVA_PLATFORM "linux"
#define JAVA_BINARY   "bin/java"
#define PATH_LIST_SEP ":"
#endif

typedef struct
{
    const GameSetup *setup;
    char shared[PATH_CAP];  // <root>/minecraft
    char runtime[PATH_CAP]; // <root>/runtime
    char temp[PATH_CAP];    // <root>/minecraft/.goldensquad, launcher scratch space
    char neoforge_id[64];   // "neoforge-21.1.268", the name NeoForge installs itself under
} Dirs;

static bool pathf(char *out, usize cap, const char *fmt, ...) FDS_PRINTF_FMT(3, 4);
static bool pathf(char *out, usize cap, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    s32 n = vsnprintf(out, cap, fmt, args);
    va_end(args);
    return n > 0 && (usize)n < cap;
}

static bool dirs_make(Dirs *d, const GameSetup *setup, Task *task)
{
    *d = (Dirs){.setup = setup};
    if (!pathf(d->shared, sizeof(d->shared), "%s/minecraft", setup->root) ||
        !pathf(d->runtime, sizeof(d->runtime), "%s/runtime", setup->root) ||
        !pathf(d->temp, sizeof(d->temp), "%s/.goldensquad", d->shared) ||
        !pathf(d->neoforge_id, sizeof(d->neoforge_id), "neoforge-%s", setup->neoforge))
        return task_fail(task, "The install folder path is too long");
    return true;
}

static void copy_sv(char *out, usize cap, SV sv)
{
    snprintf(out, cap, "%.*s", (s32)sv.count, sv.data);
}

// JSON files
// ================================================================================================================

static bool parse_json(SV text, const char *what, FdsJson *out, Task *task)
{
    *out = fds_json_parse_sv(text);
    if (out->ok)
        return true;
    fds_json_free(out);
    return task_fail(task, "%s is damaged", what);
}

static bool read_json(const char *path, const char *what, FdsJson *out, Task *task)
{
    char *text = NULL;
    usize size = 0;
    if (!fds_read_entire_file(path, &text, &size))
        return task_fail(task, "Could not read %s", path);
    bool ok = parse_json((SV){.count = size, .data = text}, what, out, task);
    fds_free(text);
    return ok;
}

// Reads JSON from `url` and keeps a copy at `cache`. A copy whose SHA-1 is
// `sha1` is used without asking the network at all, and without network any
// copy is used, so an installed game still starts offline.
static bool load_json(const char *url, const char *sha1, const char *cache, const char *what, FdsJson *out, Task *task)
{
    const bool cached = fds_file_exists(cache) == 0;
    char sha[SHA1_HEX_SIZE];
    if (cached && sha1 && sha1_file(cache, sha) && !strcmp(sha, sha1))
        return read_json(cache, what, out, task);

    void *data = NULL;
    usize size = 0;
    FdsHttpResponse response = {.result = FDS_HTTP_INIT_FAILED};
    FdsHttpContext *http = fds_http_context_create();
    if (http)
    {
        FdsHttpOptions options = fds_http_options_default();
        options.user_agent = "GoldenSquad-Launcher";
        options.connect_timeout_ms = 15000;
        options.timeout_ms = 60000;
        options.max_download_size = JSON_MAX_SIZE;
        response = fds_http_download_mem(http, url, &data, &size, &options);
        fds_http_context_destroy(http);
    }
    if (response.result != FDS_HTTP_OK)
    {
        fds_free(data);
        if (cached)
        {
            fds_log(FWARN, "Could not download %s, using the saved copy: %s", what, response.error);
            return read_json(cache, what, out, task);
        }
        return task_fail(task, "Could not download %s: %s", what,
                         response.error[0] ? response.error : fds_http_result_string(response.result));
    }
    if (sha1)
    {
        Sha1 hash;
        sha1_begin(&hash);
        sha1_update(&hash, data, size);
        sha1_end(&hash, sha);
        if (strcmp(sha, sha1) != 0)
        {
            fds_free(data);
            return task_fail(task, "%s arrived damaged, try again", what);
        }
    }
    if (fds_dir_create_parents(cache) != 0 || !fds_file_write_bytes(cache, data, size))
        fds_log(FWARN, "Could not save %s to %s", what, cache);
    bool ok = parse_json((SV){.count = size, .data = data}, what, out, task);
    fds_free(data);
    return ok;
}

// Version files
// ================================================================================================================

// A rule applies to an operating system, or to an optional feature such as
// demo mode or a custom window size. The launcher runs on x86-64 and turns no
// feature on, so rules naming an architecture or a feature never match.
static bool rule_matches(const FdsJsonValue *rule)
{
    const FdsJsonValue *os = fds_json_object_get_c(rule, "os");
    if (fds_json_is(os, FDS_JSON_OBJECT))
    {
        const SV name = fds_json_get_string(os, "name", "");
        if (name.count > 0 && !sv_eq(name, SV(OS_NAME)))
            return false;
        if (fds_json_get_string(os, "arch", "").count > 0)
            return false;
    }
    const FdsJsonValue *features = fds_json_object_get_c(rule, "features");
    return !fds_json_is(features, FDS_JSON_OBJECT) || features->as.object.count == 0;
}

static bool rules_allow(const FdsJsonValue *item)
{
    const FdsJsonValue *rules = fds_json_object_get_c(item, "rules");
    if (!fds_json_is(rules, FDS_JSON_ARRAY))
        return true;
    bool allowed = false;
    for (usize i = 0; i < rules->as.array.count; i++)
    {
        const FdsJsonValue *rule = fds_json_array_at_c(rules, i);
        if (rule_matches(rule))
            allowed = sv_eq(fds_json_get_string(rule, "action", ""), SV("allow"));
    }
    return allowed;
}

// "group:artifact:version[:classifier]" without the version: two entries
// with the same key are two versions of one library.
static void library_key(char *out, usize cap, SV name)
{
    SV parts[4] = {0};
    usize count = 0;
    while (name.count > 0 && count < array_len(parts))
    {
        const char *colon = memchr(name.data, ':', name.count);
        const usize len = colon ? (usize)(colon - name.data) : name.count;
        parts[count++] = (SV){.count = len, .data = name.data};
        name.data += colon ? len + 1 : len;
        name.count -= colon ? len + 1 : len;
    }
    if (count == 4)
        snprintf(out, cap, "%.*s:%.*s:%.*s", (s32)parts[0].count, parts[0].data, (s32)parts[1].count, parts[1].data,
                 (s32)parts[3].count, parts[3].data);
    else
        snprintf(out, cap, "%.*s:%.*s", (s32)parts[0].count, parts[0].data, (s32)parts[1].count, parts[1].data);
}

static bool contains(const StringArray *list, const char *item)
{
    for (usize i = 0; i < list->size; i++)
        if (!strcmp(list->data[i], item))
            return true;
    return false;
}

// Adds the libraries `version` needs on this system. With `downloads` set,
// queues those that can be downloaded; with `classpath` set, appends each
// library unless an earlier one has the same key.
static bool add_libraries(const Dirs *d, const FdsJsonValue *version, Downloads *downloads, StringArray *keys,
                          StringArray *classpath, Task *task)
{
    const FdsJsonValue *libraries = fds_json_object_get_c(version, "libraries");
    for (usize i = 0; fds_json_is(libraries, FDS_JSON_ARRAY) && i < libraries->as.array.count; i++)
    {
        const FdsJsonValue *library = fds_json_array_at_c(libraries, i);
        const FdsJsonValue *download_info = fds_json_object_get_c(library, "downloads");
        const FdsJsonValue *artifact =
            fds_json_is(download_info, FDS_JSON_OBJECT) ? fds_json_object_get_c(download_info, "artifact") : NULL;
        if (!rules_allow(library) || !fds_json_is(artifact, FDS_JSON_OBJECT))
            continue;
        const SV path = fds_json_get_string(artifact, "path", "");
        const SV url = fds_json_get_string(artifact, "url", "");
        char file[PATH_CAP], link[2048], sha1[SHA1_HEX_SIZE], key[256];
        if (!pathf(file, sizeof(file), "%s/libraries/%.*s", d->shared, (s32)path.count, path.data))
            return task_fail(task, "The install folder path is too long");
        copy_sv(link, sizeof(link), url);
        copy_sv(sha1, sizeof(sha1), fds_json_get_string(artifact, "sha1", ""));
        if (downloads && url.count > 0)
            downloads_add(downloads, link, file, (s64)fds_json_get_number(artifact, "size", -1), sha1, false);
        library_key(key, sizeof(key), fds_json_get_string(library, "name", ""));
        if (classpath && !contains(keys, key))
        {
            sa_push(keys, key);
            sa_push(classpath, file);
        }
    }
    return true;
}

static bool load_version(const Dirs *d, const char *id, FdsJson *out, Task *task)
{
    char path[PATH_CAP];
    if (!pathf(path, sizeof(path), "%s/versions/%s/%s.json", d->shared, id, id))
        return task_fail(task, "The install folder path is too long");
    return read_json(path, "the version file", out, task);
}

static bool download_missing(const Dirs *d, Downloads *downloads, const char *stage, Task *task)
{
    char temp[PATH_CAP];
    if (!pathf(temp, sizeof(temp), "%s/download", d->temp))
        return task_fail(task, "The install folder path is too long");
    downloads_keep_missing(downloads);
    task_stage(task, stage, downloads_size(downloads), true);
    return downloads_run(downloads, temp, task);
}

// Java
// ================================================================================================================

static void java_component(const FdsJsonValue *version, char *out, usize cap)
{
    const FdsJsonValue *java = fds_json_object_get_c(version, "javaVersion");
    copy_sv(out, cap, fds_json_get_string(java, "component", "java-runtime-delta"));
}

static bool java_path(const Dirs *d, const char *component, char *out, usize cap)
{
    return pathf(out, cap, "%s/%s/%s", d->runtime, component, JAVA_BINARY);
}

static bool queue_java(const Dirs *d, const char *component, Downloads *downloads, Task *task)
{
    char cache[PATH_CAP], manifest_url[1024], manifest_sha1[SHA1_HEX_SIZE];
    if (!pathf(cache, sizeof(cache), "%s/java-runtimes.json", d->runtime))
        return task_fail(task, "The install folder path is too long");
    FdsJson list;
    if (!load_json(JAVA_LIST, NULL, cache, "the Java list", &list, task))
        return false;
    const FdsJsonValue *platform = fds_json_object_get_c(&list.root, JAVA_PLATFORM);
    const FdsJsonValue *releases = fds_json_is(platform, FDS_JSON_OBJECT) ? fds_json_object_get_c(platform, component) : NULL;
    const FdsJsonValue *release = fds_json_is(releases, FDS_JSON_ARRAY) ? fds_json_array_at_c(releases, 0) : NULL;
    const FdsJsonValue *manifest = fds_json_is(release, FDS_JSON_OBJECT) ? fds_json_object_get_c(release, "manifest") : NULL;
    copy_sv(manifest_url, sizeof(manifest_url), fds_json_get_string(manifest, "url", ""));
    copy_sv(manifest_sha1, sizeof(manifest_sha1), fds_json_get_string(manifest, "sha1", ""));
    fds_json_free(&list);
    if (!manifest_url[0])
        return task_fail(task, "Mojang offers no Java %s for this system", component);

    FdsJson files;
    if (!pathf(cache, sizeof(cache), "%s/%s.json", d->runtime, component) ||
        !load_json(manifest_url, manifest_sha1, cache, "the Java file list", &files, task))
        return false;
    const FdsJsonValue *entries = fds_json_object_get_c(&files.root, "files");
    bool ok = fds_json_is(entries, FDS_JSON_OBJECT);
    for (usize i = 0; ok && i < entries->as.object.count; i++)
    {
        // Directories come with their files; the links only point at license texts.
        const FdsJsonMember *entry = &entries->as.object.items[i];
        if (!sv_eq(fds_json_get_string(&entry->value, "type", ""), SV("file")))
            continue;
        const FdsJsonValue *download_info = fds_json_object_get_c(&entry->value, "downloads");
        const FdsJsonValue *raw = fds_json_is(download_info, FDS_JSON_OBJECT) ? fds_json_object_get_c(download_info, "raw") : NULL;
        char file[PATH_CAP], url[1024], sha1[SHA1_HEX_SIZE];
        ok = pathf(file, sizeof(file), "%s/%s/%.*s", d->runtime, component, (s32)entry->key.count, entry->key.data);
        copy_sv(url, sizeof(url), fds_json_get_string(raw, "url", ""));
        copy_sv(sha1, sizeof(sha1), fds_json_get_string(raw, "sha1", ""));
        if (ok && url[0])
            downloads_add(downloads, url, file, (s64)fds_json_get_number(raw, "size", -1), sha1,
                          fds_json_get_bool(&entry->value, "executable", 0) != 0);
    }
    fds_json_free(&files);
    return ok || task_fail(task, "The Java file list is damaged");
}

// Minecraft
// ================================================================================================================

static bool queue_assets(const Dirs *d, const FdsJsonValue *version, Downloads *downloads, Task *task)
{
    const FdsJsonValue *index = fds_json_object_get_c(version, "assetIndex");
    char id[64], url[1024], sha1[SHA1_HEX_SIZE], cache[PATH_CAP];
    copy_sv(id, sizeof(id), fds_json_get_string(index, "id", ""));
    copy_sv(url, sizeof(url), fds_json_get_string(index, "url", ""));
    copy_sv(sha1, sizeof(sha1), fds_json_get_string(index, "sha1", ""));
    if (!id[0] || !pathf(cache, sizeof(cache), "%s/assets/indexes/%s.json", d->shared, id))
        return task_fail(task, "The Minecraft version file names no assets");

    FdsJson assets;
    if (!load_json(url, sha1, cache, "the Minecraft asset list", &assets, task))
        return false;
    const FdsJsonValue *objects = fds_json_object_get_c(&assets.root, "objects");
    bool ok = fds_json_is(objects, FDS_JSON_OBJECT);
    for (usize i = 0; ok && i < objects->as.object.count; i++)
    {
        const FdsJsonValue *object = &objects->as.object.items[i].value;
        char hash[SHA1_HEX_SIZE], file[PATH_CAP], link[256];
        copy_sv(hash, sizeof(hash), fds_json_get_string(object, "hash", ""));
        ok = strlen(hash) == SHA1_HEX_SIZE - 1 &&
             pathf(file, sizeof(file), "%s/assets/objects/%.2s/%s", d->shared, hash, hash) &&
             pathf(link, sizeof(link), "%s/%.2s/%s", ASSETS_URL, hash, hash);
        if (ok)
            downloads_add(downloads, link, file, (s64)fds_json_get_number(object, "size", -1), hash, false);
    }
    fds_json_free(&assets);
    return ok || task_fail(task, "The Minecraft asset list is damaged");
}

// Finds the version in Mojang's version list and loads its version file.
static bool fetch_version(const Dirs *d, FdsJson *version, Task *task)
{
    const char *id = d->setup->minecraft;
    char cache[PATH_CAP], url[1024] = "", sha1[SHA1_HEX_SIZE] = "";
    if (!pathf(cache, sizeof(cache), "%s/versions/version_manifest_v2.json", d->shared))
        return task_fail(task, "The install folder path is too long");
    FdsJson list;
    if (!load_json(VERSION_LIST, NULL, cache, "the Minecraft version list", &list, task))
        return false;
    const FdsJsonValue *versions = fds_json_object_get_c(&list.root, "versions");
    for (usize i = 0; fds_json_is(versions, FDS_JSON_ARRAY) && i < versions->as.array.count && !url[0]; i++)
    {
        const FdsJsonValue *entry = fds_json_array_at_c(versions, i);
        if (!sv_eq_cstr(fds_json_get_string(entry, "id", ""), id))
            continue;
        copy_sv(url, sizeof(url), fds_json_get_string(entry, "url", ""));
        copy_sv(sha1, sizeof(sha1), fds_json_get_string(entry, "sha1", ""));
    }
    fds_json_free(&list);
    if (!url[0])
        return task_fail(task, "Minecraft %s does not exist", id);
    if (!pathf(cache, sizeof(cache), "%s/versions/%s/%s.json", d->shared, id, id))
        return task_fail(task, "The install folder path is too long");
    return load_json(url, sha1, cache, "the Minecraft version file", version, task);
}

static bool queue_minecraft(const Dirs *d, const FdsJsonValue *version, Downloads *downloads, Task *task)
{
    const char *id = d->setup->minecraft;
    const FdsJsonValue *download_info = fds_json_object_get_c(version, "downloads");
    const FdsJsonValue *client = fds_json_is(download_info, FDS_JSON_OBJECT) ? fds_json_object_get_c(download_info, "client") : NULL;
    char jar[PATH_CAP], url[1024], sha1[SHA1_HEX_SIZE];
    copy_sv(url, sizeof(url), fds_json_get_string(client, "url", ""));
    copy_sv(sha1, sizeof(sha1), fds_json_get_string(client, "sha1", ""));
    if (!url[0] || !pathf(jar, sizeof(jar), "%s/versions/%s/%s.jar", d->shared, id, id))
        return task_fail(task, "The Minecraft version file names no game");
    // NeoForge's installer builds its patched game from this jar.
    downloads_add(downloads, url, jar, (s64)fds_json_get_number(client, "size", -1), sha1, false);
    return add_libraries(d, version, downloads, NULL, NULL, task) && queue_assets(d, version, downloads, task);
}

// NeoForge
// ================================================================================================================

// The installer's last step writes the patched game into libraries/.
static bool neoforge_installed(const Dirs *d)
{
    const char *v = d->setup->neoforge;
    char json[PATH_CAP], client[PATH_CAP];
    return pathf(json, sizeof(json), "%s/versions/%s/%s.json", d->shared, d->neoforge_id, d->neoforge_id) &&
           pathf(client, sizeof(client), "%s/libraries/net/neoforged/neoforge/%s/neoforge-%s-client.jar", d->shared,
                 v, v) &&
           fds_file_exists(json) == 0 && fds_file_exists(client) == 0;
}

static bool fetch_text(const char *url, char *out, usize cap)
{
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
        return false;
    FdsHttpOptions options = fds_http_options_default();
    options.user_agent = "GoldenSquad-Launcher";
    options.connect_timeout_ms = 15000;
    options.max_download_size = cap - 1;
    void *data = NULL;
    usize size = 0;
    FdsHttpResponse response = fds_http_download_mem(http, url, &data, &size, &options);
    fds_http_context_destroy(http);
    const bool ok = response.result == FDS_HTTP_OK && size < cap;
    if (ok)
    {
        memcpy(out, data, size);
        out[size] = '\0';
    }
    fds_free(data);
    return ok;
}

// NeoForge patches Minecraft with its own installer, so the launcher runs it
// once per NeoForge version, the same way a player would.
static bool run_neoforge_installer(const Dirs *d, const char *java, Task *task)
{
    const char *v = d->setup->neoforge;
    char url[1024], sha1_url[1100], sha1[64] = "", installer[PATH_CAP], profiles[PATH_CAP];
    if (!pathf(url, sizeof(url), "%s/%s/neoforge-%s-installer.jar", NEOFORGE_URL, v, v) ||
        !pathf(sha1_url, sizeof(sha1_url), "%s.sha1", url) ||
        !pathf(installer, sizeof(installer), "%s/neoforge-%s-installer.jar", d->temp, v) ||
        !pathf(profiles, sizeof(profiles), "%s/launcher_profiles.json", d->shared))
        return task_fail(task, "The install folder path is too long");
    if (!fetch_text(sha1_url, sha1, sizeof(sha1)) || strlen(sha1) < SHA1_HEX_SIZE - 1)
        return task_fail(task, "Could not download NeoForge %s", v);
    sha1[SHA1_HEX_SIZE - 1] = '\0';

    Downloads downloads = {0};
    downloads_add(&downloads, url, installer, -1, sha1, false);
    bool ok = download_missing(d, &downloads, "Downloading NeoForge", task);
    downloads_free(&downloads);
    if (!ok)
        return false;

    // The installer refuses a folder that does not look like a launcher's.
    static const char empty_profiles[] = "{\"profiles\": {}}\n";
    if (fds_file_exists(profiles) != 0 && !fds_file_write_bytes(profiles, empty_profiles, sizeof(empty_profiles) - 1))
        return task_fail(task, "Could not write %s", profiles);

    task_stage(task, "Installing NeoForge, this takes a minute", 0, false);
    FdsCmd cmd zeroe;
    sa_pushm(&cmd, java, "-jar", installer, "--install-client", d->shared);
    fds_cmd_result result = fds_cmd_run_sa(&cmd);
    sa_free(&cmd);
    ok = result.exit_code == 0 && neoforge_installed(d);
    if (!ok)
        fds_log(FERROR, "NeoForge installer exit code %d:\n%.*s%.*s", result.exit_code, (s32)result.stdout_len,
                result.stdout_data, (s32)result.stderr_len, result.stderr_data);
    fds_cmd_result_free(&result);
    if (!ok)
        return task_fail(task, "The NeoForge installer failed, see %s.log", installer);
    fds_file_delete_force(installer);
    return true;
}

bool minecraft_install(const GameSetup *setup, Task *task)
{
    FDS_ASSERT(setup && task, "Invalid arguments to minecraft_install()");
    Dirs d;
    if (!dirs_make(&d, setup, task))
        return false;

    task_stage(task, "Checking Minecraft", 0, false);
    FdsJson version;
    if (!fetch_version(&d, &version, task))
        return false;
    char component[64], java[PATH_CAP];
    java_component(&version.root, component, sizeof(component));
    Downloads downloads = {0};
    bool ok = queue_minecraft(&d, &version.root, &downloads, task) &&
              download_missing(&d, &downloads, "Downloading Minecraft", task);
    fds_json_free(&version);
    downloads_free(&downloads);

    ok = ok && queue_java(&d, component, &downloads, task) &&
         download_missing(&d, &downloads, "Downloading Java", task);
    downloads_free(&downloads);
    if (!ok)
        return false;
    if (!java_path(&d, component, java, sizeof(java)))
        return task_fail(task, "The install folder path is too long");

    if (!neoforge_installed(&d) && !run_neoforge_installer(&d, java, task))
        return false;
    // A library deleted since the install comes back without running it again.
    FdsJson neoforge;
    if (!load_version(&d, d.neoforge_id, &neoforge, task))
        return false;
    ok = add_libraries(&d, &neoforge.root, &downloads, NULL, NULL, task) &&
         download_missing(&d, &downloads, "Downloading NeoForge", task);
    fds_json_free(&neoforge);
    downloads_free(&downloads);
    return ok;
}

// Launch
// ================================================================================================================

typedef struct
{
    const char *name;
    const char *value;
} Var;

// Copies `text` with every ${name} replaced by its value from `vars`.
static char *substitute(SV text, const Var *vars, usize count)
{
    SB out = sb_new();
    for (usize i = 0; i < text.count; i++)
    {
        const char *end = i + 1 < text.count && text.data[i] == '$' && text.data[i + 1] == '{'
                              ? memchr(text.data + i, '}', text.count - i)
                              : NULL;
        const Var *var = NULL;
        for (usize v = 0; end && v < count && !var; v++)
        {
            const SV name = {.count = (usize)(end - text.data) - i - 2, .data = text.data + i + 2};
            if (sv_eq_cstr(name, vars[v].name))
                var = &vars[v];
        }
        if (var)
        {
            sb_append(&out, var->value);
            i = (usize)(end - text.data);
        }
        else
            sb_append_char(&out, text.data[i]);
    }
    char *result = fds_strdup(sb_to_cstr(&out));
    sb_free(&out);
    return result;
}

static void push_argument(StringArray *argv, SV text, const Var *vars, usize count)
{
    char *arg = substitute(text, vars, count);
    sa_push(argv, arg);
    fds_free(arg);
}

// Appends arguments[kind] of `version`: plain strings, and objects whose
// rules allow them, holding one string or a list.
static void push_arguments(StringArray *argv, const FdsJsonValue *version, const char *kind, const Var *vars,
                           usize count)
{
    const FdsJsonValue *arguments = fds_json_object_get_c(version, "arguments");
    const FdsJsonValue *list = fds_json_is(arguments, FDS_JSON_OBJECT) ? fds_json_object_get_c(arguments, kind) : NULL;
    for (usize i = 0; fds_json_is(list, FDS_JSON_ARRAY) && i < list->as.array.count; i++)
    {
        const FdsJsonValue *item = fds_json_array_at_c(list, i);
        if (fds_json_is(item, FDS_JSON_STRING))
            push_argument(argv, item->as.string, vars, count);
        else if (fds_json_is(item, FDS_JSON_OBJECT) && rules_allow(item))
        {
            const FdsJsonValue *value = fds_json_object_get_c(item, "value");
            if (fds_json_is(value, FDS_JSON_STRING))
                push_argument(argv, value->as.string, vars, count);
            for (usize j = 0; fds_json_is(value, FDS_JSON_ARRAY) && j < value->as.array.count; j++)
            {
                const FdsJsonValue *part = fds_json_array_at_c(value, j);
                if (fds_json_is(part, FDS_JSON_STRING))
                    push_argument(argv, part->as.string, vars, count);
            }
        }
    }
}

// The UUID Minecraft gives an offline player: an MD5 name-based UUID of
// "OfflinePlayer:<name>". Servers in offline mode compute the same one.
static void offline_uuid(const char *player, char out[33])
{
    FdsMd5 ctx zeroe;
    fds_md5_init(&ctx);
    u8 hash[16] = zero;
    char name[64];
    snprintf(name, sizeof(name), "OfflinePlayer:%s", player);
    
    fds_md5_compute(name, strlen(name), hash);

    hash[6] = (u8)((hash[6] & 0x0f) | 0x30);
    hash[8] = (u8)((hash[8] & 0x3f) | 0x80);
    static const char hex[] = "0123456789abcdef";
    for (s32 i = 0; i < 16; i++)
    {
        out[2 * i] = hex[hash[i] >> 4];
        out[2 * i + 1] = hex[hash[i] & 15];
    }
    out[32] = '\0';
}

// Builds the command line from both version files, the way Mojang's launcher
// does: memory, Minecraft's then NeoForge's JVM arguments, the main class,
// then Minecraft's and NeoForge's game arguments.
static bool build_command(const Dirs *d, const FdsJsonValue *vanilla, const FdsJsonValue *neoforge, StringArray *argv,
                          Task *task)
{
    const GameSetup *setup = d->setup;
    char component[64], java[PATH_CAP], natives[PATH_CAP], libraries[PATH_CAP], assets[PATH_CAP],
        asset_index[64], uuid[33], memory[32], main_class[256];
    java_component(vanilla, component, sizeof(component));
    copy_sv(asset_index, sizeof(asset_index), fds_json_get_string(fds_json_object_get_c(vanilla, "assetIndex"), "id", ""));
    copy_sv(main_class, sizeof(main_class), fds_json_get_string(neoforge, "mainClass", ""));
    offline_uuid(setup->player, uuid);
    snprintf(memory, sizeof(memory), "-Xmx%dM", setup->ram_mb);
    if (!java_path(d, component, java, sizeof(java)) ||
        !pathf(natives, sizeof(natives), "%s/versions/%s/natives", d->shared, d->neoforge_id) ||
        !pathf(libraries, sizeof(libraries), "%s/libraries", d->shared) ||
        !pathf(assets, sizeof(assets), "%s/assets", d->shared))
        return task_fail(task, "The install folder path is too long");
    if (fds_dir_create_all(natives) != 0)
        return task_fail(task, "Could not create %s", natives);

    // NeoForge's libraries come first: where both name a library, its version
    // wins. Minecraft's own jar stays off the class path, because NeoForge
    // loads the patched game it built in libraries/.
    StringArray keys zeroe, classpath zeroe;
    bool ok = add_libraries(d, neoforge, NULL, &keys, &classpath, task) &&
              add_libraries(d, vanilla, NULL, &keys, &classpath, task);
    char *joined = sa_join(&classpath, PATH_LIST_SEP);
    if (ok)
    {
        const Var vars[] = {
            {"auth_player_name", setup->player},
            {"version_name", d->neoforge_id},
            {"game_directory", setup->game_dir},
            {"assets_root", assets},
            {"assets_index_name", asset_index},
            {"auth_uuid", uuid},
            {"auth_access_token", "0"},
            {"clientid", "0"},
            {"auth_xuid", "0"},
            {"user_type", "legacy"},
            {"version_type", "release"},
            {"natives_directory", natives},
            {"launcher_name", "GoldenSquad"},
            {"launcher_version", LAUNCHER_VERSION},
            {"classpath", joined ? joined : ""},
            {"classpath_separator", PATH_LIST_SEP},
            {"library_directory", libraries},
        };
        sa_pushm(argv, java, memory);
        push_arguments(argv, vanilla, "jvm", vars, array_len(vars));
        push_arguments(argv, neoforge, "jvm", vars, array_len(vars));
        sa_push(argv, main_class);
        push_arguments(argv, vanilla, "game", vars, array_len(vars));
        push_arguments(argv, neoforge, "game", vars, array_len(vars));
    }
    fds_free(joined);
    sa_free(&classpath);
    sa_free(&keys);
    return ok;
}

bool minecraft_launch(const GameSetup *setup, PlatformProcess *game, Task *task)
{
    FDS_ASSERT(setup && game && task, "Invalid arguments to minecraft_launch()");
    task_stage(task, "Starting Minecraft", 0, false);
    Dirs d;
    char logs[PATH_CAP], log[PATH_CAP];
    if (!dirs_make(&d, setup, task))
        return false;
    if (!pathf(logs, sizeof(logs), "%s/logs", setup->game_dir) ||
        !pathf(log, sizeof(log), "%s/launcher-output.log", logs))
        return task_fail(task, "The install folder path is too long");
    if (fds_dir_create_all(logs) != 0)
        return task_fail(task, "Could not create %s", logs);

    FdsJson vanilla, neoforge;
    if (!load_version(&d, setup->minecraft, &vanilla, task))
        return false;
    if (!load_version(&d, d.neoforge_id, &neoforge, task))
    {
        fds_json_free(&vanilla);
        return false;
    }
    StringArray argv zeroe;
    bool ok = build_command(&d, &vanilla.root, &neoforge.root, &argv, task);
    fds_json_free(&neoforge);
    fds_json_free(&vanilla);

    if (ok)
    {
        char *line = sa_join(&argv, " ");
        fds_log(FINFO, "Starting Minecraft: %s", line);
        fds_free(line);
        // exec wants the arguments followed by NULL.
        const char **args = fds_alloc((argv.size + 1) * sizeof(char *));
        for (usize i = 0; i < argv.size; i++)
            args[i] = argv.data[i];
        args[argv.size] = NULL;
        ok = platform_spawn(args, setup->game_dir, log, game) || task_fail(task, "Could not start Minecraft");
        fds_free(args);
    }
    sa_free(&argv);
    return ok;
}
