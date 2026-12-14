#include "task.h"
#include <stdarg.h>
#include <stdio.h>

void task_stage(Task *task, const char *stage, s64 total, bool bytes)
{
    FDS_ASSERT(task && stage, "Invalid arguments to task_stage()");
    fds_mutex_lock(&task->lock);
    snprintf(task->status.stage, sizeof(task->status.stage), "%s", stage);
    task->status.item[0] = '\0';
    task->status.done = 0;
    task->status.total = total;
    task->status.bytes = bytes;
    fds_mutex_unlock(&task->lock);
    fds_log(FINFO, "%s", stage);
}

void task_add(Task *task, s64 amount)
{
    FDS_ASSERT(task, "Invalid arguments to task_add()");
    fds_mutex_lock(&task->lock);
    task->status.done += amount;
    fds_mutex_unlock(&task->lock);
}

void task_item(Task *task, const char *item)
{
    FDS_ASSERT(task && item, "Invalid arguments to task_item()");
    fds_mutex_lock(&task->lock);
    snprintf(task->status.item, sizeof(task->status.item), "%s", item);
    fds_mutex_unlock(&task->lock);
}

bool task_fail(Task *task, const char *fmt, ...)
{
    FDS_ASSERT(task && fmt, "Invalid arguments to task_fail()");
    fds_mutex_lock(&task->lock);
    // The first failure is the cause; later ones are its consequences.
    if (task->status.state != TASK_FAILED)
    {
        va_list args;
        va_start(args, fmt);
        vsnprintf(task->status.error, sizeof(task->status.error), fmt, args);
        va_end(args);
        task->status.state = TASK_FAILED;
        fds_log(FWARN, "%s", task->status.error);
    }
    fds_mutex_unlock(&task->lock);
    return false;
}

void task_playing(Task *task)
{
    FDS_ASSERT(task, "Invalid arguments to task_playing()");
    fds_mutex_lock(&task->lock);
    if (task->status.state == TASK_RUNNING)
        task->status.state = TASK_PLAYING;
    fds_mutex_unlock(&task->lock);
}

void task_finish(Task *task)
{
    FDS_ASSERT(task, "Invalid arguments to task_finish()");
    fds_mutex_lock(&task->lock);
    if (task->status.state == TASK_RUNNING || task->status.state == TASK_PLAYING)
        task->status.state = TASK_DONE;
    fds_mutex_unlock(&task->lock);
}

void task_reset(Task *task)
{
    FDS_ASSERT(task, "Invalid arguments to task_reset()");
    fds_atomic_store_s32(&task->cancel, 0);
    fds_mutex_lock(&task->lock);
    task->status = (TaskStatus){.state = TASK_RUNNING};
    fds_mutex_unlock(&task->lock);
}

void task_cancel(Task *task)
{
    FDS_ASSERT(task, "Invalid arguments to task_cancel()");
    fds_atomic_store_s32(&task->cancel, 1);
}

bool task_cancelled(Task *task)
{
    FDS_ASSERT(task, "Invalid arguments to task_cancelled()");
    return fds_atomic_load_s32(&task->cancel) != 0;
}

void task_poll(Task *task, TaskStatus *out)
{
    FDS_ASSERT(task && out, "Invalid arguments to task_poll()");
    fds_mutex_lock(&task->lock);
    *out = task->status;
    fds_mutex_unlock(&task->lock);
}
