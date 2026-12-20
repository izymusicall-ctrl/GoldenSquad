#include "status.h"
#include "version.h"
#include <stdio.h>

#define MEGABYTE (1024.0 * 1024.0)

const char *status_player(const App *a)
{
    if (app_signed_in(a))
        return a->account.name;
    return a->nickname.items && a->nickname.count > 0 ? a->nickname.items : "";
}

const char *status_update_check(const App *a)
{
    switch (a->update.stage)
    {
    case UPDATE_CHECKING:
        return "checking for updates";
    case UPDATE_UP_TO_DATE:
        return "up to date";
    case UPDATE_FAILED:
        return a->update.latest[0] ? "update available" : "offline";
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
        break;
    }
    return "";
}

StatusLine status_settings(const App *a)
{
    if (a->settings_error)
        return (StatusLine){a->settings_error, TONE_PROBLEM};
    if (a->picking)
        return (StatusLine){"Choose a folder in the dialog", TONE_HINT};
    if (a->editing == EDIT_PATH)
        return (StatusLine){"Type a full path, Enter to finish", TONE_HINT};
    return (StatusLine){"Click the path to type it yourself", TONE_HINT};
}

StatusLine status_account(const App *a)
{
    if (a->signing_in)
        return (StatusLine){"Asking the server...", TONE_BUSY};
    if (a->account_error[0])
        return (StatusLine){a->account_error, TONE_PROBLEM};
    if (a->registering)
        return (StatusLine){"The first account with a nickname keeps it. Use at least 6 characters.", TONE_HINT};
    return (StatusLine){"Tab moves between the fields, Enter signs in", TONE_HINT};
}

void status_play(const App *a, PlayStatus *out)
{
    FDS_ASSERT(out != NULL, "Play status output is NULL");
    const Build *build = &builds[a->selected];
    const TaskStatus *task = &a->task;
    out->busy = a->state == PREPARING;
    out->problem = a->state == NEED_PASSWORD || a->state == UNAVAILABLE || a->state == LAUNCH_FAILED;
    out->title = out->busy ? "Preparing" : "Play";

    const char *line = "Ready to launch";
    switch (a->state)
    {
    case READY:
        break;
    case PREPARING:
        line = task->stage;
        break;
    case PLAYING:
        line = "Minecraft is running";
        break;
    case UNAVAILABLE:
        line = "This build is not available yet";
        break;
    case NEED_PASSWORD:
    case LAUNCH_FAILED:
        line = task->error;
        break;
    }
    if (out->busy && task->item[0])
        snprintf(out->line, sizeof(out->line), "%s: %s", task->stage, task->item);
    else
        snprintf(out->line, sizeof(out->line), "%s", line);

    if (!out->busy)
        snprintf(out->detail, sizeof(out->detail), "%s  ·  %s", build->name, build->version);
    else if (task->bytes && task->total > 0)
        snprintf(out->detail, sizeof(out->detail), "%s  ·  %.0f / %.0f MB", build->name,
                 (f64)task->done / MEGABYTE, (f64)task->total / MEGABYTE);
    else if (task->total > 0)
        snprintf(out->detail, sizeof(out->detail), "%s  ·  %d%%", build->name, (s32)(100 * a->progress));
    else
        snprintf(out->detail, sizeof(out->detail), "%s", build->name);
}

void status_updating(const App *a, UpdateProgress *out)
{
    FDS_ASSERT(out != NULL, "Update progress output is NULL");
    const UpdateStatus *u = &a->update;
    const f32 measured = u->total > 0 ? (f32)u->done / (f32)u->total : 0;
    *out = (UpdateProgress){
        .step = (s32)u->step - (s32)UPDATE_DOWNLOADING,
        .stage = "Restarting",
        .item = u->item,
        .progress = 1,
        .unmeasured = u->stage == UPDATE_UNPACKING,
        .failed = u->stage == UPDATE_FAILED,
    };
    switch (u->step)
    {
    case UPDATE_DOWNLOADING:
        out->stage = "Downloading";
        out->progress = measured;
        if (u->speed > 0)
            snprintf(out->detail, sizeof(out->detail), "%.1f MB / %.1f MB  ·  %.1f MB/s", (f64)u->done / MEGABYTE,
                     (f64)u->total / MEGABYTE, u->speed / MEGABYTE);
        else
            snprintf(out->detail, sizeof(out->detail), "%.1f MB / %.1f MB", (f64)u->done / MEGABYTE,
                     (f64)u->total / MEGABYTE);
        break;
    case UPDATE_UNPACKING:
        out->stage = "Unpacking";
        break;
    case UPDATE_INSTALLING:
        out->stage = "Installing";
        out->progress = measured;
        snprintf(out->detail, sizeof(out->detail), "%lld / %lld files", (long long)u->done, (long long)u->total);
        break;
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_CHECKING:
    case UPDATE_UP_TO_DATE:
    case UPDATE_RESTART:
    case UPDATE_FAILED:
        out->item = "Everything is in place";
        snprintf(out->detail, sizeof(out->detail), "Starting v%s", u->latest);
        break;
    }
    if (out->failed)
        out->stage = "Stopped";
}

void status_startup(const App *a, f32 shown, char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to status_startup()");
    // The first two steps are over before the window shows; they are named
    // for a moment each so the splash reads as a start, not as a freeze.
    if (shown < 0.45f)
    {
        snprintf(out, cap, "Loading assets");
        return;
    }
    if (shown < 0.9f)
    {
        snprintf(out, cap, "Loading news  ·  %d %s", a->feed.count, a->feed.count == 1 ? "article" : "articles");
        return;
    }
    switch (a->update.stage)
    {
    case UPDATE_IDLE:
    case UPDATE_CHECKING:
        snprintf(out, cap, "Checking for updates");
        break;
    case UPDATE_DISABLED:
        snprintf(out, cap, "Development build  ·  updates are off");
        break;
    case UPDATE_UP_TO_DATE:
        snprintf(out, cap, "Up to date  ·  v%s", LAUNCHER_VERSION);
        break;
    case UPDATE_FAILED:
        if (!a->update.latest[0])
        {
            snprintf(out, cap, "Offline  ·  update check skipped");
            break;
        }
        snprintf(out, cap, "Update found  ·  v%s", a->update.latest);
        break;
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
        snprintf(out, cap, "Update found  ·  v%s", a->update.latest);
        break;
    }
}
