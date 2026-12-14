#ifndef GS_TASK_H
#define GS_TASK_H
#include "app.h"

// Progress of work done on a background thread. The worker reports through
// the functions below; the UI reads a copy with task_poll(). Any thread may
// call any of them.
typedef struct
{
    FdsMutex lock;
    TaskStatus status; // guarded by lock
    s32 cancel;        // atomic
} Task;

#define TASK_INIT {.lock = FDS_MUTEX_INIT}

// Starts a new step: `stage` is what the player reads, `total` what `done`
// counts up to (bytes when `bytes` is set, otherwise items).
void task_stage(Task *task, const char *stage, s64 total, bool bytes);
void task_add(Task *task, s64 amount);
void task_item(Task *task, const char *item);
// Records why the task failed and returns false, so `return task_fail(...)`
// ends a step.
bool task_fail(Task *task, const char *fmt, ...) FDS_PRINTF_FMT(2, 3);
// The game is running: the UI steps aside until task_finish().
void task_playing(Task *task);
void task_finish(Task *task);

void task_reset(Task *task);
void task_cancel(Task *task);
bool task_cancelled(Task *task);
void task_poll(Task *task, TaskStatus *out);
#endif
