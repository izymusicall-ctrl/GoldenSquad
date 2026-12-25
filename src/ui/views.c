#include "views.h"
#include "widgets.h"
#include "theme.h"
#include "version.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <rlgl.h>
#include <rlgl.h>
#ifdef __linux__
#include "platforms/linux/linux.h"
#endif


static f32 clamp01(f32 t)
{
    return fminf(1, fmaxf(0, t));
}

static f32 ease_out(f32 t)
{
    t = clamp01(t);
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

static f32 ease_in_out(f32 t)
{
    t = clamp01(t);
    return t < 0.5f ? 4 * t * t * t : 1 - (2 - 2 * t) * (2 - 2 * t) * (2 - 2 * t) / 2;
}

// Overshoots a little before settling, for things that pop into view.
static f32 ease_out_back(f32 t)
{
    const f32 c = 1.7f, u = clamp01(t) - 1;
    return 1 + (c + 1) * u * u * u + c * u * u;
}

// How far a part of the launcher has slid into place as the splash curtain
// opens: 0 still hidden .. 1 in place. Later `delay`s arrive later.
static f32 entrance(const AppState *a, f32 delay)
{
    return ease_out((a->anim->open - delay) / (1 - delay));
}

static f32 hero_shift(const AppState *a)
{
    return -60 * (1 - entrance(a, 0.2f));
}

void fit_initial_window(void)
{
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

static void draw_background(const AppState *a, const Layout *l)
{

    const Rectangle r = l->window;
    const Texture2D t = a->assets->canyon;
    ClearBackground(theme.bg);
    if (IsTextureValid(t))
    {
        f32 scale = fmaxf(r.width / (f32)t.width, r.height / (f32)t.height);
        f32 w = r.width / scale, h = r.height / scale;
        // Keep the arch (right side of the artwork) in view when cropping.
        Rectangle src = {((f32)t.width - w) * 0.7f, ((f32)t.height - h) / 2, w, h};
        DrawTexturePro(t, src, r, (Vector2){0}, 0, WHITE);
    }
    const s32 w = (s32)r.width, h = (s32)r.height;
    DrawRectangleRec(r, Fade(theme.bg, 0.18f));
    DrawRectangleGradientH(0, 0, (s32)(r.width * 0.62f), h, Fade(theme.bg, 0.94f), Fade(theme.bg, 0));
    DrawRectangleGradientV(0, 0, w, (s32)(theme.topbar * 1.6f), Fade(theme.bg, 0.8f), Fade(theme.bg, 0));
    DrawRectangleGradientV(0, (s32)(r.height * 0.45f), w, h - (s32)(r.height * 0.45f), Fade(theme.bg, 0),
                           Fade(theme.bg, 0.92f));
}

static void draw_topbar(const AppState *a, const Layout *l, f64 now)
{

    const Rectangle b = l->brand;
    coin(a->assets->bold, (Vector2){b.x + 14, b.y + b.height / 2}, 14, 0);
    label(a->assets->bold, "GOLDENSQUAD", (Rectangle){b.x + 38, b.y, 150, b.height}, theme.body - 1,
          theme.tracking + 1, theme.ink, ALIGN_LEFT);
    const char *status = "";
    switch (a->update->stage)
    {
    case UPDATE_CHECKING:   status = "  ·  checking for updates"; break;
    case UPDATE_UP_TO_DATE: status = "  ·  up to date"; break;
    case UPDATE_FAILED:     status = a->update->latest[0] ? "  ·  update available" : "  ·  offline"; break;
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
    default:                break;
    }
    eyebrow(a->assets, TextFormat("launcher v%s%s", LAUNCHER_VERSION, status), l->brand_status, theme.muted,
            ALIGN_LEFT);

    fds_unused(now);
    const bool signed_in = app_signed_in(a);
    identicon(l->avatar, strbuf_cstr(&a->nickname), a->anim->hover[NICK]);
    account_badge(a->assets, l->nick, signed_in ? strbuf_cstr(&a->account.name) : "", signed_in,
                  a->anim->hover[NICK]);
    if (signed_in)
        ghost_button(a->assets, l->account, "Sign out", a->anim->hover[ACCOUNT], true);
    else
        action_button(a->assets, l->account, "Sign in", a->anim->hover[ACCOUNT]);
    icon_button(l->settings, a->anim->hover[SETTINGS]);

    const f32 y = l->topbar.height - 1;
    DrawRectangleGradientH((s32)l->topbar.x, (s32)y, (s32)(l->topbar.width / 2), 1, Fade(theme.edge, 0),
                           Fade(theme.edge, 0.9f));
    DrawRectangleGradientH((s32)(l->topbar.x + l->topbar.width / 2), (s32)y, (s32)(l->topbar.width / 2), 1,
                           Fade(theme.edge, 0.9f), Fade(theme.edge, 0));
}

static void draw_hero(const AppState *a, const Layout *l)
{

    pill(l->badge, Fade(theme.bg, 0.6f), Fade(theme.edge, 0.9f));
    Vector2 dot = {l->badge.x + 16, l->badge.y + l->badge.height / 2};
    DrawCircleV(dot, 6, Fade(theme.success, 0.25f));
    DrawCircleV(dot, 3.5f, theme.success);
    eyebrow(a->assets, "Server preview",
            (Rectangle){dot.x + 12, l->badge.y, l->badge.width - 40, l->badge.height}, theme.ink, ALIGN_LEFT);

    // Until the curtain is open, the splash coin is on its way here instead.
    // Until the curtain is open, the splash coin is on its way here instead.
    const Rectangle c = l->coin;
    if (a->anim->open >= 1)
        coin(a->assets->bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, a->anim->coin);
    if (a->anim->open >= 1)
        coin(a->assets->bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, a->anim->coin);

    const char *first = "Golden", *second = "Squad";
    const f32 size = theme.display, spacing = -1;
    f32 width = MeasureTextEx(a->assets->bold, first, size, spacing).x;
    Rectangle title = l->title;
    label(a->assets->bold, first, title, size, spacing, theme.gold, ALIGN_LEFT);
    title.x += width + spacing;
    title.width -= width;
    label(a->assets->bold, second, title, size, spacing, theme.ink, ALIGN_LEFT);

    label(a->assets->regular, "Minecraft server launcher for the squad", l->tagline, theme.body + 1, 0,
          theme.muted, ALIGN_LEFT);

    for (s32 i = 0; i < NEWS_COUNT && i < a->feed->count; i++)
        news_card(a->assets, l->news[i], &a->feed->items[i], a->anim->hover[NEWS_FIRST + i]);
}

static void draw_dock(const AppState *a, const Layout *l, f64 now)
{
    const Rectangle d = l->dock;
    blade(d, theme.cut * 1.5f, Fade(theme.panel, 0.88f), Fade(theme.bg, 0.94f));
    blade_outline(d, theme.cut * 1.5f, theme.line, Fade(theme.edge, 0.85f));

    eyebrow(a->assets, "Select build", l->builds_header, theme.muted, ALIGN_LEFT);
    eyebrow(a->assets, builds[a->selected].id, l->builds_header, theme.gold, ALIGN_RIGHT);
    for (size_t i = 0; i < BUILD_COUNT; i++)
        build_card(a->assets, l->builds[i], &builds[i], a->assets->icons[i], i == a->selected,
                   a->anim->hover[BUILD_FIRST + i]);

    const f32 divider = l->play.x - theme.pad;
    DrawRectangleGradientV((s32)divider, (s32)(d.y + theme.pad), 1, (s32)(d.height - 2 * theme.pad),
                           Fade(theme.edge, 0), Fade(theme.edge, 0.9f));

    const bool busy = a->state == PREPARING;
    const TaskStatus *t = a->task;
    const char *status = "Ready to launch";
    switch (a->state)
    {
    case READY:         break;
    case PREPARING:     status = t->item[0] ? TextFormat("%s: %s", t->stage, t->item) : t->stage; break;
    case PLAYING:       status = "Minecraft is running"; break;
    case NEED_PASSWORD: status = t->error; break;
    case UNAVAILABLE:   status = "This build is not available yet"; break;
    case LAUNCH_FAILED: status = t->error; break;
    }
    const bool problem = a->state == NEED_PASSWORD || a->state == UNAVAILABLE ||
                         a->state == LAUNCH_FAILED;
    label(a->assets->regular, status, l->status, theme.caption + 1, 0, problem ? theme.error : theme.muted,
          ALIGN_LEFT);
    eyebrow(a->assets, TextFormat("%d MB RAM", a->ram), l->status, theme.ink, ALIGN_RIGHT);

    const Build *b = &builds[a->selected];
    const f32 mb = 1024 * 1024;
    const char *title = busy ? "Preparing" : "Play";
    const char *subtitle = TextFormat("%s  ·  %s", b->name, b->version);
    if (busy && t->bytes && t->total > 0)
        subtitle = TextFormat("%s  ·  %.0f / %.0f MB", b->name, (f64)((f32)t->done / mb), (f64)((f32)t->total / mb));
    else if (busy && t->total > 0)
        subtitle = TextFormat("%s  ·  %d%%", b->name, (s32)(100 * a->progress));
    else if (busy)
        subtitle = b->name;
    play_button(a->assets, l->play, title, subtitle, a->progress, a->anim->hover[PLAY], a->anim->press, busy, now);
}

static void draw_settings_modal(const AppState *a, const Layout *l, f64 now)
{

    DrawRectangleRec(l->window, Fade(theme.shadow, 0.62f));
    const Rectangle m = l->modal;
    const f32 p = 2 * theme.pad;
    blade_glow(m, theme.cut * 2, theme.amber, 0.5f);
    blade(m, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(m, theme.cut * 2, theme.line, theme.edge);

    Rectangle row = {m.x + p, m.y + p - 4, m.width - 2 * p, theme.heading + 4};
    label(a->assets->bold, "Launcher settings", row, theme.heading, 0, theme.ink, ALIGN_LEFT);
    row.y += row.height + 2;
    row.height = theme.row;
    label(a->assets->regular, "Memory and where the game is installed", row, theme.caption + 2, 0, theme.muted,
          ALIGN_LEFT);

    Rectangle value = {m.x + p, l->slider.y - theme.heading - 2 * theme.gap, m.width - 2 * p, theme.heading};
    eyebrow(a->assets, "Allocated memory", value, theme.muted, ALIGN_LEFT);
    label(a->assets->bold, TextFormat("%d MB", a->draft_ram), value, theme.heading, 0, theme.gold, ALIGN_RIGHT);

    const s32 steps = (RAM_MAX - RAM_MIN) / RAM_STEP + 1;
    block_slider(l->slider, steps, a->anim->ram, a->anim->hover[SLIDER]);

    Rectangle range = {l->slider.x, l->slider.y + l->slider.height + theme.small, l->slider.width, theme.row};
    eyebrow(a->assets, TextFormat("%d GB", RAM_MIN / 1024), range, theme.muted, ALIGN_LEFT);
    eyebrow(a->assets, TextFormat("%d GB", RAM_MAX / 1024), range, theme.muted, ALIGN_RIGHT);

    Rectangle heading = {l->path.x, l->path.y - theme.row - theme.small, l->path.width, theme.row};
    eyebrow(a->assets, "Install location", heading, theme.muted, ALIGN_LEFT);
    const bool editing = a->editing == EDIT_PATH;
    const char *path = a->draft_path_text.items ? a->draft_path_text.items : "";
    path_field(a->assets, l->path, path, editing, editing && fmod(now - a->caret_epoch, 1.0) < 0.5,
               a->anim->hover[PATH]);
    ghost_button(a->assets, l->browse, a->picking ? "Waiting..." : "Browse", a->anim->hover[BROWSE], !a->picking);
    ghost_button(a->assets, l->path_reset, "Default", a->anim->hover[PATH_RESET], true);

    SV hint = SV("Click the path to type it yourself");
    Color hint_ink = theme.muted;
    if (editing)    hint = SV("Type a full path, Enter to finish");
    if (a->picking) hint = SV("Choose a folder in the dialog");
    if (a->settings_error.count != 0)
    {
        hint = a->settings_error;
        hint_ink = theme.error;
    }
    label(a->assets->regular, hint.data, l->settings_hint, theme.caption, 0, hint_ink, ALIGN_LEFT);

    Rectangle esc = {m.x + p, l->save.y, 200, l->save.height};
    eyebrow(a->assets, "Esc to cancel", esc, theme.muted, ALIGN_LEFT);
    action_button(a->assets, l->save, "Save", a->anim->hover[SAVE]);
}

static void draw_account_window(const AppState *a, const Layout *l, f64 now)
{
    DrawRectangleRec(l->window, Fade(theme.shadow, 0.62f));
    const Rectangle m = l->account_window;
    const f32 p = 2 * theme.pad;
    blade_glow(m, theme.cut * 2, theme.amber, 0.5f);
    blade(m, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(m, theme.cut * 2, theme.line, theme.edge);
    close_button(l->account_close, a->anim->hover[ACCOUNT_CLOSE]);

    Rectangle row = {m.x + p, m.y + p - 4, m.width - 2 * p - theme.icon_button, theme.heading + 4};
    label(a->assets->bold, a->registering ? "Create an account" : "Sign in", row, theme.heading, 0, theme.ink,
          ALIGN_LEFT);
    row.y += row.height + 2;
    row.height = theme.row;
    label(a->assets->regular, "Your nickname on the GoldenSquad server is yours alone", row, theme.caption + 2, 0,
          theme.muted, ALIGN_LEFT);

    tab_button(a->assets, l->account_login_tab, "Sign in", !a->registering, a->anim->hover[ACCOUNT_LOGIN_TAB]);
    tab_button(a->assets, l->account_register_tab, "Create account", a->registering,
               a->anim->hover[ACCOUNT_REGISTER_TAB]);

    const bool caret = fmod(now - a->caret_epoch, 1.0) < 0.5;
    const struct
    {
        Rectangle r;
        const char *title, *placeholder, *text;
        bool secret;
        EditField field;
        Control control;
    } fields[] = {
        {l->account_nick, "Nickname", "3 to 16 letters, digits or _", strbuf_cstr(&a->nickname), false, EDIT_NICK,
         ACCOUNT_NICK},
        {l->account_password, "Password", "Password", a->password.items, true, EDIT_PASSWORD, ACCOUNT_PASSWORD},
        {l->account_repeat, "Repeat the password", "The same password again", a->password_repeat.items, true,
         EDIT_REPEAT, ACCOUNT_REPEAT},
    };
    const s32 shown = a->registering ? 3 : 2;
    for (s32 i = 0; i < shown; i++)
    {
        const Rectangle heading = {fields[i].r.x, fields[i].r.y - theme.row - theme.small, fields[i].r.width,
                                   theme.row};
        eyebrow(a->assets, fields[i].title, heading, theme.muted, ALIGN_LEFT);
        const bool editing = a->editing == fields[i].field;
        text_field(a->assets, fields[i].r, fields[i].placeholder, fields[i].text ? fields[i].text : "",
                   fields[i].secret, editing, editing && caret, a->anim->hover[fields[i].control]);
    }

    Rectangle hint = l->account_hint;
    if (!a->registering)
        hint.y = l->account_repeat.y - theme.row;
    if (a->signing_in)
        label(a->assets->regular, "Asking the server...", hint, theme.caption + 1, 0, theme.gold, ALIGN_LEFT);
    else if (a->account_error.items[0])
        label(a->assets->regular, sb_to_temp_cstr(&a->account_error), hint, theme.caption + 1, 0, theme.error, ALIGN_LEFT);
    else
        label(a->assets->regular,
              a->registering ? "The first account with a nickname keeps it. Use at least 6 characters."
                             : "Tab moves between the fields, Enter signs in",
              hint, theme.caption + 1, 0, theme.muted, ALIGN_LEFT);

    Rectangle esc = {m.x + p, l->account_submit.y, 200, l->account_submit.height};
    eyebrow(a->assets, "Esc to cancel", esc, theme.muted, ALIGN_LEFT);
    if (a->signing_in)
        ghost_button(a->assets, l->account_submit, "Please wait", 0, false);
    else
        action_button(a->assets, l->account_submit, a->registering ? "Create account" : "Sign in",
                      a->anim->hover[ACCOUNT_SUBMIT]);
}

// News article layout
// ================================================================================================================
// One function both measures and draws an article, so scrolling (which needs
// the height) and drawing can never disagree about where lines go.

typedef struct
{
    const Assets *assets;
    Rectangle area;
    f32 y;          // top of the next line, relative to the article start
    f32 scroll;
    f64 elapsed;    // seconds since the article opened, < 0 while waiting
    f32 fade;       // whole reader opacity
    bool draw;
    s32 line;       // visual lines emitted so far, staggers the reveal
} Article;

static void article_emit(Article *ar, Font font, const char *text, f32 x, f32 size, f32 spacing, f32 height,
                         Color ink)
{
    const f32 reveal = ease_out((f32)(ar->elapsed - 0.04 * ar->line) / 0.4f);
    const f32 top = ar->area.y + ar->y - ar->scroll;
    if (ar->draw && reveal > 0 && top + height >= ar->area.y && top <= ar->area.y + ar->area.height)
    {
        Vector2 at = {roundf(ar->area.x + x), roundf(top + (height - size) / 2 + (1 - reveal) * 14)};
        DrawTextEx(font, text, at, size, spacing, Fade(ink, reveal * ar->fade));
    }
    ar->y += height;
    ar->line++;
}

// Word-wraps one line of the source text (no '\n' inside) to the area width.
static void article_wrap(Article *ar, Font font, const char *src, usize len, f32 indent, f32 size, f32 spacing,
                         f32 height, Color ink)
{
    const f32 width = ar->area.width - indent;
    char line[1024];
    usize used = 0, i = 0;
    while (i < len)
    {
        while (i < len && src[i] == ' ')
            i++;
        usize start = i;
        while (i < len && src[i] != ' ')
            i++;
        usize word = i - start;
        if (word == 0)
            break;
        if (word >= sizeof(line) - 2)
            word = sizeof(line) - 2;

        char candidate[1024];
        s32 n = snprintf(candidate, sizeof(candidate), "%.*s%s%.*s", (s32)used, line, used ? " " : "", (s32)word,
                         src + start);
        bool fits = n > 0 && (usize)n < sizeof(candidate) &&
                    MeasureTextEx(font, candidate, size, spacing).x <= width;
        if (fits || used == 0)
        {
            memcpy(line, candidate, (usize)n + 1);
            used = (usize)n;
            continue;
        }
        article_emit(ar, font, line, indent, size, spacing, height, ink);
        memcpy(line, src + start, word);
        line[word] = '\0';
        used = word;
    }
    if (used)
        article_emit(ar, font, line, indent, size, spacing, height, ink);
}

// Each source line is wrapped on its own and an empty line separates
// paragraphs. "# " (any number of '#') starts a subheading and "- " or "* " a
// bullet, which also covers the markdown GitHub uses for release notes.
static void article_body(Article *ar, const char *body)
{
    const Assets *as = ar->assets;
    const f32 line_h = theme.reader_line;
    const Color text = ColorLerp(theme.ink, theme.muted, 0.25f);
    while (*body)
    {
        const char *end = strchr(body, '\n');
        usize len = end ? (usize)(end - body) : strlen(body);
        usize hashes = 0;
        while (hashes < len && body[hashes] == '#')
            hashes++;
        if (len == 0)
            ar->y += theme.gap;
        else if (hashes > 0 && hashes < len && body[hashes] == ' ')
        {
            ar->y += theme.small;
            article_wrap(ar, as->bold, body + hashes + 1, len - hashes - 1, 0, theme.heading - 2, 0, line_h + 4,
                         theme.ink);
        }
        else if (len > 2 && (body[0] == '-' || body[0] == '*') && body[1] == ' ')
        {
            const f32 top = ar->area.y + ar->y - ar->scroll;
            const f32 reveal = ease_out((f32)(ar->elapsed - 0.04 * ar->line) / 0.4f);
            if (ar->draw && reveal > 0)
                DrawPoly((Vector2){ar->area.x + 6, top + line_h / 2 + (1 - reveal) * 14}, 4, 4, 0,
                         Fade(theme.gold, reveal * ar->fade));
            article_wrap(ar, as->regular, body + 2, len - 2, 22, theme.body, 0, line_h, text);
        }
        else
            article_wrap(ar, as->regular, body, len, 0, theme.body, 0, line_h, text);
        body += len;
        if (*body == '\n')
            body++;
    }
}

static f32 article_layout(Article *ar, const NewsItem *item)
{
    const Assets *as = ar->assets;
    char meta[160];
    snprintf(meta, sizeof(meta), "%s%s%s", item->category, item->category[0] && item->date[0] ? "  ·  " : "",
             item->date);
    article_emit(ar, as->bold, meta, 0, theme.caption, theme.tracking, theme.row, theme.gold);
    ar->y += theme.small;
    article_wrap(ar, as->bold, item->title, strlen(item->title), 0, 32, -0.5f, 40, theme.ink);
    ar->y += theme.gap;

    const f32 divider_y = ar->area.y + ar->y - ar->scroll;
    if (ar->draw)
        DrawRectangleGradientH((s32)ar->area.x, (s32)divider_y, 96, 2, Fade(theme.gold, ar->fade),
                               Fade(theme.gold, 0));
    ar->y += 2 + theme.pad;
    article_body(ar, item->body);
    return ar->y;
}

f32 news_article_height(const Assets *assets, const NewsItem *item, f32 width)
{
    Article ar = {.assets = assets, .area = {0, 0, width, 0}, .elapsed = 1e9, .fade = 1};
    return article_layout(&ar, item);
}

static void draw_news_reader(const AppState *a, const Layout *l, f64 now)
{
    const f32 k = a->anim->reader;
    if (k <= 0 || a->feed->count == 0)
        return;

    DrawRectangleRec(l->window, Fade(theme.shadow, 0.72f * ease_out(k * 1.5f)));

    // Unfold from the center: a golden seam widens first, then opens vertically.
    const Rectangle full = l->reader;
    const f32 open_x = ease_out(k / 0.45f), open_y = ease_out((k - 0.3f) / 0.7f);
    const f32 w = fmaxf(2, full.width * open_x), h = 3 + (full.height - 3) * open_y;
    const Rectangle r = {full.x + (full.width - w) / 2, full.y + (full.height - h) / 2, w, h};
    const f32 cut = fminf(theme.cut * 2, h / 2);
    blade_glow(r, cut, theme.amber, 0.6f);
    blade(r, cut, theme.panel, theme.bg);
    blade_outline(r, cut, theme.line, theme.edge);
    if (open_y < 1)
        DrawRectangleRec((Rectangle){r.x, r.y + r.height / 2 - 1, r.width, 2}, Fade(theme.gold, 1 - open_y));

    const f32 fade = ease_out((k - 0.8f) / 0.2f);
    if (fade <= 0)
        return;

    BeginScissorMode((s32)r.x, (s32)r.y, (s32)r.width, (s32)r.height);
    Rectangle header = {l->reader_list.x, l->reader.y + 24, l->reader_list.width, theme.icon_button};
    eyebrow(a->assets, "All news", header, Fade(theme.ink, fade), ALIGN_LEFT);
    eyebrow(a->assets, TextFormat("%d", a->feed->count), header, Fade(theme.muted, fade), ALIGN_RIGHT);
    EndScissorMode();

    const Rectangle list = l->reader_list;
    BeginScissorMode((s32)list.x - 8, (s32)list.y, (s32)list.width + 16, (s32)list.height);
    for (s32 i = 0; i < a->feed->count; i++)
    {
        Rectangle item = reader_item_rect(l, i, a->reader_items.offset);
        if (item.y + item.height < list.y || item.y > list.y + list.height)
            continue;
        const f32 stagger = ease_out((k - 0.8f - 0.02f * (f32)i) / 0.2f);
        item.x -= (1 - stagger) * 18;
        reader_item(a->assets, item, &a->feed->items[i], i == a->reader_item,
                    a->anim->hover[READER_ITEM_FIRST + i], fade * stagger);
    }
    EndScissorMode();

    const f32 divider = list.x + list.width + 20;
    DrawRectangleGradientV((s32)divider, (s32)list.y, 1, (s32)list.height, Fade(theme.edge, 0.9f * fade),
                           Fade(theme.edge, 0));

    const Rectangle body = l->reader_body;
    const NewsItem *item = &a->feed->items[a->reader_item];
    Article ar = {
        .assets = a->assets,
        .area = body,
        .scroll = a->reader_text.offset,
        .elapsed = now - a->reader_epoch,
        .fade = fade,
        .draw = true,
    };
    BeginScissorMode((s32)body.x - 4, (s32)body.y, (s32)body.width + 8, (s32)body.height);
    const f32 content = article_layout(&ar, item);
    EndScissorMode();

    if (content > body.height)
    {
        const f32 track_x = body.x + body.width + 12;
        const f32 thumb_h = fmaxf(32, body.height * body.height / content);
        const f32 thumb_y = body.y + (body.height - thumb_h) * (a->reader_text.offset / (content - body.height));
        DrawRectangleRec((Rectangle){track_x, body.y, 2, body.height}, Fade(theme.edge, 0.5f * fade));
        DrawRectangleRec((Rectangle){track_x - 1, thumb_y, 4, thumb_h}, Fade(theme.gold, 0.8f * fade));
    }

    close_button(l->reader_close, a->anim->hover[READER_CLOSE]);
}

// Update window
// ================================================================================================================

static const char *megabytes(s64 bytes)
{
    return TextFormat("%.1f MB", (f64)bytes / (1024.0 * 1024.0));
}

static void draw_update_steps(const AppState *a, Rectangle row, f64 now)
{
    static const char *names[] = {"Download", "Unpack", "Install", "Restart"};
    const UpdateStatus *u = a->update;
    const s32 current = (s32)u->step - (s32)UPDATE_DOWNLOADING;
    const bool failed = u->stage == UPDATE_FAILED;
    const f32 slot = row.width / (f32)array_len(names);
    for (s32 i = 0; i < (s32)array_len(names); i++)
    {
        const f32 x = row.x + (f32)i * slot;
        const Vector2 at = {x + 9, row.y + row.height / 2};
        const bool done = i < current, active = i == current;
        // The connector runs from the end of this label to the next marker.
        const f32 text = MeasureTextEx(a->assets->bold, TextToUpper(names[i]), theme.caption, theme.tracking).x;
        const f32 from = at.x + 16 + text + 10, to = at.x + slot - 14;
        if (i + 1 < (s32)array_len(names) && to > from)
            DrawRectangleRec((Rectangle){from, at.y - 1, to - from, 2},
                             done ? Fade(theme.gold, 0.8f) : Fade(theme.edge, 0.7f));
        Color mark = done ? theme.gold : active ? (failed ? theme.error : theme.gold) : theme.edge;
        if (done)
            DrawPoly(at, 4, 8, 0, mark);
        else
        {
            DrawPoly(at, 4, 8, 0, mark);
            DrawPoly(at, 4, 6, 0, theme.panel);
            if (active && !failed)
                DrawPoly(at, 4, 3.5f + 1.5f * (f32)sin(now * 5), 0, theme.gold);
        }
        Color ink = done ? theme.ink : active ? (failed ? theme.error : theme.gold) : theme.muted;
        eyebrow(a->assets, names[i], (Rectangle){at.x + 16, row.y, slot - 32, row.height}, ink, ALIGN_LEFT);
    }
}

static void draw_update_window(const AppState *a, const Layout *l, f64 now)
{
    if (!update_window_visible(a))
        return;
    const UpdateStatus *u = a->update;
    const bool failed = u->stage == UPDATE_FAILED;

    DrawRectangleRec(l->window, Fade(theme.shadow, 0.78f));
    const Rectangle r = l->update;
    blade_glow(r, theme.cut * 2, failed ? theme.error : theme.amber, 0.6f);
    blade(r, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(r, theme.cut * 2, theme.line, theme.edge);

    const Rectangle c = l->update_coin;
    if (a->anim->open >= 1)
        coin(a->assets->bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, a->anim->coin);
    if (a->anim->open >= 1)
        coin(a->assets->bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, a->anim->coin);
    const f32 tx = c.x + c.width + 18, tw = r.x + r.width - 2 * theme.pad - tx;
    label(a->assets->bold, failed ? "Update failed" : "Updating GoldenSquad", (Rectangle){tx, c.y, tw, 30},
          theme.heading + 2, 0, theme.ink, ALIGN_LEFT);
    label(a->assets->bold, TextFormat("v%s  →  v%s", LAUNCHER_VERSION, u->latest), (Rectangle){tx, c.y + 30, tw, 22},
          theme.body - 1, 0, theme.gold, ALIGN_LEFT);

    draw_update_steps(a, (Rectangle){l->update_item.x, r.y + 110, l->update_item.width, 24}, now);

    // What is happening right now.
    const Rectangle item = l->update_item;
    const char *stage = "Restarting";
    const char *detail = TextFormat("Starting v%s", u->latest);
    const char *name = u->item;
    f32 value = 1;
    switch (u->step)
    {
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_CHECKING:
    case UPDATE_UP_TO_DATE:
    case UPDATE_RESTART:
    case UPDATE_FAILED:
        break;
    case UPDATE_DOWNLOADING:
        stage = "Downloading";
        value = u->total > 0 ? (f32)u->done / (f32)u->total : 0;
        detail = u->speed > 0 ? TextFormat("%s / %s  ·  %s/s", megabytes(u->done), megabytes(u->total),
                                           megabytes((s64)u->speed))
                              : TextFormat("%s / %s", megabytes(u->done), megabytes(u->total));
        break;
    case UPDATE_UNPACKING:
        stage = "Unpacking";
        detail = "";
        break;
    case UPDATE_INSTALLING:
        stage = "Installing";
        value = u->total > 0 ? (f32)u->done / (f32)u->total : 0;
        detail = TextFormat("%lld / %lld files", (long long)u->done, (long long)u->total);
        break;
    default:
        name = "Everything is in place";
        break;
    }
    eyebrow(a->assets, failed ? "Stopped" : stage, (Rectangle){item.x, item.y, item.width / 2, 16},
            failed ? theme.error : theme.gold, ALIGN_LEFT);
    eyebrow(a->assets, detail, (Rectangle){item.x + item.width / 2, item.y, item.width / 2, 16}, theme.muted,
            ALIGN_RIGHT);
    label(a->assets->regular, name, (Rectangle){item.x, item.y + 20, item.width, 24}, theme.body, 0, theme.ink,
          ALIGN_LEFT);
    block_progress(l->update_progress, value, now, u->stage == UPDATE_UNPACKING);

    const Rectangle notes = l->update_notes;
    if (failed)
    {
        Article ar = {.assets = a->assets, .area = notes, .elapsed = 1e9, .fade = 1, .draw = true};
        article_wrap(&ar, a->assets->bold, u->error, strlen(u->error), 0, theme.body, 0, theme.reader_line,
                     theme.error);
        ar.y += theme.small;
        const char *hint = TextFormat("Retry, or skip to keep playing on v%s for now.", LAUNCHER_VERSION);
        article_wrap(&ar, a->assets->regular, hint, strlen(hint), 0, theme.body - 1, 0, theme.reader_line,
                     theme.muted);
        action_button(a->assets, l->update_retry, "Retry", a->anim->hover[UPDATE_RETRY]);
        ghost_button(a->assets, l->update_skip, "Skip", a->anim->hover[UPDATE_SKIP], true);
        return;
    }

    DrawRectangleRec((Rectangle){notes.x, notes.y - theme.pad, notes.width, 1}, Fade(theme.edge, 0.7f));
    eyebrow(a->assets, TextFormat("What's new in v%s", u->latest), (Rectangle){notes.x, notes.y, notes.width, 16},
            theme.muted, ALIGN_LEFT);
    const Rectangle text = {notes.x, notes.y + 26, notes.width, notes.height - 26};
    Article ar = {.assets = a->assets, .area = text, .elapsed = 1e9, .fade = 1, .draw = true};
    BeginScissorMode((s32)text.x - 8, (s32)text.y, (s32)text.width + 16, (s32)text.height);
    if (u->notes[0])
        article_body(&ar, u->notes);
    else
        article_wrap(&ar, a->assets->regular, "No release notes.", 17, 0, theme.body, 0, theme.reader_line,
                     theme.muted);
    EndScissorMode();
    label(a->assets->regular, "The launcher restarts by itself once the update is installed.",
          (Rectangle){notes.x, l->update_skip.y, notes.width, l->update_skip.height}, theme.caption + 1, 0,
          theme.muted, ALIGN_LEFT);
}

// Splash
// ================================================================================================================

static const char *splash_status(const AppState *a, f32 t, f64 now)
{
    if (t < 0.45f)
        return "Loading assets";
    if (t < 0.9f)
        return TextFormat("Loading news  ·  %d %s", a->feed->count, a->feed->count == 1 ? "article" : "articles");
    switch (a->update->stage)
    {
    case UPDATE_IDLE:
    case UPDATE_CHECKING:
        return TextFormat("Checking for updates%.*s", (s32)fmod(now * 3, 4), "...");
    case UPDATE_DISABLED:
        return "Development build  ·  updates are off";
    case UPDATE_UP_TO_DATE:
        return TextFormat("Up to date  ·  v%s", LAUNCHER_VERSION);
    case UPDATE_FAILED:
        if (!a->update->latest[0])
            return "Offline  ·  update check skipped";
        return TextFormat("Update found  ·  v%s", a->update->latest);
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
    default:
        return TextFormat("Update found  ·  v%s", a->update->latest);
    }
}

// "GOLDENSQUAD" letter by letter, each one rising into place.
static void draw_splash_title(const AppState *a, Rectangle r, f32 t)
{
    const char *text = "GOLDENSQUAD";
    const usize golden = 6, count = strlen(text);
    const f32 size = 46, spacing = 9;
    const Font font = a->assets->bold;
    f32 width = 0;
    for (usize i = 0; i < count; i++)
        width += MeasureTextEx(font, TextFormat("%c", text[i]), size, 0).x + (i + 1 < count ? spacing : 0);
    f32 x = r.x + (r.width - width) / 2;
    for (usize i = 0; i < count; i++)
    {
        const char *letter = TextFormat("%c", text[i]);
        const f32 k = ease_out((t - 0.35f - 0.05f * (f32)i) / 0.35f);
        const Color ink = i < golden ? theme.gold : theme.ink;
        DrawTextEx(font, letter, (Vector2){x, r.y + (r.height - size) / 2 + (1 - k) * 16}, size, 0, Fade(ink, k));
        x += MeasureTextEx(font, letter, size, 0).x + spacing;
    }
}

// Covers the launcher while it starts: the window fades in from black, the
// coin pops up, the title spells itself out and the bar follows the loading
// and the update check. Then the curtain parts along a golden seam, the coin
// flies to its place and the launcher slides in behind it.
static void draw_splash(const AppState *a, const Layout *l, f64 now)
{
    const f32 open = a->anim->open;
    if (!a->splash && open >= 1)
        return;
    const f32 t = (f32)(now - a->splash_epoch);
    const Rectangle w = l->window;
    const f32 half = w.height / 2;
    const f32 part = ease_in_out(open / 0.75f) * (half + 4);
    const f32 seam = clamp01(open / 0.12f) * (1 - clamp01((open - 0.3f) / 0.5f));
    const Rectangle sc = l->splash_coin;
    const Vector2 home = {sc.x + sc.width / 2, sc.y + sc.height / 2};

    // Upper half: glow, title and a golden lower edge that flares as it opens.
    rlPushMatrix();
    rlTranslatef(0, -part, 0);
    DrawRectangleRec((Rectangle){w.x, w.y, w.width, half}, theme.bg);
    DrawCircleGradient(home, 150, Fade(theme.amber, 0.16f * ease_out(t / 0.8f)),
                       Fade(theme.amber, 0));
    draw_splash_title(a, l->splash_title, t);
    DrawRectangleGradientV(0, (s32)(half - 40), (s32)w.width, 40, Fade(theme.amber, 0), Fade(theme.amber, 0.3f * seam));
    DrawRectangleRec((Rectangle){0, half - 2, w.width, 2}, Fade(theme.gold, seam));
    rlPopMatrix();

    // Lower half: tagline, loading bar and what is happening right now.
    rlPushMatrix();
    rlTranslatef(0, part, 0);
    DrawRectangleRec((Rectangle){w.x, half, w.width, w.height - half}, theme.bg);
    eyebrow(a->assets, "Minecraft server launcher", l->splash_tagline, Fade(theme.muted, ease_out((t - 0.8f) / 0.4f)),
            ALIGN_CENTER);
    const bool checked = update_checked(a);
    const f32 progress = fminf(clamp01(t / theme.splash_min), checked ? 1 : 0.85f);
    block_progress(l->splash_progress, a->splash ? progress : 1, now, false);
    const Color status = Fade(theme.muted, ease_out((t - 0.2f) / 0.3f));
    eyebrow(a->assets, splash_status(a, t, now), l->splash_status, status, ALIGN_LEFT);
    eyebrow(a->assets, TextFormat("%d%%", (s32)roundf((a->splash ? progress : 1) * 100)), l->splash_status, status,
            ALIGN_RIGHT);
    DrawRectangleGradientV(0, (s32)half, (s32)w.width, 40, Fade(theme.amber, 0.3f * seam), Fade(theme.amber, 0));
    DrawRectangleRec((Rectangle){0, half, w.width, 2}, Fade(theme.gold, seam));
    rlPopMatrix();

    // The coin flies to where it lives: the update window if one is opening,
    // otherwise the hero, which is still sliding in.
    Rectangle dest = l->coin;
    dest.x += hero_shift(a);
    if (update_window_visible(a))
        dest = l->update_coin;
    const f32 fly = ease_in_out(open / 0.85f);
    const Vector2 to = {dest.x + dest.width / 2, dest.y + dest.height / 2};
    const Vector2 at = {home.x + (to.x - home.x) * fly, home.y + (to.y - home.y) * fly};
    const f32 radius = (sc.width / 2 * ease_out_back(t / 0.7f)) * (1 - fly) + dest.width / 2 * fly;
    if (radius > 1)
        coin(a->assets->bold, at, radius, a->anim->coin);

    // The window itself fades in from black.
    const f32 dark = 1 - ease_out(t / 0.5f);
    if (dark > 0)
        DrawRectangleRec(w, Fade(BLACK, dark));
}

void ui_render_frame(const AppState *a, const Layout *l, f64 now)
{
    BeginDrawing();
    draw_background(a, l);

    // While the curtain opens, each part slides in from its own edge.
    rlPushMatrix();
    rlTranslatef(hero_shift(a), 0, 0);

    // While the curtain opens, each part slides in from its own edge.
    rlPushMatrix();
    rlTranslatef(hero_shift(a), 0, 0);
    draw_hero(a, l);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, 90 * (1 - entrance(a, 0.35f)), 0);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, 90 * (1 - entrance(a, 0.35f)), 0);
    draw_dock(a, l, now);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, -theme.topbar * (1 - entrance(a, 0.3f)), 0);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, -theme.topbar * (1 - entrance(a, 0.3f)), 0);
    draw_topbar(a, l, now);
    rlPopMatrix();

    rlPopMatrix();

    if (a->modal)
        draw_settings_modal(a, l, now);
    if (a->account_window)
        draw_account_window(a, l, now);
    draw_news_reader(a, l, now);
    draw_update_window(a, l, now);
    draw_splash(a, l, now);
    DrawFPS(0, 0);
    EndDrawing();
}
