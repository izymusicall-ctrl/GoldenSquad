#include "game.h"
#include "auth.h"
#include "files.h"
#include "minecraft.h"
#include "pack.h"
#include "task.h"
#include "fds_ext_http.h"
#include <string.h>

typedef struct
{
    Task task;
    FdsThread thread;
    bool started; // thread exists and has not been joined
    char pack_url[1024];
    char root[PATH_CAP];
    char game_dir[PATH_CAP];
    char player[NICK_LIMIT + 1];
    Account saved;                     // the launcher's session for `player`, if any
    s32 ram_mb;
    FdsMutex account_lock;
    GameAccount account; // guarded by account_lock, handed out by game_poll()
} Game;

static Game game = {.task = TASK_INIT, .account_lock = FDS_MUTEX_INIT};
static bool reported_account_initialized;
static bool saved_account_initialized;

static void report_account(GameAccountEvent event, const Account *account)
{
    fds_mutex_lock(&game.account_lock);
    if (!reported_account_initialized)
    {
        account_init(&game.account.account);
        reported_account_initialized = true;
    }
    else
        account_clear(&game.account.account);
    game.account.event = event;
    if (account)
        FDS_ASSERT(account_copy(&game.account.account, account), "Could not copy reported game account");
    fds_mutex_unlock(&game.account_lock);
}

// Reports the account outcome and fails the task in one step, so game_poll()
// never shows one without the other.
static bool account_failed(GameAccountEvent event, const char *message)
{
    fds_mutex_lock(&game.account_lock);
    if (!reported_account_initialized)
    {
        account_init(&game.account.account);
        reported_account_initialized = true;
    }
    else
        account_clear(&game.account.account);
    game.account.event = event;
    task_fail(&game.task, "%s", message);
    fds_mutex_unlock(&game.account_lock);
    return false;
}

// Builds whose server has accounts only let signed in players through, with
// the session the account window got (signin.h) while the server still
// accepts it. `account` stays empty for builds without accounts.
static bool sign_in(const PackInfo *info, Account *account, Task *task)
{
    SB tmp = sb_from_cstr(info->auth);
    SB tmp2 = sb_from_cstr(game.player);
    account_init(account);
    if (!info->auth[0])
        return true;
    if (!game.saved.token.count || !strbuf_eq_sb(&game.saved.server, &tmp) ||
        !strbuf_eq_sb(&game.saved.name, &tmp2))
        return account_failed(GAME_ACCOUNT_NEED_PASSWORD, "Sign in to play on this server");
    task_stage(task, "Signing in", 0, false);
    char message[256];
    const AuthResult result = auth_check(&game.saved, message, sizeof(message));
    if (result == AUTH_UNREACHABLE)
        return task_fail(task, "%s", message);
    if (result != AUTH_OK)
    {
        fds_log(FINFO, "The saved session of %s has expired", game.player);
        return account_failed(GAME_ACCOUNT_NEED_PASSWORD, "Your session has expired, sign in again");
    }
    FDS_ASSERT(account_copy(account, &game.saved), "Could not copy saved game account");
    report_account(GAME_ACCOUNT_SIGNED_IN, account);
    return true;
}

static s32 game_thread(void *arg)
{
    fds_unused(arg);
    Task *task = &game.task;
    if (!fds_http_init())
    {
        task_fail(task, "Could not start the network library");
        return 0;
    }
    PackInfo info;
    Account account;
    account_init(&account);
    if (!pack_install(game.pack_url, game.game_dir, &info, task) || !sign_in(&info, &account, task))
    {
        account_clear(&account);
        return 0;
    }
    const GameSetup setup = {
        .root = game.root,
        .game_dir = game.game_dir,
        .minecraft = info.minecraft,
        .neoforge = info.neoforge,
        .player = game.player,
        .ram_mb = game.ram_mb,
    };
    PlatformProcess minecraft;
    if (!minecraft_install(&setup, task))
    {
        account_clear(&account);
        return 0;
    }
    const bool handed_off = auth_handoff(game.game_dir, &account);
    account_clear(&account);
    if (!handed_off)
    {
        task_fail(task, "Could not pass the sign-in to the game, check the install folder");
        return 0;
    }
    if (!minecraft_launch(&setup, &minecraft, task))
        return 0;

    // The launcher hides while the game runs and comes back when it closes.
    task_playing(task);
    s32 exit_code = 0;
    while (!platform_process_wait(&minecraft, 250, &exit_code))
    {
        if (task_cancelled(task))
        {
            // The launcher is closing: the game goes on without it.
            platform_process_release(&minecraft);
            return 0;
        }
    }
    fds_log(FINFO, "Minecraft exited with code %d", exit_code);
    if (exit_code != 0)
        task_fail(task, "Minecraft closed with an error (code %d), see logs/latest.log", exit_code);
    task_finish(task);
    return 0;
}

void game_start(const char *pack_url, const char *root, const char *build_id, const char *player,
                const Account *account, s32 ram_mb)
{
    FDS_ASSERT(pack_url && root && build_id && player, "Invalid arguments to game_start()");
    if (game.started)
    {
        TaskStatus status;
        task_poll(&game.task, &status);
        if (status.state == TASK_RUNNING || status.state == TASK_PLAYING)
            return;
        fds_thread_join(&game.thread, NULL);
        game.started = false;
    }

    task_reset(&game.task);
    report_account(GAME_ACCOUNT_NONE, NULL);
    const s32 url_len = snprintf(game.pack_url, sizeof(game.pack_url), "%s", pack_url);
    const s32 player_len = snprintf(game.player, sizeof(game.player), "%s", player);
    if (url_len <= 0 || (usize)url_len >= sizeof(game.pack_url) || player_len <= 0 ||
        (usize)player_len >= sizeof(game.player) || snprintf(game.root, sizeof(game.root), "%s", root) <= 0 ||
        !files_join(game.game_dir, sizeof(game.game_dir), root, build_id))
    {
        task_fail(&game.task, "The install folder path is too long");
        return;
    }
    account_init(&game.saved);
    saved_account_initialized = true;
    if (account)
        FDS_ASSERT(account_copy(&game.saved, account), "Could not copy saved account for game start");
    game.ram_mb = ram_mb;
    if (!fds_thread_create(&game.thread, game_thread, NULL))
    {
        task_fail(&game.task, "Could not start preparing the game");
        return;
    }
    game.started = true;
}

bool game_move_install(const char *from, const char *to)
{
    FDS_ASSERT(from && to, "Invalid arguments to game_move_install()");
    if (!strcmp(from, to))
        return true;
    // What minecraft.c and pack.c install, as named in minecraft.h.
    const char *names[2 + BUILD_COUNT] = {"minecraft", "runtime"};
    for (usize i = 0; i < BUILD_COUNT; i++)
        names[2 + i] = builds[i].id;

    bool moved[array_len(names)] = {0};
    bool ok = true;
    for (usize i = 0; i < array_len(names) && ok; i++)
    {
        char src[PATH_CAP], dst[PATH_CAP];
        ok = files_join(src, sizeof(src), from, names[i]) && files_join(dst, sizeof(dst), to, names[i]);
        if (!ok || fds_dir_exists(src) != 0 || fds_dir_exists(dst) == 0)
            continue;
        moved[i] = ok = fds_rename(src, dst) == 0;
        if (ok)
            fds_log(FINFO, "Moved %s to %s", src, dst);
        else
            fds_log(FERROR, "Could not move %s to %s", src, dst);
    }
    for (usize i = 0; i < array_len(names) && !ok; i++)
    {
        char src[PATH_CAP], dst[PATH_CAP];
        if (moved[i] && files_join(src, sizeof(src), from, names[i]) && files_join(dst, sizeof(dst), to, names[i]) &&
            fds_rename(dst, src) != 0)
            fds_log(FERROR, "Could not move %s back to %s", dst, src);
    }
    return ok;
}

void game_poll(TaskStatus *out, GameAccount *account)
{
    FDS_ASSERT(out && account, "Invalid arguments to game_poll()");
    account_init(&account->account);
    fds_mutex_lock(&game.account_lock);
    if (!reported_account_initialized)
    {
        account_init(&game.account.account);
        reported_account_initialized = true;
    }
    task_poll(&game.task, out);
    account->event = game.account.event;
    FDS_ASSERT(account_copy(&account->account, &game.account.account), "Could not copy polled game account");
    account_clear(&game.account.account);
    game.account.event = GAME_ACCOUNT_NONE;
    fds_mutex_unlock(&game.account_lock);
}

void game_shutdown(void)
{
    if (game.started)
    {
        task_cancel(&game.task);
        fds_thread_join(&game.thread, NULL);
        game.started = false;
    }
    if (reported_account_initialized)
    {
        fds_mutex_lock(&game.account_lock);
        account_clear(&game.account.account);
        game.account.event = GAME_ACCOUNT_NONE;
        fds_mutex_unlock(&game.account_lock);
        reported_account_initialized = false;
    }
    if (saved_account_initialized)
    {
        account_clear(&game.saved);
        saved_account_initialized = false;
    }
}
