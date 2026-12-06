#include "app.h"
#include <math.h>
#include <string.h>
#define FDS_PROFILE_ENABLE
#include "fds_profile.h"

static Control target_at(const App *a, const Layout *l, Vector2 mouse)
{
    FDS_PROFILE_SCOPE("Target at");
    if (a->modal)
    {
        Rectangle hit = l->slider;
        hit.y -= theme.thumb;
        hit.height += 2 * theme.thumb;
        hit.x -= theme.thumb;
        hit.width += 2 * theme.thumb;
        if (CheckCollisionPointRec(mouse, hit))
            return SLIDER;
        if (CheckCollisionPointRec(mouse, l->save))
            return SAVE;
        return NONE;
    }
    if (CheckCollisionPointRec(mouse, l->nick))
        return NICK;
    if (CheckCollisionPointRec(mouse, l->settings))
        return SETTINGS;
    if (CheckCollisionPointRec(mouse, l->play) && a->state != PREPARING)
        return PLAY;
    for (int i = 0; i < BUILD_COUNT; i++)
        if (CheckCollisionPointRec(mouse, l->builds[i]))
            return (Control)(BUILD_FIRST + i);
    for (int i = 0; i < NEWS_COUNT; i++)
        if (CheckCollisionPointRec(mouse, l->news[i]))
            return (Control)(NEWS_FIRST + i);
    return NONE;
}
static void edit_nickname(App *a)
{
    FDS_PROFILE_SCOPE("Edit nickname");
    size_t len = strlen(a->nickname);
    for (int ch = GetCharPressed(); ch; ch = GetCharPressed())
    {
        bool valid = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                     (ch >= '0' && ch <= '9') || ch == '_';
        if (valid && len < NICK_LIMIT)
        {
            a->nickname[len++] = (char)ch;
            a->nickname[len] = '\0';
            a->caret_epoch = GetTime();
        }
    }
    if (len &&
        (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
    {
        a->nickname[len - 1] = '\0';
        a->caret_epoch = GetTime();
    }
    if (IsKeyPressed(KEY_ENTER))
        a->editing = false;
}
static void activate(App *a, Control c)
{
    FDS_PROFILE_SCOPE("Activate control");
    if (c >= BUILD_FIRST && c <= BUILD_LAST && a->state != PREPARING)
    {
        a->selected = (size_t)(c - BUILD_FIRST);
        a->progress = 0;
        a->state = READY;
    }
    else if (c == SETTINGS)
    {
        a->modal = true;
        a->draft_ram = a->ram;
        a->anim.ram = (float)(a->ram - RAM_MIN) / (RAM_MAX - RAM_MIN);
    }
    else if (c == SAVE)
    {
        a->ram = a->draft_ram;
        a->modal = false;
    }
    else if (c == PLAY)
    {
        a->progress = 0;
        a->state = a->nickname[0] ? PREPARING : NEED_NICK;
        if (a->state == NEED_NICK)
        {
            a->editing = true;
            a->caret_epoch = GetTime();
        }
    }
}
static inline bool approach(float *value, float target, float dt)
{
    FDS_PROFILE_SCOPE("Approach value");
    const float rate = 14, epsilon = 0.002f;
    *value += (target - *value) * fminf(1, rate * dt);
    if (fabsf(target - *value) <= epsilon)
    {
        *value = target;
        return false;
    }
    return true;
}
bool app_update(App *a, const Layout *l, float dt)
{
    FDS_PROFILE_SCOPE("App update");
    Vector2 mouse = GetMousePosition();
    bool focused = IsWindowFocused();
    Control hover = focused ? target_at(a, l, mouse) : NONE;
    if (!focused)
    {
        a->editing = false;
        a->held = NONE;
    }
    if (IsKeyPressed(KEY_ESCAPE))
    {
        a->modal = false;
        a->editing = false;
        a->held = NONE;
        hover = NONE;
    }
    else if (focused)
    {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            a->held = hover;
            a->editing = hover == NICK;
            if (a->editing)
                a->caret_epoch = GetTime();
        }
        if (a->modal && a->held == SLIDER)
        {
            float value =
                fminf(1, fmaxf(0, (mouse.x - l->slider.x) / l->slider.width));
            a->draft_ram =
                RAM_MIN +
                (int)roundf(value * (RAM_MAX - RAM_MIN) / (float)RAM_STEP) * RAM_STEP;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            if (a->held == hover)
                activate(a, hover);
            a->held = NONE;
        }
        if (a->editing && !a->modal)
            edit_nickname(a);
    }
    if (a->state == PREPARING)
    {
        const float preview_seconds = 2.0f;
        a->progress = fminf(1, a->progress + dt / preview_seconds);
        if (a->progress >= 1)
            a->state = PREPARED;
    }
    bool moving = false;
    for (int i = 1; i < CONTROL_COUNT; i++)
    {
        if (a->modal && i < SLIDER)
        {
            a->anim.hover[i] = 0;
            continue;
        }
        float target = (hover == (Control)i || (i == NICK && a->editing)) ? 1 : 0;
        if (approach(&a->anim.hover[i], target, dt))
            moving = true;
    }
    if (approach(&a->anim.press, a->held == PLAY ? 1 : 0, dt))
        moving = true;
    if (a->modal && approach(&a->anim.ram, (float)(a->draft_ram - RAM_MIN) / (RAM_MAX - RAM_MIN), dt))
        moving = true;
    return moving || a->editing || a->state == PREPARING;
}
