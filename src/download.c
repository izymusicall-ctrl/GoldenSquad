#include "download.h"
#include "files.h"
#include "fds_ext_http.h"
#include <string.h>

// Minecraft's assets are thousands of small files, so several connections
// work through the list at once.
#define DOWNLOAD_WORKERS  8
#define DOWNLOAD_ATTEMPTS 3

typedef struct
{
    Downloads *list;
    const char *temp_dir;
    Task *task;
    s32 next;   // atomic: index of the next entry to fetch
    s32 failed; // atomic: set once any entry failed, the others stop
} Batch;

typedef struct
{
    Batch *batch;
    FdsThread thread;
    s64 reported; // bytes of the current file already added to the task
} Worker;

void downloads_add(Downloads *list, const char *url, const char *path, s64 size, const char *sha1, bool executable)
{
    FDS_ASSERT(list && url && path, "Invalid arguments to downloads_add()");
    if (list->count == list->capacity)
    {
        list->capacity = list->capacity ? 2 * list->capacity : 64;
        list->items = fds_realloc(list->items, list->capacity * sizeof(Download));
    }
    Download *d = &list->items[list->count++];
    *d = (Download){.url = fds_strdup(url), .path = fds_strdup(path), .size = size, .executable = executable};
    if (sha1)
        snprintf(d->sha1, sizeof(d->sha1), "%s", sha1);
}

void downloads_free(Downloads *list)
{
    for (usize i = 0; i < list->count; i++)
    {
        fds_free(list->items[i].url);
        fds_free(list->items[i].path);
    }
    fds_free(list->items);
    *list = (Downloads){0};
}

s64 downloads_size(const Downloads *list)
{
    s64 total = 0;
    for (usize i = 0; i < list->count; i++)
        if (list->items[i].size > 0)
            total += list->items[i].size;
    return total;
}

void downloads_keep_missing(Downloads *list)
{
    usize kept = 0;
    for (usize i = 0; i < list->count; i++)
    {
        Download *d = &list->items[i];
        const bool present = fds_file_exists(d->path) == 0 && (d->size < 0 || (s64)fds_get_file_size(d->path) == d->size);
        if (present)
        {
            fds_free(d->url);
            fds_free(d->path);
        }
        else
            list->items[kept++] = *d;
    }
    list->count = kept;
}

static bool stop(Batch *batch)
{
    return fds_atomic_load_s32(&batch->failed) != 0 || task_cancelled(batch->task);
}

static bool on_progress(void *user, u64 downloaded, u64 total)
{
    fds_unused(total);
    Worker *worker = user;
    task_add(worker->batch->task, (s64)downloaded - worker->reported);
    worker->reported = (s64)downloaded;
    return !stop(worker->batch);
}

static const char *file_name(const char *path)
{
    const char *slash = strrchr(path, '/');
#ifdef _WIN32
    const char *backslash = strrchr(path, '\\');
    if (!slash || (backslash && backslash > slash))
        slash = backslash;
#endif
    return slash ? slash + 1 : path;
}

static bool fail(Batch *batch, const char *what, const Download *d)
{
    fds_atomic_store_s32(&batch->failed, 1);
    return task_fail(batch->task, "%s %s", what, file_name(d->path));
}

static bool fetch(Worker *worker, FdsHttpContext *http, usize index)
{
    Batch *batch = worker->batch;
    const Download *d = &batch->list->items[index];
    char name[32], temp[PATH_CAP];
    snprintf(name, sizeof(name), "%zu", index);
    if (!files_join(temp, sizeof(temp), batch->temp_dir, name))
        return fail(batch, "The path is too long for", d);

    FdsHttpOptions options = fds_http_options_default();
    options.user_agent = "GoldenSquad-Launcher";
    options.connect_timeout_ms = 15000;
    options.progress = on_progress;
    options.progress_user = worker;

    task_item(batch->task, file_name(d->path));
    FdsHttpResponse response = {0};
    for (s32 attempt = 0; attempt < DOWNLOAD_ATTEMPTS; attempt++)
    {
        // A retry starts the file over, so take back what it counted.
        task_add(batch->task, -worker->reported);
        worker->reported = 0;
        response = fds_http_download_file(http, d->url, temp, &options);
        if (response.result != FDS_HTTP_NETWORK_ERROR)
            break;
        fds_log(FWARN, "Retrying %s: %s", d->url, response.error);
    }
    if (stop(batch))
        return false;
    if (response.result != FDS_HTTP_OK)
    {
        fds_atomic_store_s32(&batch->failed, 1);
        fds_log(FERROR, "{s}", fds_http_result_string(response.result));
        return task_fail(batch->task, "Could not download %s: %s", file_name(d->path),
                         response.error[0] ? response.error : fds_http_result_string(response.result));
    }

    char sha[SHA1_HEX_SIZE];
    if ((d->size >= 0 && (s64)response.bytes_written != d->size) ||
        (d->sha1[0] && (!sha1_file(temp, sha) || strcmp(sha, d->sha1) != 0)))
        return fail(batch, "Damaged download, try again:", d);
    if (d->size < 0)
        task_add(batch->task, -worker->reported);
    worker->reported = 0;

    if (d->executable && !platform_make_executable(temp))
        return fail(batch, "Could not make executable:", d);
    if (fds_dir_create_parents(d->path) != 0 || !platform_replace_file(temp, d->path))
        return fail(batch, "Could not write", d);
    return true;
}

static s32 worker_thread(void *arg)
{
    Worker *worker = arg;
    Batch *batch = worker->batch;
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
    {
        fds_atomic_store_s32(&batch->failed, 1);
        task_fail(batch->task, "Could not start a network connection");
        return 0;
    }
    while (!stop(batch))
    {
        const s32 index = fds_atomic_add_s32(&batch->next, 1);
        if (index < 0 || (usize)index >= batch->list->count || !fetch(worker, http, (usize)index))
            break;
    }
    fds_http_context_destroy(http);
    return 0;
}

bool downloads_run(Downloads *list, const char *temp_dir, Task *task)
{
    FDS_ASSERT(list && temp_dir && task, "Invalid arguments to downloads_run()");
    if (list->count == 0)
        return !task_cancelled(task);
    if (fds_dir_create_all(temp_dir) != 0)
        return task_fail(task, "Could not write to %s", temp_dir);

    Batch batch = {.list = list, .temp_dir = temp_dir, .task = task};
    Worker workers[DOWNLOAD_WORKERS];
    s32 started = 0;
    for (s32 i = 0; i < DOWNLOAD_WORKERS && (usize)i < list->count; i++)
    {
        workers[i] = (Worker){.batch = &batch};
        if (!fds_thread_create(&workers[i].thread, worker_thread, &workers[i]))
            break;
        started++;
    }
    if (started == 0)
        task_fail(task, "Could not start downloading");
    for (s32 i = 0; i < started; i++)
        fds_thread_join(&workers[i].thread, NULL);
    fds_dir_delete_force(temp_dir);
    return started > 0 && !stop(&batch);
}
