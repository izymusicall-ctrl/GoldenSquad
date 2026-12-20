#include "account.h"
#include "auth.h"
#include "settings.h"
#include "signin.h"
#include <stdio.h>
#include <string.h>

#define NICK_MIN         3
#define NEW_PASSWORD_MIN 6 // the server's default; it has the last word

bool app_signed_in(const App *a)
{
    return a->account.name[0] && a->nickname.items && !strcmp(a->account.name, a->nickname.items);
}

static void wipe_text(SB *text)
{
    auth_wipe(text->items, text->capacity);
    text->count = 0;
}

static void set_error(App *a, const char *error)
{
    snprintf(a->account_error, sizeof(a->account_error), "%s", error ? error : "");
}

static void set_nickname(App *a, const char *name)
{
    if (!strcmp(sb_to_cstr(&a->nickname), name))
        return;
    sb_free(&a->nickname);
    a->nickname = sb_from_cstr(name);
}

static bool same_session(const Account *x, const Account *y)
{
    return !strcmp(x->name, y->name) && !strcmp(x->token, y->token) && !strcmp(x->server, y->server);
}

// The pack.json that names the account server: the selected build's, or the
// first build that has one.
static const char *account_pack(const App *a)
{
    if (builds[a->selected].pack)
        return builds[a->selected].pack;
    for (usize i = 0; i < BUILD_COUNT; i++)
        if (builds[i].pack)
            return builds[i].pack;
    return NULL;
}

void account_open(App *a, bool registering, const char *error)
{
    a->account_window = true;
    a->registering = registering;
    set_error(a, error);
    app_edit(a, a->nickname.count >= NICK_MIN ? EDIT_PASSWORD : EDIT_NICK);
}

void account_close(App *a)
{
    a->account_window = false;
    a->editing = EDIT_NONE;
    if (a->signing_in)
        return;
    wipe_text(&a->password);
    wipe_text(&a->password_repeat);
    // A nickname edited and then abandoned would silently sign the player out.
    if (a->account.name[0])
        set_nickname(a, a->account.name);
}

void account_show_tab(App *a, bool registering)
{
    a->registering = registering;
    set_error(a, NULL);
}

// What is wrong with the form, and the field to fix it in; NULL when the
// server can be asked.
static const char *form_error(App *a, EditField *fix)
{
    if (a->nickname.count < NICK_MIN)
    {
        *fix = EDIT_NICK;
        return "The nickname needs 3 to 16 letters, digits or _";
    }
    *fix = EDIT_PASSWORD;
    if (a->password.count == 0)
        return "Enter your password";
    if (a->registering && a->password.count < NEW_PASSWORD_MIN)
        return "The password needs at least 6 characters";
    if (a->registering && strcmp(sb_to_cstr(&a->password), sb_to_cstr(&a->password_repeat)) != 0)
    {
        wipe_text(&a->password_repeat);
        *fix = EDIT_REPEAT;
        return "The passwords do not match, type the second one again";
    }
    *fix = EDIT_NONE;
    return account_pack(a) ? NULL : "No build has a server with accounts yet";
}

void account_submit(App *a)
{
    if (a->signing_in)
        return;
    EditField fix = EDIT_NONE;
    const char *error = form_error(a, &fix);
    if (error)
    {
        set_error(a, error);
        if (fix != EDIT_NONE)
            app_edit(a, fix);
        return;
    }
    signin_start(account_pack(a), sb_to_cstr(&a->nickname), sb_to_cstr(&a->password), a->registering);
    wipe_text(&a->password_repeat);
    set_error(a, NULL);
    a->editing = EDIT_NONE;
    a->signing_in = true;
}

void account_poll(App *a)
{
    if (!a->signing_in)
        return;
    SignIn result;
    signin_poll(&result);
    if (result.state != TASK_DONE && result.state != TASK_FAILED)
        return;
    a->signing_in = false;
    if (result.state == TASK_DONE)
    {
        account_accept(a, &result.account);
        auth_wipe(&result.account, sizeof(result.account));
        return;
    }
    // A refusal stays in the window, with the password to type again.
    wipe_text(&a->password);
    wipe_text(&a->password_repeat);
    set_error(a, result.error);
    if (a->account_window)
        app_edit(a, EDIT_PASSWORD);
}

void account_accept(App *a, const Account *session)
{
    FDS_ASSERT(session && session->name[0] && session->token[0], "Invalid arguments to account_accept()");
    wipe_text(&a->password);
    wipe_text(&a->password_repeat);
    a->account_window = false;
    if (a->editing != EDIT_PATH)
        a->editing = EDIT_NONE;
    if (a->state == NEED_PASSWORD)
        a->state = READY;
    // The server spells the name its own way, and the game must use that.
    set_nickname(a, session->name);
    if (same_session(&a->account, session))
        return;
    a->account = *session;
    settings_save(a);
}

void account_expired(App *a, const char *reason)
{
    if (app_signed_in(a))
    {
        auth_wipe(&a->account, sizeof(a->account));
        settings_save(a);
    }
    a->state = NEED_PASSWORD;
    account_open(a, false, reason);
}

void account_sign_out(App *a)
{
    if (!a->account.name[0])
        return;
    auth_logout_start(&a->account);
    auth_wipe(&a->account, sizeof(a->account));
    settings_save(a);
    if (a->state == NEED_PASSWORD)
        a->state = READY;
}
