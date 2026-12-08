#include "views.h"
#include "widgets.h"
#include "theme.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#ifdef __linux__
#include "platforms/linux/linux.h"
#endif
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

static void draw_background(const App *a, const Layout *l)
{
    FDS_PROFILE_SCOPE("Draw background");
    const Rectangle r = l->window;
    const Texture2D t = a->assets.canyon;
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

static void draw_topbar(const App *a, const Layout *l, f64 now)
{
    FDS_PROFILE_SCOPE("Draw topbar");
    const Rectangle b = l->brand;
    coin(a->assets.bold, (Vector2){b.x + 14, b.y + b.height / 2}, 14, 0);
    label(a->assets.bold, "GOLDENSQUAD", (Rectangle){b.x + 38, b.y, 150, b.height}, theme.body - 1,
          theme.tracking + 1, theme.ink, ALIGN_LEFT);
    eyebrow(&a->assets, "launcher", (Rectangle){b.x + 192, b.y, 88, b.height}, theme.muted, ALIGN_LEFT);

    identicon(l->avatar, a->nickname, a->anim.hover[NICK]);
    text_input(a, l->nick, a->editing == EDIT_NICK && fmod(now - a->caret_epoch, 1.0) < 0.5);
    icon_button(l->settings, a->anim.hover[SETTINGS]);

    const f32 y = l->topbar.height - 1;
    DrawRectangleGradientH((s32)l->topbar.x, (s32)y, (s32)(l->topbar.width / 2), 1, Fade(theme.edge, 0),
                           Fade(theme.edge, 0.9f));
    DrawRectangleGradientH((s32)(l->topbar.x + l->topbar.width / 2), (s32)y, (s32)(l->topbar.width / 2), 1,
                           Fade(theme.edge, 0.9f), Fade(theme.edge, 0));
}

static void draw_hero(const App *a, const Layout *l)
{
    FDS_PROFILE_SCOPE("Draw hero");
    pill(l->badge, Fade(theme.bg, 0.6f), Fade(theme.edge, 0.9f));
    Vector2 dot = {l->badge.x + 16, l->badge.y + l->badge.height / 2};
    DrawCircleV(dot, 6, Fade(theme.success, 0.25f));
    DrawCircleV(dot, 3.5f, theme.success);
    eyebrow(&a->assets, "Server preview",
            (Rectangle){dot.x + 12, l->badge.y, l->badge.width - 40, l->badge.height}, theme.ink, ALIGN_LEFT);

    const Rectangle c = l->coin;
    coin(a->assets.bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, a->anim.coin);

    const char *first = "Golden", *second = "Squad";
    const f32 size = theme.display, spacing = -1;
    f32 width = MeasureTextEx(a->assets.bold, first, size, spacing).x;
    Rectangle title = l->title;
    label(a->assets.bold, first, title, size, spacing, theme.gold, ALIGN_LEFT);
    title.x += width + spacing;
    title.width -= width;
    label(a->assets.bold, second, title, size, spacing, theme.ink, ALIGN_LEFT);

    label(a->assets.regular, "Minecraft server launcher for the squad", l->tagline, theme.body + 1, 0,
          theme.muted, ALIGN_LEFT);

    for (s32 i = 0; i < NEWS_COUNT && i < a->feed.count; i++)
        news_card(&a->assets, l->news[i], &a->feed.items[i], a->anim.hover[NEWS_FIRST + i]);
}

static void draw_dock(const App *a, const Layout *l, f64 now)
{
    FDS_PROFILE_SCOPE("Draw dock");
    const Rectangle d = l->dock;
    blade(d, theme.cut * 1.5f, Fade(theme.panel, 0.88f), Fade(theme.bg, 0.94f));
    blade_outline(d, theme.cut * 1.5f, theme.line, Fade(theme.edge, 0.85f));

    eyebrow(&a->assets, "Select build", l->builds_header, theme.muted, ALIGN_LEFT);
    eyebrow(&a->assets, builds[a->selected].id, l->builds_header, theme.gold, ALIGN_RIGHT);
    for (size_t i = 0; i < BUILD_COUNT; i++)
        build_card(&a->assets, l->builds[i], &builds[i], a->assets.icons[i], i == a->selected,
                   a->anim.hover[BUILD_FIRST + i]);

    const f32 divider = l->play.x - theme.pad;
    DrawRectangleGradientV((s32)divider, (s32)(d.y + theme.pad), 1, (s32)(d.height - 2 * theme.pad),
                           Fade(theme.edge, 0), Fade(theme.edge, 0.9f));

    const char *status = "Ready to launch";
    if (a->state == PREPARING) status = "Preparing preview";
    if (a->state == PREPARED)  status = "Preview ready";
    if (a->state == NEED_NICK) status = "Enter a nickname first";
    label(a->assets.regular, status, l->status, theme.caption + 1, 0,
          a->state == NEED_NICK ? theme.error : theme.muted, ALIGN_LEFT);
    eyebrow(&a->assets, TextFormat("%d MB RAM", a->ram), l->status, theme.ink, ALIGN_RIGHT);

    const Build *b = &builds[a->selected];
    const bool busy = a->state == PREPARING;
    const char *title = busy ? "Preparing" : "Play";
    const char *subtitle = busy ? TextFormat("%s  ·  %d%%", b->name, (s32)(100 * a->progress))
                                : TextFormat("%s  ·  %s", b->name, b->version);
    play_button(&a->assets, l->play, title, subtitle, a->progress, a->anim.hover[PLAY], a->anim.press, busy, now);
}

static void draw_settings_modal(const App *a, const Layout *l, f64 now)
{
    FDS_PROFILE_SCOPE("Draw settings modal");
    DrawRectangleRec(l->window, Fade(theme.shadow, 0.62f));
    const Rectangle m = l->modal;
    const f32 p = 2 * theme.pad;
    blade_glow(m, theme.cut * 2, theme.amber, 0.5f);
    blade(m, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(m, theme.cut * 2, theme.line, theme.edge);

    Rectangle row = {m.x + p, m.y + p - 4, m.width - 2 * p, theme.heading + 4};
    label(a->assets.bold, "Launcher settings", row, theme.heading, 0, theme.ink, ALIGN_LEFT);
    row.y += row.height + 2;
    row.height = theme.row;
    label(a->assets.regular, "Memory and where the game is installed", row, theme.caption + 2, 0, theme.muted,
          ALIGN_LEFT);

    Rectangle value = {m.x + p, l->slider.y - theme.heading - 2 * theme.gap, m.width - 2 * p, theme.heading};
    eyebrow(&a->assets, "Allocated memory", value, theme.muted, ALIGN_LEFT);
    label(a->assets.bold, TextFormat("%d MB", a->draft_ram), value, theme.heading, 0, theme.gold, ALIGN_RIGHT);

    const s32 steps = (RAM_MAX - RAM_MIN) / RAM_STEP + 1;
    block_slider(l->slider, steps, a->anim.ram, a->anim.hover[SLIDER]);

    Rectangle range = {l->slider.x, l->slider.y + l->slider.height + theme.small, l->slider.width, theme.row};
    eyebrow(&a->assets, TextFormat("%d GB", RAM_MIN / 1024), range, theme.muted, ALIGN_LEFT);
    eyebrow(&a->assets, TextFormat("%d GB", RAM_MAX / 1024), range, theme.muted, ALIGN_RIGHT);

    Rectangle heading = {l->path.x, l->path.y - theme.row - theme.small, l->path.width, theme.row};
    eyebrow(&a->assets, "Install location", heading, theme.muted, ALIGN_LEFT);
    const bool editing = a->editing == EDIT_PATH;
    path_field(&a->assets, l->path, a->draft_dir, editing, editing && fmod(now - a->caret_epoch, 1.0) < 0.5,
               a->anim.hover[PATH]);
    ghost_button(&a->assets, l->browse, a->picking ? "Waiting..." : "Browse", a->anim.hover[BROWSE], !a->picking);
    ghost_button(&a->assets, l->path_reset, "Default", a->anim.hover[PATH_RESET], true);

    const char *hint = "Click the path to type it yourself";
    Color hint_ink = theme.muted;
    if (editing)    hint = "Type a full path, Enter to finish";
    if (a->picking) hint = "Choose a folder in the dialog";
    if (a->settings_error)
    {
        hint = a->settings_error;
        hint_ink = theme.error;
    }
    label(a->assets.regular, hint, l->settings_hint, theme.caption, 0, hint_ink, ALIGN_LEFT);

    Rectangle esc = {m.x + p, l->save.y, 200, l->save.height};
    eyebrow(&a->assets, "Esc to cancel", esc, theme.muted, ALIGN_LEFT);
    action_button(&a->assets, l->save, "Save", a->anim.hover[SAVE]);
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

static f32 ease_out(f32 t)
{
    t = fminf(1, fmaxf(0, t));
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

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

static f32 article_layout(Article *ar, const NewsItem *item)
{
    const Assets *as = ar->assets;
    const f32 line_h = theme.reader_line;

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

    // Each source line is wrapped on its own; an empty line separates
    // paragraphs; "- " starts a bullet and "# " a subheading.
    const char *body = item->body;
    while (*body)
    {
        const char *end = strchr(body, '\n');
        usize len = end ? (usize)(end - body) : strlen(body);
        if (len == 0)
            ar->y += theme.gap;
        else if (len > 2 && body[0] == '#' && body[1] == ' ')
        {
            ar->y += theme.small;
            article_wrap(ar, as->bold, body + 2, len - 2, 0, theme.heading - 2, 0, line_h + 4, theme.ink);
        }
        else if (len > 2 && body[0] == '-' && body[1] == ' ')
        {
            const f32 top = ar->area.y + ar->y - ar->scroll;
            const f32 reveal = ease_out((f32)(ar->elapsed - 0.04 * ar->line) / 0.4f);
            if (ar->draw && reveal > 0)
                DrawPoly((Vector2){ar->area.x + 6, top + line_h / 2 + (1 - reveal) * 14}, 4, 4, 0,
                         Fade(theme.gold, reveal * ar->fade));
            article_wrap(ar, as->regular, body + 2, len - 2, 22, theme.body, 0, line_h,
                         ColorLerp(theme.ink, theme.muted, 0.25f));
        }
        else
            article_wrap(ar, as->regular, body, len, 0, theme.body, 0, line_h, ColorLerp(theme.ink, theme.muted, 0.25f));
        body += len;
        if (*body == '\n')
            body++;
    }
    return ar->y;
}

f32 news_article_height(const Assets *assets, const NewsItem *item, f32 width)
{
    Article ar = {.assets = assets, .area = {0, 0, width, 0}, .elapsed = 1e9, .fade = 1};
    return article_layout(&ar, item);
}

static void draw_news_reader(const App *a, const Layout *l, f64 now)
{
    FDS_PROFILE_SCOPE("Draw news reader");
    const f32 k = a->anim.reader;
    if (k <= 0 || a->feed.count == 0)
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
    eyebrow(&a->assets, "All news", header, Fade(theme.ink, fade), ALIGN_LEFT);
    eyebrow(&a->assets, TextFormat("%d", a->feed.count), header, Fade(theme.muted, fade), ALIGN_RIGHT);
    EndScissorMode();

    const Rectangle list = l->reader_list;
    BeginScissorMode((s32)list.x - 8, (s32)list.y, (s32)list.width + 16, (s32)list.height);
    for (s32 i = 0; i < a->feed.count; i++)
    {
        Rectangle item = reader_item_rect(l, i, a->reader_items.offset);
        if (item.y + item.height < list.y || item.y > list.y + list.height)
            continue;
        const f32 stagger = ease_out((k - 0.8f - 0.02f * (f32)i) / 0.2f);
        item.x -= (1 - stagger) * 18;
        reader_item(&a->assets, item, &a->feed.items[i], i == a->reader_item,
                    a->anim.hover[READER_ITEM_FIRST + i], fade * stagger);
    }
    EndScissorMode();

    const f32 divider = list.x + list.width + 20;
    DrawRectangleGradientV((s32)divider, (s32)list.y, 1, (s32)list.height, Fade(theme.edge, 0.9f * fade),
                           Fade(theme.edge, 0));

    const Rectangle body = l->reader_body;
    const NewsItem *item = &a->feed.items[a->reader_item];
    Article ar = {
        .assets = &a->assets,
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

    close_button(l->reader_close, a->anim.hover[READER_CLOSE]);
}

void render(const App *a, const Layout *l, f64 now)
{
    FDS_PROFILE_BEGIN("Render");
    draw_background(a, l);
    draw_hero(a, l);
    draw_dock(a, l, now);
    draw_topbar(a, l, now);
    if (a->modal)
        draw_settings_modal(a, l, now);
    draw_news_reader(a, l, now);
    FDS_PROFILE_END();
}
