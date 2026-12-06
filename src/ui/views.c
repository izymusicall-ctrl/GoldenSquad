#include "views.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>
#define FDS_PROFILE_ENABLE
#include "fds_profile.h"

void fit_initial_window(void)
{
    FDS_PROFILE_SCOPE("Fit initial window");
    const s32 monitor = GetCurrentMonitor();
    const Vector2 origin = GetMonitorPosition(monitor);
    Rectangle area = {origin.x, origin.y, (f32)GetMonitorWidth(monitor),
                      (f32)GetMonitorHeight(monitor)};
#ifdef __linux__
    LinuxWorkArea desktop;
    if (linux_get_work_area(&desktop))
    {
        Rectangle usable = GetCollisionRec(
            area, (Rectangle){(f32)desktop.x, (f32)desktop.y,
                              (f32)desktop.width, (f32)desktop.height});
        if (usable.width > 0 && usable.height > 0)
            area = usable;
    }
#endif
    if (area.width > 0 && area.height > 0)
    {
        s32 width = (s32)fmaxf(MIN_W, fminf(WINDOW_W, area.width));
        s32 height = (s32)fmaxf(MIN_H, fminf(WINDOW_H, area.height));
        SetWindowSize(width, height);
        SetWindowPosition(
            (s32)(area.x + fmaxf(0, area.width - (f32)width) / 2),
            (s32)(area.y + fmaxf(0, area.height - (f32)height) / 2));
    }
    SetWindowMinSize(MIN_W, MIN_H);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
}

static void draw_titlebar(const App *a, const Layout *l)
{
    label(a->assets.bold, "GoldenSquad", l->title, theme.body, theme.gold, false);
    DrawLineV((Vector2){0, l->title.height},
              (Vector2){l->window.width, l->title.height}, theme.edge);
}
static void draw_sidebar(const App *a, const Layout *l, double now)
{
    FDS_PROFILE_SCOPE("Draw sidebar");
    panel(l->side, theme.panel, theme.edge, theme.radius);
    Rectangle row = l->nick;
    row.y -= theme.heading;
    row.height = theme.heading;
    label(a->assets.bold, "Nickname", row, theme.caption, theme.muted, false);
    text_input(a, l->nick, a->editing && fmod(now - a->caret_epoch, 1.0) < 0.5);
    row.y = l->builds[0].y - theme.heading - theme.small;
    label(a->assets.bold, "Builds", row, theme.body, theme.ink, false);
    for (size_t i = 0; i < BUILD_COUNT; i++)
        build_card(&a->assets, l->builds[i], &builds[i], a->assets.icons[i],
                   i == a->selected, a->anim.hover[BUILD_FIRST + i]);
    button(a->assets.bold, l->settings, "Settings", a->anim.hover[SETTINGS], 0,
           false);

}
static void draw_hero(const App *a, const Layout *l)
{
    FDS_PROFILE_SCOPE("Draw hero");
    Rectangle r = l->hero;
    Texture2D t = a->assets.canyon;
    DrawRectangleRec(r, theme.panel);
    if (IsTextureValid(t))
    {
        f32 scale = fmaxf(r.width / (f32)t.width, r.height / (f32)t.height);
        f32 w = r.width / scale, h = r.height / scale;
        DrawTexturePro(
            t,
            (Rectangle){((f32)t.width - w) / 2, ((f32)t.height - h) / 2, w, h},
            r, (Vector2){0}, 0, WHITE);
    }
    DrawRectangleGradientV((s32)r.x, (s32)r.y, (s32)r.width, (s32)r.height, BLANK,
                           Fade(theme.bg, 0.94f));
    badge(a->assets.bold, l->badge, "Server preview");
    Rectangle row = {r.x + theme.pad, l->news[0].y - theme.gap - theme.heading,
                     r.width - 2 * theme.pad, theme.heading};
    label(a->assets.regular, "Minecraft server launcher", row, theme.body,
          theme.ink, false);
    row.y -= theme.display;
    row.height = theme.display;
    label(a->assets.bold, "GoldenSquad", row, theme.display, theme.gold, false);
    for (size_t i = 0; i < NEWS_COUNT; i++)
        news_card(&a->assets, l->news[i], &news[i], a->anim.hover[NEWS_FIRST + i]);
}
static void draw_footer(const App *a, const Layout *l)
{
    FDS_PROFILE_SCOPE("Draw footer");
    panel(l->footer, theme.panel, theme.edge, theme.radius);
    char ram[32], pct[16];
    s32 n = snprintf(ram, sizeof ram, "%d MB RAM", a->ram);
    Rectangle row = {l->footer.x + theme.pad, l->footer.y + theme.pad,
                     theme.meta_width - theme.gap, theme.heading};
    if (n >= 0 && (size_t)n < sizeof ram)
        label(a->assets.bold, ram, row, theme.body, theme.ink, false);
    row.y += theme.heading;
    label(a->assets.regular, builds[a->selected].id, row, theme.caption,
          theme.muted, false);
    const char *status = "Ready to launch";
    if (a->state == PREPARING)
        status = "Preparing preview";
    if (a->state == PREPARED)
        status = "Preview ready";
    if (a->state == NEED_NICK)
        status = "Enter a nickname";
    row = l->progress;
    row.y -= theme.heading + theme.small;
    row.height = theme.heading;
    Rectangle status_box = row;
    status_box.width -= theme.button;
    label(a->assets.regular, status, status_box, theme.caption,
          a->state == NEED_NICK ? theme.error : theme.muted, false);
    n = snprintf(pct, sizeof pct, "%d%%", (s32)(100 * a->progress));
    row.x += row.width - theme.button;
    row.width = theme.button;
    if (n >= 0 && (size_t)n < sizeof pct)
        label(a->assets.bold, pct, row, theme.caption, theme.ink, true);
    progress_bar(l->progress, a->progress);
    button(a->assets.bold, l->play, a->state == PREPARING ? "Preparing" : "Play",
           a->anim.hover[PLAY], a->anim.press, true);
}
static void draw_settings_modal(const App *a, const Layout *l)
{
    FDS_PROFILE_SCOPE("Draw settings modal");
    DrawRectangleRec(l->window, Fade(theme.shadow, 0.68f));
    panel(l->modal, theme.panel, theme.edge, theme.radius);
    Rectangle row = {l->modal.x + theme.pad, l->modal.y + theme.pad,
                     l->modal.width - 2 * theme.pad, theme.heading};
    label(a->assets.bold, "Launcher settings", row, theme.heading, theme.ink,
          false);
    row.y = l->slider.y - theme.heading - theme.gap;
    char text[64];
    s32 n = snprintf(text, sizeof text, "Allocated memory   %d MB", a->draft_ram);
    if (n >= 0 && (size_t)n < sizeof text)
        label(a->assets.regular, text, row, theme.body, theme.ink, false);
    slider(l->slider, a->anim.ram, a->anim.hover[SLIDER]);
    button(a->assets.bold, l->save, "Save & close", a->anim.hover[SAVE], 0, true);
}
void render(const App *a, const Layout *l, double now)
{
    FDS_PROFILE_BEGIN("Render");
    ClearBackground(theme.bg);
    draw_titlebar(a, l);
    draw_sidebar(a, l, now);
    draw_hero(a, l);
    draw_footer(a, l);
    FDS_PROFILE_END();
    if (a->modal)
        draw_settings_modal(a, l);
}
