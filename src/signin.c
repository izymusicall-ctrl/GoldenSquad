#include "signin.h"
#include "auth.h"
#include "pack.h"
#include "task.h"
#include "fds_ext_http.h"
#include <stdio.h>
#include <string.h>

typedef struct
{
    Task task;
    FdsThread thread;
    bool started; // thread exists and has not been joined
    bool handed;  // the outcome went out through signin_poll()
    char pack_url[1024];
    char name[NICK_LIMIT + 1];
    char password[PASSWORD_LIMIT + 1]; // wiped as soon as it was sent
    bool registering;
    Account account; // guarded by task.lock once the thread runs
} SignInJob;

static SignInJob job = {.task = TASK_INIT};

static s32 signin_thread(void *arg)
{
    fds_unused(arg);
    Task *task = &job.task;
    PackInfo info;
    Account account;
    account_init(&account);
    char message[256];
    if (!fds_http_init())
        task_fail(task, "Could not start the network library");
    else if (pack_info(job.pack_url, &info, task))
    {
        if (!info.auth[0])
            task_fail(task, "This build's server has no accounts, just press Play");
        else if (auth_login(info.auth, job.name, job.password, job.registering, &account, message,
                            sizeof(message)) != AUTH_OK)
            task_fail(task, "%s", message);
    }
    auth_wipe(job.password, sizeof(job.password));

    fds_mutex_lock(&task->lock);
    FDS_ASSERT(account_copy(&job.account, &account), "Could not store sign-in account");
    fds_mutex_unlock(&task->lock);
    account_clear(&account);
    task_finish(task);
    return 0;
}

void signin_start(const char *pack_url, const char *name, const char *password, bool registering)
{
    FDS_ASSERT(pack_url && name && password, "Invalid arguments to signin_start()");
    if (job.started)
    {
        TaskStatus status;
        task_poll(&job.task, &status);
        if (status.state == TASK_RUNNING)
            return;
        signin_shutdown();
    }
    task_reset(&job.task);
    job.handed = false;
    account_init(&job.account);
    if (snprintf(job.pack_url, sizeof(job.pack_url), "%s", pack_url) >= (s32)sizeof(job.pack_url) ||
        snprintf(job.name, sizeof(job.name), "%s", name) >= (s32)sizeof(job.name) ||
        strlen(password) >= sizeof(job.password))
    {
        task_fail(&job.task, "The nickname or the password is too long");
        return;
    }
    snprintf(job.password, sizeof(job.password), "%s", password);
    job.registering = registering;
    job.started = fds_thread_create(&job.thread, signin_thread, NULL);
    if (!job.started)
    {
        auth_wipe(job.password, sizeof(job.password));
        task_fail(&job.task, "Could not start signing in");
    }
}

void signin_poll(SignIn *out)
{
    FDS_ASSERT(out, "Invalid arguments to signin_poll()");
    account_init(&out->account);
    TaskStatus status;
    task_poll(&job.task, &status);
    out->state = job.handed ? TASK_IDLE : status.state;
    out->error[0] = '\0';
    if (out->state == TASK_FAILED)
        snprintf(out->error, sizeof(out->error), "%s", status.error);
    if (out->state == TASK_DONE)
    {
        fds_mutex_lock(&job.task.lock);
        FDS_ASSERT(account_copy(&out->account, &job.account), "Could not copy sign-in account");
        account_clear(&job.account);
        fds_mutex_unlock(&job.task.lock);
    }
    if (out->state == TASK_DONE || out->state == TASK_FAILED)
        job.handed = true;
}

void signin_shutdown(void)
{
    if (job.started)
    {
        fds_thread_join(&job.thread, NULL);
        job.started = false;
    }
    account_init(&job.account);
}
