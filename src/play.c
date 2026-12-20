#include "play.h"
#include "account.h"
#include "game.h"
#include <math.h>
#include <stdio.h>

void play_start(App *a)
{
    a->progress = 0;
    const Build *build = &builds[a->selected];
    if (!build->pack)
    {
        a->state = UNAVAILABLE;
        return;
    }
    // Without a session the account window asks first; Play comes after.
    if (!app_signed_in(a))
    {
        account_open(a, false, NULL);
        return;
    }
    char *root = fds_path_format(&a->install_dir, FDS_PATH_NATIVE);
    if (!root)
    {
        a->state = LAUNCH_FAILED;
        snprintf(a->task.error, sizeof(a->task.error), "Choose an install folder in the settings");
        return;
    }
    game_start(build->pack, root, build->id, sb_to_cstr(&a->nickname), &a->account, a->ram);
    fds_free(root);
    a->state = PREPARING;
}

void play_poll(App *a)
{
    if (a->state != PREPARING && a->state != PLAYING)
        return;
    GameAccount account;
    game_poll(&a->task, &account);
    // No total means a step whose length is unknown, shown as a spinner.
    a->progress = a->task.total > 0 ? fminf(1, (f32)a->task.done / (f32)a->task.total) : -1;

    if (a->task.state == TASK_PLAYING && a->state != PLAYING)
    {
        a->state = PLAYING;
        a->progress = 0;
    }
    else if (a->task.state == TASK_DONE || a->task.state == TASK_FAILED)
    {
        a->state = a->task.state == TASK_DONE ? READY : LAUNCH_FAILED;
        a->progress = 0;
    }

    // After the state: a start that needs the password ends in NEED_PASSWORD.
    if (account.event == GAME_ACCOUNT_SIGNED_IN)
        account_accept(a, &account.account);
    else if (account.event == GAME_ACCOUNT_NEED_PASSWORD)
        account_expired(a, a->task.error);
}
