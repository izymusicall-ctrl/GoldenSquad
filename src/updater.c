#include "updater.h"
#include "version.h"
#include "fds.h"
#include "fds_ext_http.h"
#include "json/json.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

// The updater runs on its own thread: check GitHub, download the archive,
// unpack it into <app>/.update/files and move every file over the installed
// launcher. The UI only ever reads a copy of `status`, taken under `lock`.

static void copy_sv(char *dst, usize cap, SV sv)
{
    usize n = sv.count < cap - 1 ? sv.count : cap - 1;
    memcpy(dst, sv.data, n);
    dst[n] = '\0';
}

typedef struct
{
    char tag[32];
    char url[1024];
    s64 size;
} Release;

typedef struct
{
    FdsMutex lock;
    UpdateStatus status; // guarded by lock
    FdsThread thread;
    bool started;        // thread exists and has not been joined or detached
    s32 cancel;          // atomic: set on shutdown to abort a download
    f64 download_start;
    char app_dir[PATH_CAP];
    char executable[PATH_CAP];
} Updater;

static Updater up;

static void set_stage(UpdateStage stage, const char *item, s64 total)
{
    fds_mutex_lock(&up.lock);
    up.status.stage = stage;
    up.status.step = stage;
    snprintf(up.status.item, sizeof(up.status.item), "%s", item ? item : "");
    up.status.done = 0;
    up.status.total = total;
    up.status.speed = 0;
    fds_mutex_unlock(&up.lock);
}

static void set_progress(s64 done, s64 total, const char *item)
{
    fds_mutex_lock(&up.lock);
    up.status.done = done;
    if (total > 0)
        up.status.total = total;
    if (item)
        snprintf(up.status.item, sizeof(up.status.item), "%s", item);
    fds_mutex_unlock(&up.lock);
}

static void fail(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);
static void fail(const char *fmt, ...)
{
    fds_mutex_lock(&up.lock);
    va_list args;
    va_start(args, fmt);
    vsnprintf(up.status.error, sizeof(up.status.error), fmt, args);
    va_end(args);
    up.status.stage = UPDATE_FAILED;
    fds_log(FWARN, "Update failed: %s", up.status.error);
    fds_mutex_unlock(&up.lock);
}

static bool on_progress(void *user, u64 downloaded, u64 total)
{
    fds_unused(user);
    fds_mutex_lock(&up.lock);
    up.status.done = (s64)downloaded;
    if (total > 0)
        up.status.total = (s64)total;
    f64 elapsed = fds_time_now() - up.download_start;
    up.status.speed = elapsed > 0.25 ? (f64)downloaded / elapsed : 0;
    fds_mutex_unlock(&up.lock);
    return fds_atomic_load_s32(&up.cancel) == 0;
}

static bool join_path(char *out, usize cap, const char *a, const char *b)
{
    s32 n = snprintf(out, cap, "%s/%s", a, b);
    return n > 0 && (usize)n < cap;
}

// "v1.2.3" or "1.2.3" -> {1, 2, 3}. Missing parts count as 0.
static bool parse_version(const char *text, s32 out[3])
{
    if (*text == 'v' || *text == 'V')
        text++;
    for (s32 i = 0; i < 3; i++)
    {
        out[i] = 0;
        if (!*text)
            continue;
        if (*text < '0' || *text > '9')
            return false;
        char *end;
        out[i] = (s32)strtol(text, &end, 10);
        text = end;
        if (*text == '.')
            text++;
    }
    return *text == '\0';
}

static bool is_newer(const char *latest, const char *current)
{
    s32 a[3], b[3];
    if (!parse_version(latest, a) || !parse_version(current, b))
        return false;
    for (s32 i = 0; i < 3; i++)
        if (a[i] != b[i])
            return a[i] > b[i];
    return false;
}

static FdsHttpOptions http_options(void)
{
    FdsHttpOptions options = fds_http_options_default();
    // GitHub's API rejects requests without a User-Agent.
    options.user_agent = "GoldenSquad-Launcher/" LAUNCHER_VERSION;
    options.connect_timeout_ms = 10000;
    options.progress = on_progress;
    return options;
}



// Returns false (after reporting why) unless a newer release with an archive
// for this platform exists.
static bool fetch_release(FdsHttpContext *http, Release *release)
{
    const char *url = getenv(UPDATE_URL_ENV);
    if (!url || !*url)
        url = UPDATE_API;

    FdsHttpOptions options = http_options();
    options.timeout_ms = 20000;
    options.max_download_size = 4 * 1024 * 1024;
    void *data = NULL;
    usize size = 0;
    FdsHttpResponse response = fds_http_download_mem(http, url, &data, &size, &options);
    if (response.result != FDS_HTTP_OK)
    {
        free(data);
        // No release published yet: nothing to update to.
        if (response.http_status == 404)
        {
            fds_log(FINFO, "No release published yet");
            set_stage(UPDATE_UP_TO_DATE, NULL, 0);
            return false;
        }
        fail("Could not reach GitHub: %s", response.error[0] ? response.error : fds_http_result_string(response.result));
        return false;
    }

    Json doc = json_parse_sv((SV){.count = size, .data = data});
    free(data);
    if (!doc.ok)
    {
        fail("GitHub sent a release description that is not valid JSON");
        json_free(&doc);
        return false;
    }

    copy_sv(release->tag, sizeof(release->tag), json_get_string(&doc.root, "tag_name", ""));
    if (!is_newer(release->tag, LAUNCHER_VERSION))
    {
        fds_log(FINFO, "Up to date: v%s, latest release %s", LAUNCHER_VERSION, release->tag);
        json_free(&doc);
        set_stage(UPDATE_UP_TO_DATE, NULL, 0);
        return false;
    }

    fds_log(FINFO, "Updating v%s to %s", LAUNCHER_VERSION, release->tag);
    fds_mutex_lock(&up.lock);
    snprintf(up.status.latest, sizeof(up.status.latest), "%s",
             release->tag[0] == 'v' || release->tag[0] == 'V' ? release->tag + 1 : release->tag);
    SV notes = json_get_string(&doc.root, "body", "");
    usize out = 0;
    for (usize i = 0; i < notes.count && out < sizeof(up.status.notes) - 1; i++)
        if (notes.data[i] != '\r')
            up.status.notes[out++] = notes.data[i];
    up.status.notes[out] = '\0';
    fds_mutex_unlock(&up.lock);

    bool found = false;
    const JsonValue *assets = json_object_get_c(&doc.root, "assets");
    for (usize i = 0; json_is(assets, JSON_ARRAY) && i < assets->as.array.count && !found; i++)
    {
        const JsonValue *asset = json_array_at_c(assets, i);
        SV name = json_get_string(asset, "name", "");
        if (name.count != strlen(UPDATE_ASSET) || memcmp(name.data, UPDATE_ASSET, name.count) != 0)
            continue;
        copy_sv(release->url, sizeof(release->url), json_get_string(asset, "browser_download_url", ""));
        release->size = (s64)json_get_number(asset, "size", 0);
        found = release->url[0] != '\0';
    }
    json_free(&doc);
    if (!found)
        fail("Release %s has no " UPDATE_ASSET, release->tag);
    return found;
}

static bool download(FdsHttpContext *http, const Release *release, const char *archive)
{
    set_stage(UPDATE_DOWNLOADING, UPDATE_ASSET, release->size);
    up.download_start = fds_time_now();
    FdsHttpOptions options = http_options();
    FdsHttpResponse response = fds_http_download_file(http, release->url, archive, &options);
    if (response.result == FDS_HTTP_CANCELLED)
        return false;
    if (response.result != FDS_HTTP_OK)
    {
        fail("Download failed: %s", response.error[0] ? response.error : fds_http_result_string(response.result));
        return false;
    }
    if (release->size > 0 && (s64)response.bytes_written != release->size)
    {
        fail("Download is incomplete (%llu of %lld bytes)", (unsigned long long)response.bytes_written,
             (long long)release->size);
        return false;
    }
    return true;
}

static bool unpack(const char *archive, const char *files)
{
    set_stage(UPDATE_UNPACKING, UPDATE_ASSET, 0);
    if (fds_dir_create_all(files) != 0)
    {
        fail("Could not create %s", files);
        return false;
    }
    // tar ships with Linux and with Windows 10 and newer.
    FdsCmd cmd zeroe;
    sa_pushm(&cmd, "tar", "-xzf", archive, "-C", files);
    fds_cmd_result result = fds_cmd_run_sa(&cmd);
    sa_free(&cmd);
    bool ok = result.exit_code == 0;
    if (!ok)
        fail("Could not unpack the update (tar exit code %d)", result.exit_code);
    fds_cmd_result_free(&result);
    return ok;
}

// Lists every file under `root`, as paths relative to it, into `out`.
static void collect_files(const char *root, const char *relative, StringArray *out)
{
    char dir[PATH_CAP];
    if (relative[0] ? !join_path(dir, sizeof(dir), root, relative) : snprintf(dir, sizeof(dir), "%s", root) <= 0)
        return;
    FdsDirIter iter;
    if (fds_dir_iter_open(dir, &iter) != 0)
        return;
    SV name;
    s32 is_dir = 0;
    while (fds_dir_iter_next(&iter, &name, &is_dir) == 0)
    {
        char child[PATH_CAP];
        s32 n = relative[0] ? snprintf(child, sizeof(child), "%s/%.*s", relative, (s32)name.count, name.data)
                            : snprintf(child, sizeof(child), "%.*s", (s32)name.count, name.data);
        if (n <= 0 || (usize)n >= sizeof(child))
            continue;
        if (is_dir)
            collect_files(root, child, out);
        else
            sa_push(out, child);
    }
    fds_dir_iter_close(&iter);
}

static bool contains(const StringArray *list, const char *item)
{
    for (usize i = 0; i < list->size; i++)
        if (!strcmp(list->data[i], item))
            return true;
    return false;
}

// assets/ belongs to the launcher alone, so it mirrors the release exactly:
// whatever the release no longer ships (a deleted news item, an old image)
// is removed too. Nothing outside assets/ is ever deleted.
static void remove_stale_assets(const StringArray *shipped)
{
    StringArray installed zeroe;
    collect_files(up.app_dir, "assets", &installed);
    for (usize i = 0; i < installed.size; i++)
    {
        char path[PATH_CAP];
        if (contains(shipped, installed.data[i]) || !join_path(path, sizeof(path), up.app_dir, installed.data[i]))
            continue;
        char item[PATH_CAP];
        snprintf(item, sizeof(item), "Removing %s", installed.data[i]);
        set_progress((s64)shipped->size, 0, item);
        if (fds_file_delete_force(path) != 0)
            fds_log(FWARN, "Could not remove %s", path);
    }
    sa_free(&installed);
}

static bool install(const char *files)
{
    StringArray list zeroe;
    collect_files(files, "", &list);

    // The new executable goes last, so a failure part way leaves a launcher
    // that still starts.
    const char *exe_name = strrchr(up.executable, '/');
#ifdef _WIN32
    const char *backslash = strrchr(up.executable, '\\');
    if (!exe_name || (backslash && backslash > exe_name))
        exe_name = backslash;
#endif
    exe_name = exe_name ? exe_name + 1 : up.executable;
    s64 exe_index = -1;
    for (usize i = 0; i < list.size; i++)
        if (!strcmp(list.data[i], exe_name))
            exe_index = (s64)i;
    if (exe_index < 0)
    {
        fail("The update does not contain %s", exe_name);
        sa_free(&list);
        return false;
    }
    char *exe_entry = list.data[exe_index];
    list.data[exe_index] = list.data[list.size - 1];
    list.data[list.size - 1] = exe_entry;

    set_stage(UPDATE_INSTALLING, NULL, (s64)list.size);
    bool ok = true;
    for (usize i = 0; i < list.size && ok; i++)
    {
        set_progress((s64)i, 0, list.data[i]);
        char src[PATH_CAP], dst[PATH_CAP];
        ok = join_path(src, sizeof(src), files, list.data[i]) && join_path(dst, sizeof(dst), up.app_dir, list.data[i]);
        if (ok)
        {
            fds_dir_create_parents(dst);
            ok = platform_replace_file(src, dst);
        }
        if (!ok)
            fail("Could not replace %s", list.data[i]);
    }
    if (ok)
    {
        remove_stale_assets(&list);
        set_progress((s64)list.size, 0, NULL);
    }
    sa_free(&list);
    return ok;
}

static s32 updater_thread(void *arg)
{
    fds_unused(arg);
    set_stage(UPDATE_CHECKING, NULL, 0);

    char work[PATH_CAP], archive[PATH_CAP], files[PATH_CAP];
    if (!join_path(work, sizeof(work), up.app_dir, ".update") ||
        !join_path(archive, sizeof(archive), work, UPDATE_ASSET) || !join_path(files, sizeof(files), work, "files"))
    {
        fail("The launcher folder path is too long");
        return 0;
    }
    // Leftovers of an earlier, interrupted update.
    fds_dir_delete_force(work);
    platform_cleanup_replaced(up.app_dir);

    if (!fds_http_init())
    {
        fail("Could not start the network library");
        return 0;
    }
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
    {
        fail("Could not start a network connection");
        return 0;
    }

    Release release = {0};
    bool ok = fetch_release(http, &release);
    if (ok && fds_dir_create_all(work) != 0)
    {
        fail("No permission to write to %s. Move the launcher to a folder you own.", up.app_dir);
        ok = false;
    }
    ok = ok && download(http, &release, archive) && unpack(archive, files) && install(files);
    fds_http_context_destroy(http);
    fds_dir_delete_force(work);

    if (ok)
        set_stage(UPDATE_RESTART, NULL, 0);
    return 0;
}

static void launch_thread(void)
{
    fds_atomic_store_s32(&up.cancel, 0);
    if (!fds_thread_create(&up.thread, updater_thread, NULL))
    {
        fail("Could not start the updater");
        return;
    }
    up.started = true;
}

void updater_start(const char *app_dir)
{
    FDS_ASSERT(app_dir, "Invalid arguments to updater_start()");
    fds_mutex_init(&up.lock);
    up.status = (UpdateStatus){.stage = UPDATE_DISABLED};

    // Only a launcher installed from a release archive has assets/ beside it;
    // a development build in build/ must never overwrite itself.
    snprintf(up.app_dir, sizeof(up.app_dir), "%s", app_dir);
    usize len = strlen(up.app_dir);
    while (len > 1 && (up.app_dir[len - 1] == '/' || up.app_dir[len - 1] == '\\'))
        up.app_dir[--len] = '\0';
    char assets[PATH_CAP];
    if (!join_path(assets, sizeof(assets), up.app_dir, "assets") || fds_dir_exists(assets) != 0)
    {
        fds_log(FINFO, "Development layout (no assets/ beside the executable): updates are off");
        return;
    }
    // Read now: once replaced, /proc/self/exe no longer names the new file.
    if (!platform_executable_path(up.executable, sizeof(up.executable)))
    {
        fds_log(FWARN, "Could not find the launcher executable: updates are off");
        return;
    }
    launch_thread();
}

void updater_poll(UpdateStatus *out)
{
    fds_mutex_lock(&up.lock);
    *out = up.status;
    fds_mutex_unlock(&up.lock);
}

void updater_retry(void)
{
    UpdateStatus status;
    updater_poll(&status);
    if (status.stage != UPDATE_FAILED)
        return;
    if (up.started)
        fds_thread_join(&up.thread, NULL);
    up.started = false;
    fds_mutex_lock(&up.lock);
    up.status.error[0] = '\0';
    fds_mutex_unlock(&up.lock);
    launch_thread();
}

void updater_shutdown(void)
{
    if (!up.started)
        return;
    fds_atomic_store_s32(&up.cancel, 1);
    UpdateStatus status;
    updater_poll(&status);
    // Never abandon an install half way; anything else can simply be dropped.
    if (status.stage == UPDATE_INSTALLING || status.stage == UPDATE_UNPACKING || status.stage == UPDATE_DOWNLOADING ||
        status.stage == UPDATE_RESTART || status.stage == UPDATE_FAILED || status.stage == UPDATE_UP_TO_DATE)
        fds_thread_join(&up.thread, NULL);
    else
        fds_thread_detach(&up.thread);
    up.started = false;
}

bool updater_relaunch(void)
{
    if (!up.executable[0])
        return false;
    fds_log(FINFO, "Restarting into the new version: %s", up.executable);
    return platform_relaunch(up.executable);
}
