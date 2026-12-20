#include "views.h"
#include "widgets.h"
#include "status.h"
#include "theme.h"
#include "version.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <rlgl.h>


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

static Color tone_ink(StatusTone tone)
{
    switch (tone)
    {
    case TONE_BUSY:
        return theme.gold;
    case TONE_PROBLEM:
        return theme.error;
    case TONE_HINT:
        break;
    }
    return theme.muted;
}

// How far a part of the launcher has slid into place as the splash curtain
// opens: 0 still hidden .. 1 in place. Later `delay`s arrive later.
static f32 entrance(const Ui *ui, f32 delay)
{
    return ease_out((ui->anim.open - delay) / (1 - delay));
}

static f32 hero_shift(const Ui *ui)
{
    return -60 * (1 - entrance(ui, 0.2f));
}

static void draw_background(const Ui *ui, const Layout *l)
{

    const Rectangle r = l->window;
    const Texture2D t = ui->assets.canyon;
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

static void draw_topbar(const Ui *ui, const App *a, const Layout *l)
{
    const Rectangle b = l->brand;
    coin(ui->assets.bold, (Vector2){b.x + 14, b.y + b.height / 2}, 14, 0);
    label(ui->assets.bold, "GOLDENSQUAD", (Rectangle){b.x + 38, b.y, 150, b.height}, theme.body - 1,
          theme.tracking + 1, theme.ink, ALIGN_LEFT);
    const char *check = status_update_check(a);
    eyebrow(&ui->assets, TextFormat("launcher v%s%s%s", LAUNCHER_VERSION, check[0] ? "  ·  " : "", check),
            l->brand_status, theme.muted, ALIGN_LEFT);

    const bool signed_in = app_signed_in(a);
    const char *player = status_player(a);
    identicon(l->avatar, player, ui->anim.hover[NICK]);
    account_badge(&ui->assets, l->nick, player, signed_in, ui->anim.hover[NICK]);
    if (signed_in)
        ghost_button(&ui->assets, l->account, "Sign out", ui->anim.hover[ACCOUNT], true);
    else
        action_button(&ui->assets, l->account, "Sign in", ui->anim.hover[ACCOUNT]);
    icon_button(l->settings, ui->anim.hover[SETTINGS]);

    const f32 y = l->topbar.height - 1;
    DrawRectangleGradientH((s32)l->topbar.x, (s32)y, (s32)(l->topbar.width / 2), 1, Fade(theme.edge, 0),
                           Fade(theme.edge, 0.9f));
    DrawRectangleGradientH((s32)(l->topbar.x + l->topbar.width / 2), (s32)y, (s32)(l->topbar.width / 2), 1,
                           Fade(theme.edge, 0.9f), Fade(theme.edge, 0));
}

static void draw_hero(const Ui *ui, const App *a, const Layout *l)
{

    pill(l->badge, Fade(theme.bg, 0.6f), Fade(theme.edge, 0.9f));
    Vector2 dot = {l->badge.x + 16, l->badge.y + l->badge.height / 2};
    DrawCircleV(dot, 6, Fade(theme.success, 0.25f));
    DrawCircleV(dot, 3.5f, theme.success);
    eyebrow(&ui->assets, "Server preview",
            (Rectangle){dot.x + 12, l->badge.y, l->badge.width - 40, l->badge.height}, theme.ink, ALIGN_LEFT);

    // Until the curtain is open, the splash coin is on its way here instead.
    const Rectangle c = l->coin;
    if (ui->anim.open >= 1)
        coin(ui->assets.bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, ui->anim.coin);

    const char *first = "Golden", *second = "Squad";
    const f32 size = theme.display, spacing = -1;
    f32 width = MeasureTextEx(ui->assets.bold, first, size, spacing).x;
    Rectangle title = l->title;
    label(ui->assets.bold, first, title, size, spacing, theme.gold, ALIGN_LEFT);
    title.x += width + spacing;
    title.width -= width;
    label(ui->assets.bold, second, title, size, spacing, theme.ink, ALIGN_LEFT);

    label(ui->assets.regular, "Minecraft server launcher for the squad", l->tagline, theme.body + 1, 0,
          theme.muted, ALIGN_LEFT);

    for (s32 i = 0; i < NEWS_COUNT && i < a->feed.count; i++)
        news_card(&ui->assets, l->news[i], &a->feed.items[i], ui->anim.hover[NEWS_FIRST + i]);
}

static void draw_dock(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    const Rectangle d = l->dock;
    blade(d, theme.cut * 1.5f, Fade(theme.panel, 0.88f), Fade(theme.bg, 0.94f));
    blade_outline(d, theme.cut * 1.5f, theme.line, Fade(theme.edge, 0.85f));

    eyebrow(&ui->assets, "Select build", l->builds_header, theme.muted, ALIGN_LEFT);
    eyebrow(&ui->assets, builds[a->selected].id, l->builds_header, theme.gold, ALIGN_RIGHT);
    for (size_t i = 0; i < BUILD_COUNT; i++)
        build_card(&ui->assets, l->builds[i], &builds[i], ui->assets.icons[i], i == a->selected,
                   ui->anim.hover[BUILD_FIRST + i]);

    const f32 divider = l->play.x - theme.pad;
    DrawRectangleGradientV((s32)divider, (s32)(d.y + theme.pad), 1, (s32)(d.height - 2 * theme.pad),
                           Fade(theme.edge, 0), Fade(theme.edge, 0.9f));

    PlayStatus status;
    status_play(a, &status);
    // A problem needs to be read in full: it takes the whole width, on up to
    // three lines around the row. Anything else shares the row with the memory.
    const f32 size = theme.caption, memory = 120;
    Rectangle line = l->status;
    if (status.problem)
    {
        const usize needed = text_lines(ui->assets.regular, status.line, size, line.width);
        const f32 height = size + 1, lines = (f32)(needed < 3 ? needed : 3);
        line.y += (line.height - lines * height) / 2;
        line.height = lines * height;
        label_lines(ui->assets.regular, status.line, line, size, height, theme.error);
    }
    else
    {
        line.width -= memory;
        label(ui->assets.regular, status.line, line, size + 1, 0, theme.muted, ALIGN_LEFT);
        eyebrow(&ui->assets, TextFormat("%d MB RAM", a->ram), l->status, theme.ink, ALIGN_RIGHT);
    }
    play_button(&ui->assets, l->play, status.title, status.detail, a->progress, ui->anim.hover[PLAY],
                ui->anim.press, status.busy, now);
}

static void draw_settings_modal(const Ui *ui, const App *a, const Layout *l, f64 now)
{

    DrawRectangleRec(l->window, Fade(theme.shadow, 0.62f));
    const Rectangle m = l->modal;
    const f32 p = 2 * theme.pad;
    blade_glow(m, theme.cut * 2, theme.amber, 0.5f);
    blade(m, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(m, theme.cut * 2, theme.line, theme.edge);

    Rectangle row = {m.x + p, m.y + p - 4, m.width - 2 * p, theme.heading + 4};
    label(ui->assets.bold, "Launcher settings", row, theme.heading, 0, theme.ink, ALIGN_LEFT);
    row.y += row.height + 2;
    row.height = theme.row;
    label(ui->assets.regular, "Memory and where the game is installed", row, theme.caption + 2, 0, theme.muted,
          ALIGN_LEFT);

    Rectangle value = {m.x + p, l->slider.y - theme.heading - 2 * theme.gap, m.width - 2 * p, theme.heading};
    eyebrow(&ui->assets, "Allocated memory", value, theme.muted, ALIGN_LEFT);
    label(ui->assets.bold, TextFormat("%d MB", a->draft_ram), value, theme.heading, 0, theme.gold, ALIGN_RIGHT);

    const s32 steps = (RAM_MAX - RAM_MIN) / RAM_STEP + 1;
    block_slider(l->slider, steps, ui->anim.ram, ui->anim.hover[SLIDER]);

    Rectangle range = {l->slider.x, l->slider.y + l->slider.height + theme.small, l->slider.width, theme.row};
    eyebrow(&ui->assets, TextFormat("%d GB", RAM_MIN / 1024), range, theme.muted, ALIGN_LEFT);
    eyebrow(&ui->assets, TextFormat("%d GB", RAM_MAX / 1024), range, theme.muted, ALIGN_RIGHT);

    Rectangle heading = {l->path.x, l->path.y - theme.row - theme.small, l->path.width, theme.row};
    eyebrow(&ui->assets, "Install location", heading, theme.muted, ALIGN_LEFT);
    const bool editing = a->editing == EDIT_PATH;
    const char *path = a->draft_path_text.items ? a->draft_path_text.items : "";
    path_field(&ui->assets, l->path, path, editing, editing && fmod(now - ui->caret_epoch, 1.0) < 0.5,
               ui->anim.hover[PATH]);
    ghost_button(&ui->assets, l->browse, a->picking ? "Waiting..." : "Browse", ui->anim.hover[BROWSE], !a->picking);
    ghost_button(&ui->assets, l->path_reset, "Default", ui->anim.hover[PATH_RESET], true);

    const StatusLine hint = status_settings(a);
    label(ui->assets.regular, hint.text, l->settings_hint, theme.caption, 0, tone_ink(hint.tone), ALIGN_LEFT);

    Rectangle esc = {m.x + p, l->save.y, 200, l->save.height};
    eyebrow(&ui->assets, "Esc to cancel", esc, theme.muted, ALIGN_LEFT);
    action_button(&ui->assets, l->save, "Save", ui->anim.hover[SAVE]);
}

static void draw_account_window(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    DrawRectangleRec(l->window, Fade(theme.shadow, 0.62f));
    const Rectangle m = l->account_window;
    const f32 p = 2 * theme.pad;
    blade_glow(m, theme.cut * 2, theme.amber, 0.5f);
    blade(m, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(m, theme.cut * 2, theme.line, theme.edge);
    close_button(l->account_close, ui->anim.hover[ACCOUNT_CLOSE]);

    Rectangle row = {m.x + p, m.y + p - 4, m.width - 2 * p - theme.icon_button, theme.heading + 4};
    label(ui->assets.bold, a->registering ? "Create an account" : "Sign in", row, theme.heading, 0, theme.ink,
          ALIGN_LEFT);
    row.y += row.height + 2;
    row.height = theme.row;
    label(ui->assets.regular, "Your nickname on the GoldenSquad server is yours alone", row, theme.caption + 2, 0,
          theme.muted, ALIGN_LEFT);

    tab_button(&ui->assets, l->account_login_tab, "Sign in", !a->registering, ui->anim.hover[ACCOUNT_LOGIN_TAB]);
    tab_button(&ui->assets, l->account_register_tab, "Create account", a->registering,
               ui->anim.hover[ACCOUNT_REGISTER_TAB]);

    const bool caret = fmod(now - ui->caret_epoch, 1.0) < 0.5;
    const struct
    {
        Rectangle r;
        const char *title, *placeholder, *text;
        bool secret;
        EditField field;
        Control control;
    } fields[] = {
        {l->account_nick, "Nickname", "3 to 16 letters, digits or _", a->nickname.items, false, EDIT_NICK,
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
        eyebrow(&ui->assets, fields[i].title, heading, theme.muted, ALIGN_LEFT);
        const bool editing = a->editing == fields[i].field;
        text_field(&ui->assets, fields[i].r, fields[i].placeholder, fields[i].text ? fields[i].text : "",
                   fields[i].secret, editing, editing && caret, ui->anim.hover[fields[i].control]);
    }

    // The sign-in tab has no third field, so its hint moves up into that place.
    Rectangle hint_area = l->account_hint;
    if (!a->registering)
        hint_area.y = l->account_repeat.y - theme.row;
    hint_area.height = l->account_submit.y - theme.gap - hint_area.y;
    const StatusLine hint = status_account(a);
    label_lines(ui->assets.regular, hint.text, hint_area, theme.caption + 1, theme.row, tone_ink(hint.tone));

    Rectangle esc = {m.x + p, l->account_submit.y, 200, l->account_submit.height};
    eyebrow(&ui->assets, "Esc to cancel", esc, theme.muted, ALIGN_LEFT);
    if (!app_enabled(a, ACCOUNT_SUBMIT))
        ghost_button(&ui->assets, l->account_submit, "Please wait", 0, false);
    else
        action_button(&ui->assets, l->account_submit, a->registering ? "Create account" : "Sign in",
                      ui->anim.hover[ACCOUNT_SUBMIT]);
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
    // One buffer: a word is appended in place and taken back if it does not fit.
    char line[512];
    usize used = 0, i = 0;
    while (i < len)
    {
        while (i < len && src[i] == ' ')
            i++;
        const usize start = i;
        while (i < len && src[i] != ' ')
            i++;
        usize word = i - start;
        if (word == 0)
            break;
        if (word > sizeof(line) - 1)
            word = sizeof(line) - 1;

        const usize gap = used ? 1 : 0;
        bool fits = used + gap + word < sizeof(line);
        if (fits)
        {
            if (gap)
                line[used] = ' ';
            memcpy(line + used + gap, src + start, word);
            line[used + gap + word] = '\0';
            fits = used == 0 || MeasureTextEx(font, line, size, spacing).x <= width;
        }
        if (fits)
        {
            used += gap + word;
            continue;
        }
        line[used] = '\0';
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

static void draw_news_reader(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    const f32 k = ui->anim.reader;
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
    eyebrow(&ui->assets, "All news", header, Fade(theme.ink, fade), ALIGN_LEFT);
    eyebrow(&ui->assets, TextFormat("%d", a->feed.count), header, Fade(theme.muted, fade), ALIGN_RIGHT);
    EndScissorMode();

    const Rectangle list = l->reader_list;
    BeginScissorMode((s32)list.x - 8, (s32)list.y, (s32)list.width + 16, (s32)list.height);
    for (s32 i = 0; i < a->feed.count; i++)
    {
        Rectangle item = reader_item_rect(l, i, ui->reader_items.offset);
        if (item.y + item.height < list.y || item.y > list.y + list.height)
            continue;
        const f32 stagger = ease_out((k - 0.8f - 0.02f * (f32)i) / 0.2f);
        item.x -= (1 - stagger) * 18;
        reader_item(&ui->assets, item, &a->feed.items[i], i == a->reader_item,
                    ui->anim.hover[READER_ITEM_FIRST + i], fade * stagger);
    }
    EndScissorMode();

    const f32 divider = list.x + list.width + 20;
    DrawRectangleGradientV((s32)divider, (s32)list.y, 1, (s32)list.height, Fade(theme.edge, 0.9f * fade),
                           Fade(theme.edge, 0));

    const Rectangle body = l->reader_body;
    const NewsItem *item = &a->feed.items[a->reader_item];
    Article ar = {
        .assets = &ui->assets,
        .area = body,
        .scroll = ui->reader_text.offset,
        .elapsed = now - ui->reader_epoch,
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
        const f32 thumb_y = body.y + (body.height - thumb_h) * (ui->reader_text.offset / (content - body.height));
        DrawRectangleRec((Rectangle){track_x, body.y, 2, body.height}, Fade(theme.edge, 0.5f * fade));
        DrawRectangleRec((Rectangle){track_x - 1, thumb_y, 4, thumb_h}, Fade(theme.gold, 0.8f * fade));
    }

    close_button(l->reader_close, ui->anim.hover[READER_CLOSE]);
}

// Update window
// ================================================================================================================

static void draw_update_steps(const Ui *ui, const UpdateProgress *progress, Rectangle row, f64 now)
{
    static const char *names[] = {"Download", "Unpack", "Install", "Restart"};
    const s32 current = progress->step;
    const bool failed = progress->failed;
    const f32 slot = row.width / (f32)array_len(names);
    for (s32 i = 0; i < (s32)array_len(names); i++)
    {
        const f32 x = row.x + (f32)i * slot;
        const Vector2 at = {x + 9, row.y + row.height / 2};
        const bool done = i < current, active = i == current;
        // The connector runs from the end of this label to the next marker.
        const f32 text = MeasureTextEx(ui->assets.bold, TextToUpper(names[i]), theme.caption, theme.tracking).x;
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
        eyebrow(&ui->assets, names[i], (Rectangle){at.x + 16, row.y, slot - 32, row.height}, ink, ALIGN_LEFT);
    }
}

static void draw_update_window(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    if (!update_window_visible(a))
        return;
    const UpdateStatus *u = &a->update;
    UpdateProgress progress;
    status_updating(a, &progress);
    const bool failed = progress.failed;

    DrawRectangleRec(l->window, Fade(theme.shadow, 0.78f));
    const Rectangle r = l->update;
    blade_glow(r, theme.cut * 2, failed ? theme.error : theme.amber, 0.6f);
    blade(r, theme.cut * 2, theme.panel, theme.bg);
    blade_outline(r, theme.cut * 2, theme.line, theme.edge);

    const Rectangle c = l->update_coin;
    if (ui->anim.open >= 1)
        coin(ui->assets.bold, (Vector2){c.x + c.width / 2, c.y + c.height / 2}, c.width / 2, ui->anim.coin);
    const f32 tx = c.x + c.width + 18, tw = r.x + r.width - 2 * theme.pad - tx;
    label(ui->assets.bold, failed ? "Update failed" : "Updating GoldenSquad", (Rectangle){tx, c.y, tw, 30},
          theme.heading + 2, 0, theme.ink, ALIGN_LEFT);
    label(ui->assets.bold, TextFormat("v%s  →  v%s", LAUNCHER_VERSION, u->latest), (Rectangle){tx, c.y + 30, tw, 22},
          theme.body - 1, 0, theme.gold, ALIGN_LEFT);

    draw_update_steps(ui, &progress, (Rectangle){l->update_item.x, r.y + 110, l->update_item.width, 24}, now);

    // What is happening right now.
    const Rectangle item = l->update_item;
    eyebrow(&ui->assets, progress.stage, (Rectangle){item.x, item.y, item.width / 2, 16},
            failed ? theme.error : theme.gold, ALIGN_LEFT);
    eyebrow(&ui->assets, progress.detail, (Rectangle){item.x + item.width / 2, item.y, item.width / 2, 16},
            theme.muted, ALIGN_RIGHT);
    label(ui->assets.regular, progress.item, (Rectangle){item.x, item.y + 20, item.width, 24}, theme.body, 0,
          theme.ink, ALIGN_LEFT);
    block_progress(l->update_progress, progress.progress, now, progress.unmeasured);

    const Rectangle notes = l->update_notes;
    if (failed)
    {
        Article ar = {.assets = &ui->assets, .area = notes, .elapsed = 1e9, .fade = 1, .draw = true};
        article_wrap(&ar, ui->assets.bold, u->error, strlen(u->error), 0, theme.body, 0, theme.reader_line,
                     theme.error);
        ar.y += theme.small;
        const char *hint = TextFormat("Retry, or skip to keep playing on v%s for now.", LAUNCHER_VERSION);
        article_wrap(&ar, ui->assets.regular, hint, strlen(hint), 0, theme.body - 1, 0, theme.reader_line,
                     theme.muted);
        action_button(&ui->assets, l->update_retry, "Retry", ui->anim.hover[UPDATE_RETRY]);
        ghost_button(&ui->assets, l->update_skip, "Skip", ui->anim.hover[UPDATE_SKIP], true);
        return;
    }

    DrawRectangleRec((Rectangle){notes.x, notes.y - theme.pad, notes.width, 1}, Fade(theme.edge, 0.7f));
    eyebrow(&ui->assets, TextFormat("What's new in v%s", u->latest), (Rectangle){notes.x, notes.y, notes.width, 16},
            theme.muted, ALIGN_LEFT);
    const Rectangle text = {notes.x, notes.y + 26, notes.width, notes.height - 26};
    Article ar = {.assets = &ui->assets, .area = text, .elapsed = 1e9, .fade = 1, .draw = true};
    BeginScissorMode((s32)text.x - 8, (s32)text.y, (s32)text.width + 16, (s32)text.height);
    if (u->notes[0])
        article_body(&ar, u->notes);
    else
        article_wrap(&ar, ui->assets.regular, "No release notes.", 17, 0, theme.body, 0, theme.reader_line,
                     theme.muted);
    EndScissorMode();
    label(ui->assets.regular, "The launcher restarts by itself once the update is installed.",
          (Rectangle){notes.x, l->update_skip.y, notes.width, l->update_skip.height}, theme.caption + 1, 0,
          theme.muted, ALIGN_LEFT);
}

// Splash
// ================================================================================================================

// "GOLDENSQUAD" letter by letter, each one rising into place.
static void draw_splash_title(const Ui *ui, Rectangle r, f32 t)
{
    const char *text = "GOLDENSQUAD";
    const usize golden = 6, count = strlen(text);
    const f32 size = 46, spacing = 9;
    const Font font = ui->assets.bold;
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
static void draw_splash(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    const f32 open = ui->anim.open;
    if (!ui->splash && open >= 1)
        return;
    const f32 t = (f32)(now - ui->splash_epoch);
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
    draw_splash_title(ui, l->splash_title, t);
    DrawRectangleGradientV(0, (s32)(half - 40), (s32)w.width, 40, Fade(theme.amber, 0), Fade(theme.amber, 0.3f * seam));
    DrawRectangleRec((Rectangle){0, half - 2, w.width, 2}, Fade(theme.gold, seam));
    rlPopMatrix();

    // Lower half: tagline, loading bar and what is happening right now.
    rlPushMatrix();
    rlTranslatef(0, part, 0);
    DrawRectangleRec((Rectangle){w.x, half, w.width, w.height - half}, theme.bg);
    eyebrow(&ui->assets, "Minecraft server launcher", l->splash_tagline, Fade(theme.muted, ease_out((t - 0.8f) / 0.4f)),
            ALIGN_CENTER);
    const bool checked = update_checked(a);
    const f32 progress = fminf(clamp01(t / theme.splash_min), checked ? 1 : 0.85f);
    block_progress(l->splash_progress, ui->splash ? progress : 1, now, false);
    const Color status = Fade(theme.muted, ease_out((t - 0.2f) / 0.3f));
    char doing[96];
    status_startup(a, t, doing, sizeof(doing));
    // Dots count up for as long as the answer is on its way.
    const s32 dots = checked ? 0 : (s32)fmod(now * 3, 4);
    eyebrow(&ui->assets, TextFormat("%s%.*s", doing, dots, "..."), l->splash_status, status, ALIGN_LEFT);
    eyebrow(&ui->assets, TextFormat("%d%%", (s32)roundf((ui->splash ? progress : 1) * 100)), l->splash_status, status,
            ALIGN_RIGHT);
    DrawRectangleGradientV(0, (s32)half, (s32)w.width, 40, Fade(theme.amber, 0.3f * seam), Fade(theme.amber, 0));
    DrawRectangleRec((Rectangle){0, half, w.width, 2}, Fade(theme.gold, seam));
    rlPopMatrix();

    // The coin flies to where it lives: the update window if one is opening,
    // otherwise the hero, which is still sliding in.
    Rectangle dest = l->coin;
    dest.x += hero_shift(ui);
    if (update_window_visible(a))
        dest = l->update_coin;
    const f32 fly = ease_in_out(open / 0.85f);
    const Vector2 to = {dest.x + dest.width / 2, dest.y + dest.height / 2};
    const Vector2 at = {home.x + (to.x - home.x) * fly, home.y + (to.y - home.y) * fly};
    const f32 radius = (sc.width / 2 * ease_out_back(t / 0.7f)) * (1 - fly) + dest.width / 2 * fly;
    if (radius > 1)
        coin(ui->assets.bold, at, radius, ui->anim.coin);

    // The window itself fades in from black.
    const f32 dark = 1 - ease_out(t / 0.5f);
    if (dark > 0)
        DrawRectangleRec(w, Fade(BLACK, dark));
}

void render(const Ui *ui, const App *a, const Layout *l, f64 now)
{
    draw_background(ui, l);

    // While the curtain opens, each part slides in from its own edge.
    rlPushMatrix();
    rlTranslatef(hero_shift(ui), 0, 0);
    draw_hero(ui, a, l);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, 90 * (1 - entrance(ui, 0.35f)), 0);
    draw_dock(ui, a, l, now);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0, -theme.topbar * (1 - entrance(ui, 0.3f)), 0);
    draw_topbar(ui, a, l);
    rlPopMatrix();

    if (a->modal)
        draw_settings_modal(ui, a, l, now);
    if (a->account_window)
        draw_account_window(ui, a, l, now);
    draw_news_reader(ui, a, l, now);
    draw_update_window(ui, a, l, now);
    draw_splash(ui, a, l, now);
}
