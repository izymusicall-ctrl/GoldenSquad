#include "widgets.h"
#include <math.h>
#include <rlgl.h>
#include <string.h>

static Rectangle inset(Rectangle r, f32 d)
{
    return (Rectangle){r.x + d, r.y + d, r.width - 2 * d, r.height - 2 * d};
}

static void vertex(Vector2 p, Rectangle bounds, Color top, Color bottom)
{
    Color c = ColorLerp(top, bottom, fminf(1, fmaxf(0, (p.y - bounds.y) / bounds.height)));
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex2f(p.x, p.y);
}

// Fills a convex polygon whose points go clockwise on screen, shading it from
// `top` to `bottom` across `bounds`.
static void fill_convex(const Vector2 *points, s32 count, Rectangle bounds, Color top, Color bottom)
{
    FDS_ASSERT(count >= 3, "A polygon needs at least three points");
    Vector2 center = {0};
    for (s32 i = 0; i < count; i++)
    {
        center.x += points[i].x / (f32)count;
        center.y += points[i].y / (f32)count;
    }
    rlBegin(RL_TRIANGLES);
    for (s32 i = 0; i < count; i++)
    {
        vertex(center, bounds, top, bottom);
        vertex(points[(i + 1) % count], bounds, top, bottom);
        vertex(points[i], bounds, top, bottom);
    }
    rlEnd();
}

static void blade_points(Rectangle r, f32 cut, Vector2 out[6])
{
    cut = fminf(cut, fminf(r.width, r.height) / 2);
    out[0] = (Vector2){r.x + cut, r.y};
    out[1] = (Vector2){r.x + r.width, r.y};
    out[2] = (Vector2){r.x + r.width, r.y + r.height - cut};
    out[3] = (Vector2){r.x + r.width - cut, r.y + r.height};
    out[4] = (Vector2){r.x, r.y + r.height};
    out[5] = (Vector2){r.x, r.y + cut};
}

void label(Font font, const char *text, Rectangle r, f32 size, f32 spacing, Color ink, Align align)
{
    Vector2 measure = MeasureTextEx(font, text, size, spacing);
    if (measure.x > r.width && measure.x > 0)
    {
        f32 k = r.width / measure.x;
        size *= k;
        spacing *= k;
        measure.x = r.width;
    }
    f32 x = r.x;
    if (align == ALIGN_CENTER) x += (r.width - measure.x) / 2;
    if (align == ALIGN_RIGHT)  x += r.width - measure.x;
    DrawTextEx(font, text, (Vector2){roundf(x), roundf(r.y + (r.height - size) / 2)}, size, spacing, ink);
}

// How many bytes of `text` fit in `width` when broken between words: at
// least one word, so a word too long for a line still gets one of its own.
static usize line_break(Font font, const char *text, f32 size, f32 width, char *line, usize cap)
{
    usize fit = 0;
    for (usize i = 0; text[i] && i + 1 < cap;)
    {
        while (text[i] == ' ' && i + 1 < cap)
            i++;
        while (text[i] && text[i] != ' ' && i + 1 < cap)
            i++;
        memcpy(line, text, i);
        line[i] = '\0';
        if (fit > 0 && MeasureTextEx(font, line, size, 0).x > width)
            break;
        fit = i;
    }
    line[fit] = '\0';
    return fit;
}

usize text_lines(Font font, const char *text, f32 size, f32 width)
{
    FDS_ASSERT(text != NULL, "Text is NULL");
    char line[256];
    usize count = 0;
    while (*text)
    {
        const usize taken = line_break(font, text, size, width, line, sizeof(line));
        if (taken == 0)
            break;
        text += taken;
        while (*text == ' ')
            text++;
        count++;
    }
    return count;
}

void label_lines(Font font, const char *text, Rectangle r, f32 size, f32 line_height, Color ink)
{
    FDS_ASSERT(text != NULL && line_height > 0, "Invalid arguments to label_lines()");
    char line[256];
    for (f32 y = r.y; *text; y += line_height)
    {
        // The last line that fits takes whatever is left, shrunk by label().
        const bool last = y + 2 * line_height > r.y + r.height;
        const usize taken = line_break(font, text, size, last ? INFINITY : r.width, line, sizeof(line));
        if (taken == 0)
            break;
        label(font, line, (Rectangle){r.x, y, r.width, line_height}, size, 0, ink, ALIGN_LEFT);
        text += taken;
        while (*text == ' ')
            text++;
    }
}

// Uppercases ASCII and Cyrillic, which TextToUpper() leaves alone.
static const char *upper(const char *text)
{
    static char out[512];
    usize n = 0;
    while (*text)
    {
        s32 size = 0;
        s32 c = GetCodepointNext(text, &size);
        text += size;
        if (c >= 'a' && c <= 'z')           c -= 0x20;
        else if (c >= 0x0430 && c <= 0x044F) c -= 0x20; // а..я
        else if (c >= 0x0450 && c <= 0x045F) c -= 0x50; // ѐ..џ, incl. і ї є
        else if (c == 0x0491)                c = 0x0490; // ґ
        s32 len = 0;
        const char *utf8 = CodepointToUTF8(c, &len);
        if (n + (usize)len >= sizeof(out))
            break;
        memcpy(out + n, utf8, (usize)len);
        n += (usize)len;
    }
    out[n] = '\0';
    return out;
}

void eyebrow(const Assets *a, const char *text, Rectangle r, Color ink, Align align)
{
    label(a->bold, upper(text), r, theme.caption, theme.tracking, ink, align);
}

void blade(Rectangle r, f32 cut, Color top, Color bottom)
{
    Vector2 points[6];
    blade_points(r, cut, points);
    fill_convex(points, 6, r, top, bottom);
}

void blade_outline(Rectangle r, f32 cut, f32 thickness, Color color)
{
    Vector2 points[6];
    blade_points(inset(r, thickness / 2), cut, points);
    for (s32 i = 0; i < 6; i++)
        DrawLineEx(points[i], points[(i + 1) % 6], thickness, color);
}

void blade_glow(Rectangle r, f32 cut, Color color, f32 strength)
{
    for (s32 layer = 4; layer > 0; layer--)
    {
        f32 spread = (f32)layer * 2.5f;
        Color c = Fade(color, 0.05f * strength);
        blade(inset(r, -spread), cut + spread * 0.4f, c, c);
    }
}

void pill(Rectangle r, Color fill, Color border)
{
    DrawRectangleRounded(r, 1, CURVE_SEGMENTS, fill);
    DrawRectangleRoundedLinesEx(r, 1, CURVE_SEGMENTS, theme.line, border);
}

static void play_glyph(Rectangle box, Color color)
{
    Vector2 points[3] = {
        {box.x, box.y},
        {box.x + box.width, box.y + box.height / 2},
        {box.x, box.y + box.height},
    };
    fill_convex(points, 3, box, color, color);
}

// A light band that sweeps across the button every few seconds.
static void sheen(Rectangle r, f64 now)
{
    const f64 period = 3.6, sweep = 1.1;
    const f64 phase = fmod(now, period);
    if (phase > sweep)
        return;
    const f32 t = (f32)(phase / sweep), band = 28, skew = 22;
    const f32 x = r.x - band + t * (r.width + band + skew);
    Vector2 points[4] = {{x + skew, r.y}, {x + skew + band, r.y}, {x + band, r.y + r.height}, {x, r.y + r.height}};
    // Stay clear of the cut corners, which a rectangular scissor cannot follow.
    BeginScissorMode((s32)(r.x + theme.cut), (s32)r.y, (s32)(r.width - 2 * theme.cut), (s32)ceilf(r.height));
    fill_convex(points, 4, r, Fade(WHITE, 0.32f), Fade(WHITE, 0.12f));
    EndScissorMode();
}

void play_button(const Assets *a, Rectangle r, const char *title, const char *subtitle, f32 progress,
                 f32 hover, f32 press, bool busy, f64 now)
{
    r.y += press * theme.accent;
    const bool indeterminate = progress < 0;
    progress = fminf(1, fmaxf(0, progress));
    const f32 cut = theme.cut;
    const f32 side = r.height - 16;
    const Rectangle cell = {r.x + 8, r.y + 8, side, side};
    const Vector2 center = {cell.x + side / 2, cell.y + side / 2};
    const f32 text_x = cell.x + side + 16;
    const Rectangle title_row = {text_x, r.y + r.height / 2 - 24, r.x + r.width - cut - text_x, 26};
    const Rectangle subtitle_row = {text_x, r.y + r.height / 2 + 3, title_row.width, 18};

    if (busy)
    {
        blade_glow(r, cut, theme.amber, 0.5f);
        blade(r, cut, ColorLerp(theme.panel, theme.edge, 0.3f), theme.panel);
        blade_outline(r, cut, theme.line, Fade(theme.gold, 0.55f));
        blade(cell, cut * 0.6f, Fade(theme.bg, 0.9f), Fade(theme.bg, 0.95f));

        const f32 ring = side / 2 - 8;
        DrawRing(center, ring - 4, ring, 0, 360, 48, Fade(theme.edge, 0.8f));
        if (indeterminate)
        {
            const f32 start = (f32)fmod(now * 300, 360);
            DrawRing(center, ring - 4, ring, start, start + 90, 24, theme.gold);
        }
        else
        {
            DrawRing(center, ring - 4, ring, -90, -90 + 360 * progress, 48, theme.gold);
            label(a->bold, TextFormat("%d", (s32)(100 * progress)), (Rectangle){cell.x, cell.y, side, side},
                  theme.caption + 2, 0, theme.ink, ALIGN_CENTER);
            DrawRectangleRec((Rectangle){r.x + cut, r.y + r.height - 3, (r.width - 2 * cut) * progress, 3},
                             theme.gold);
        }
        label(a->bold, upper(title), title_row, theme.body + 3, theme.tracking + 1, theme.ink, ALIGN_LEFT);
        label(a->regular, subtitle, subtitle_row, theme.caption + 1, 0, theme.muted, ALIGN_LEFT);
        return;
    }

    blade_glow(r, cut, theme.amber, 1 + hover);
    blade(r, cut, ColorLerp(theme.gold, WHITE, 0.22f * hover), ColorLerp(theme.amber, theme.gold, 0.3f * hover));
    sheen(r, now);
    DrawLineEx((Vector2){r.x + cut, r.y + 1}, (Vector2){r.x + r.width, r.y + 1}, theme.line, Fade(WHITE, 0.6f));

    blade(cell, cut * 0.6f, Fade(theme.bg, 0.86f), Fade(theme.bg, 0.95f));
    const f32 glyph = 20;
    play_glyph((Rectangle){center.x - glyph * 0.35f + 3 * hover, center.y - glyph / 2, glyph * 0.85f, glyph},
               ColorLerp(theme.gold, WHITE, 0.3f * hover));

    label(a->bold, upper(title), title_row, theme.body + 5, theme.tracking + 1.5f, theme.bg, ALIGN_LEFT);
    label(a->bold, subtitle, subtitle_row, theme.caption + 1, 0, Fade(theme.bg, 0.72f), ALIGN_LEFT);
}

void action_button(const Assets *a, Rectangle r, const char *text, f32 hover)
{
    blade_glow(r, theme.cut * 0.75f, theme.amber, 0.6f + hover);
    blade(r, theme.cut * 0.75f, ColorLerp(theme.gold, WHITE, 0.25f * hover),
          ColorLerp(theme.amber, theme.gold, 0.35f * hover));
    label(a->bold, upper(text), r, theme.body - 2, theme.tracking, theme.bg, ALIGN_CENTER);
}

void ghost_button(const Assets *a, Rectangle r, const char *text, f32 hover, bool enabled)
{
    const f32 cut = theme.cut * 0.6f;
    blade(r, cut, ColorLerp(theme.glass, theme.edge, 0.4f * hover), theme.glass);
    blade_outline(r, cut, theme.line, ColorLerp(theme.edge, theme.gold, hover));
    Color ink = enabled ? ColorLerp(theme.ink, theme.gold, hover) : theme.muted;
    label(a->bold, upper(text), r, theme.caption, theme.tracking, ink, ALIGN_CENTER);
}

void close_button(Rectangle r, f32 hover)
{
    blade(r, theme.cut * 0.75f, ColorLerp(theme.glass, theme.edge, 0.35f * hover), theme.glass);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));
    const Color color = ColorLerp(theme.muted, theme.gold, hover);
    const Vector2 c = {r.x + r.width / 2, r.y + r.height / 2};
    const f32 d = 6;
    DrawLineEx((Vector2){c.x - d, c.y - d}, (Vector2){c.x + d, c.y + d}, 2, color);
    DrawLineEx((Vector2){c.x - d, c.y + d}, (Vector2){c.x + d, c.y - d}, 2, color);
}

void icon_button(Rectangle r, f32 hover)
{
    blade(r, theme.cut * 0.75f, ColorLerp(theme.glass, theme.edge, 0.35f * hover), theme.glass);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));

    Color color = ColorLerp(theme.muted, theme.gold, hover);
    Vector2 c = {r.x + r.width / 2, r.y + r.height / 2};
    for (s32 i = 0; i < 8; i++)
        DrawRectanglePro((Rectangle){c.x, c.y, 4, 19}, (Vector2){2, 9.5f}, (f32)i * 45 + 22.5f * hover, color);
    DrawCircleV(c, 7, color);
    DrawCircleV(c, 3, ColorLerp(theme.glass, theme.edge, 0.35f * hover));
}

static void iso_cube(Rectangle box, f32 glow, f32 hover)
{
    const Color idle_top = {122, 116, 108, 255}, idle_right = {82, 77, 71, 255}, idle_left = {58, 54, 50, 255};
    f32 k = fmaxf(glow, 0.45f * hover);
    Color top   = ColorLerp(idle_top, theme.gold, k);
    Color right = ColorLerp(idle_right, theme.amber, k);
    Color left  = ColorLerp(idle_left, ColorLerp(theme.amber, theme.bg, 0.45f), k);

    f32 x = box.x, y = box.y, w = box.width, h = box.height, cx = x + w / 2;
    Vector2 top_face[4]   = {{cx, y}, {x + w, y + h / 4}, {cx, y + h / 2}, {x, y + h / 4}};
    Vector2 right_face[4] = {{cx, y + h / 2}, {x + w, y + h / 4}, {x + w, y + 3 * h / 4}, {cx, y + h}};
    Vector2 left_face[4]  = {{x, y + h / 4}, {cx, y + h / 2}, {cx, y + h}, {x, y + 3 * h / 4}};
    fill_convex(top_face, 4, box, top, top);
    fill_convex(right_face, 4, box, right, right);
    fill_convex(left_face, 4, box, left, left);
}

void build_card(const Assets *a, Rectangle r, const Build *b, Texture2D icon, bool active, f32 hover)
{
    r.y -= 2 * hover;
    Color top    = ColorLerp(theme.glass, theme.amber, active ? 0.24f : 0.06f * hover);
    Color bottom = ColorLerp(theme.glass, theme.amber, active ? 0.07f : 0);
    if (active)
        blade_glow(r, theme.cut, theme.amber, 0.7f + 0.5f * hover);
    blade(r, theme.cut, ColorLerp(top, theme.edge, 0.25f * hover), bottom);
    blade_outline(r, theme.cut, theme.line,
                  active ? theme.gold : ColorLerp(Fade(theme.edge, 0.9f), theme.gold, 0.6f * hover));
    if (active)
    {
        Vector2 wedge[3] = {{r.x, r.y}, {r.x + theme.cut - 3, r.y}, {r.x, r.y + theme.cut - 3}};
        fill_convex(wedge, 3, r, theme.gold, theme.gold);
    }

    const f32 p = 14, side = 26;
    Rectangle box = {r.x + p, r.y + p, side, side};
    if (IsTextureValid(icon))
        DrawTexturePro(icon, (Rectangle){0, 0, (f32)icon.width, (f32)icon.height}, box, (Vector2){0}, 0, WHITE);
    else
        iso_cube(box, active ? 1 : 0, hover);

    Rectangle version = {box.x + side + theme.small, box.y, r.width - 2 * p - side - theme.small, side};
    eyebrow(a, b->version, version, active ? theme.gold : theme.muted, ALIGN_RIGHT);

    Rectangle name = {r.x + p, r.y + r.height - p - 22, r.width - 2 * p, 22};
    label(a->bold, b->name, name, theme.body - 1, 0, theme.ink, ALIGN_LEFT);
}

void news_card(const Assets *a, Rectangle r, const NewsItem *item, f32 hover)
{
    r.y -= 2 * hover;
    blade(r, theme.cut, ColorLerp(theme.glass, theme.edge, 0.3f * hover), theme.glass);
    blade_outline(r, theme.cut, theme.line, ColorLerp(Fade(theme.edge, 0.8f), theme.gold, 0.7f * hover));
    DrawRectangleRec((Rectangle){r.x + 16, r.y + 18, theme.accent, r.height - 36}, theme.gold);

    const f32 x = r.x + 30, w = r.width - 30 - 40;
    eyebrow(a, item->category, (Rectangle){x, r.y + 16, w, 16}, theme.gold, ALIGN_LEFT);
    label(a->bold, item->title, (Rectangle){x, r.y + 38, w, 26}, theme.body, 0, theme.ink, ALIGN_LEFT);

    Color color = ColorLerp(theme.muted, theme.gold, hover);
    Vector2 tip = {r.x + r.width - 22 + 4 * hover, r.y + r.height / 2};
    DrawLineEx((Vector2){tip.x - 6, tip.y - 6}, tip, 2, color);
    DrawLineEx((Vector2){tip.x - 6, tip.y + 6}, tip, 2, color);
}

void reader_item(const Assets *a, Rectangle r, const NewsItem *item, bool active, f32 hover, f32 alpha)
{
    Color top = active ? ColorLerp(theme.glass, theme.amber, 0.2f) : ColorLerp(theme.glass, theme.edge, 0.35f * hover);
    blade(r, theme.cut * 0.75f, Fade(top, alpha), Fade(theme.glass, alpha));
    Color border = active ? theme.gold : ColorLerp(Fade(theme.edge, 0.7f), theme.gold, 0.6f * hover);
    blade_outline(r, theme.cut * 0.75f, theme.line, Fade(border, alpha));
    if (active)
        DrawRectangleRec((Rectangle){r.x + 12, r.y + 16, theme.accent, r.height - 32}, Fade(theme.gold, alpha));

    const f32 x = r.x + 26, w = r.width - 26 - 14;
    Rectangle row = {x, r.y + 14, w, 16};
    eyebrow(a, item->category, row, Fade(active ? theme.gold : theme.muted, alpha), ALIGN_LEFT);
    eyebrow(a, item->date, row, Fade(theme.muted, alpha), ALIGN_RIGHT);
    label(a->bold, item->title, (Rectangle){x, r.y + 34, w, 22}, theme.body - 1, 0, Fade(theme.ink, alpha),
          ALIGN_LEFT);
}

// One bullet per character of a `secret`, never the text itself. As many as
// fit; the newest characters are the ones that show.
void text_field(const Assets *a, Rectangle r, const char *placeholder, const char *text, bool secret, bool editing,
                bool caret, f32 hover)
{
    FDS_ASSERT(a && placeholder && text, "Invalid arguments to text_field()");
    blade(r, theme.cut * 0.75f, ColorLerp(theme.glass, theme.panel, hover), theme.glass);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));
    Rectangle box = inset(r, 14);
    const f32 size = theme.body - 1;
    if (!text[0] && !editing)
    {
        label(a->regular, placeholder, box, size, 0, theme.muted, ALIGN_LEFT);
        return;
    }
    f32 end = 0;
    if (secret)
    {
        static const char bullet[] = "•";
        const f32 step = MeasureTextEx(a->regular, bullet, size, 0).x + 1;
        s32 count = 0;
        for (const char *c = text; *c; c++)
            if (((u8)*c & 0xC0) != 0x80)
                count++;
        const s32 shown = (s32)fminf((f32)count, floorf((box.width - 4) / step));
        for (s32 i = 0; i < shown; i++)
            DrawTextEx(a->regular, bullet, (Vector2){roundf(box.x + (f32)i * step), roundf(r.y + (r.height - size) / 2)},
                       size, 0, theme.ink);
        end = (f32)shown * step - 1;
    }
    else
    {
        label(a->regular, text, box, size, 0, theme.ink, ALIGN_LEFT);
        end = fminf(MeasureTextEx(a->regular, text, size, 0).x, box.width - 4);
    }
    if (caret)
        DrawRectangleRec((Rectangle){box.x + end + 2, r.y + (r.height - theme.body) / 2, 2, theme.body}, theme.gold);
}

void tab_button(const Assets *a, Rectangle r, const char *text, bool active, f32 hover)
{
    const f32 cut = theme.cut * 0.6f;
    if (active)
        blade(r, cut, ColorLerp(theme.edge, theme.gold, 0.25f), theme.panel);
    else
        blade(r, cut, ColorLerp(theme.glass, theme.edge, 0.4f * hover), theme.glass);
    blade_outline(r, cut, theme.line, active ? theme.gold : ColorLerp(theme.edge, theme.gold, hover));
    const Color ink = active ? theme.gold : ColorLerp(theme.muted, theme.ink, hover);
    label(a->bold, upper(text), r, theme.caption, theme.tracking, ink, ALIGN_CENTER);
}

// The nickname in the top bar. The light is green and the name bright while
// a session is saved; a name that still has to sign in is dimmed.
void account_badge(const Assets *a, Rectangle r, const char *name, bool signed_in, f32 hover)
{
    FDS_ASSERT(a && name, "Invalid arguments to account_badge()");
    blade(r, theme.cut * 0.75f, ColorLerp(theme.glass, theme.panel, hover), theme.glass);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));
    Rectangle box = inset(r, 14);
    const Vector2 dot = {box.x + 4, r.y + r.height / 2};
    const Color light = signed_in ? theme.success : theme.muted;
    DrawCircleV(dot, 6, Fade(light, 0.25f));
    DrawCircleV(dot, 3.5f, light);
    box.x += 16;
    box.width -= 16;
    const Color ink = signed_in ? theme.ink : ColorLerp(theme.muted, theme.ink, hover);
    label(a->regular, name[0] ? name : "Not signed in", box, theme.body - 1, 0, ink, ALIGN_LEFT);
}

// Long paths keep their end visible ("…/share/goldensquad"): that is the part
// that tells folders apart.
static void label_tail(Font font, const char *text, Rectangle r, f32 size, Color ink)
{
    const char *shown = text;
    while (*shown && MeasureTextEx(font, TextFormat("…%s", shown), size, 0).x > r.width)
    {
        s32 skip = 0;
        GetCodepointNext(shown, &skip);
        shown += skip;
    }
    label(font, shown == text ? text : TextFormat("…%s", shown), r, size, 0, ink, ALIGN_LEFT);
}

void path_field(const Assets *a, Rectangle r, const char *path, bool editing, bool caret, f32 hover)
{
    blade(r, theme.cut * 0.75f, ColorLerp(theme.glass, theme.panel, hover), theme.glass);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));
    Rectangle box = inset(r, 14);
    box.width -= 4;
    const f32 size = theme.body - 2;
    label_tail(a->regular, path, box, size, editing ? theme.ink : ColorLerp(theme.muted, theme.ink, 0.6f));
    if (caret)
    {
        f32 width = fminf(MeasureTextEx(a->regular, path, size, 0).x, box.width);
        DrawRectangleRec((Rectangle){box.x + width + 2, r.y + (r.height - size) / 2, 2, size}, theme.gold);
    }
}

// A 5x5 mirrored pixel avatar derived from the nickname, so every player gets
// a recognisable mark that changes as they type.
void identicon(Rectangle r, const char *seed, f32 hover)
{
    blade(r, theme.cut * 0.75f, theme.panel, theme.bg);
    blade_outline(r, theme.cut * 0.75f, theme.line, ColorLerp(theme.edge, theme.gold, hover));

    u32 hash = 2166136261u;
    for (const char *c = seed; *c; c++)
        hash = (hash ^ (u8)*c) * 16777619u;

    const f32 cell = (r.width - 16) / 5;
    Color color = ColorLerp(theme.amber, theme.gold, (f32)((hash >> 16) & 0xff) / 255.0f);
    if (!seed[0])
        color = Fade(theme.edge, 0.8f);
    for (s32 row = 0; row < 5; row++)
    {
        for (s32 col = 0; col < 3; col++)
        {
            bool on = seed[0] ? (hash >> (row * 3 + col)) & 1 : (row + col) % 2 == 0;
            if (!on) continue;
            f32 y = r.y + 8 + (f32)row * cell;
            DrawRectangleRec((Rectangle){r.x + 8 + (f32)col * cell, y, cell, cell}, color);
            DrawRectangleRec((Rectangle){r.x + 8 + (f32)(4 - col) * cell, y, cell, cell}, color);
        }
    }
}

void block_progress(Rectangle r, f32 value, f64 now, bool indeterminate)
{
    const s32 blocks = (s32)fmaxf(8, r.width / 16);
    const f32 gap = 3;
    const f32 block = (r.width - (f32)(blocks - 1) * gap) / (f32)blocks;
    // Indeterminate: a short lit run sweeps across, for steps with no measure.
    const f32 sweep = (f32)fmod(now * 1.4, 1.0) * (f32)(blocks + 6) - 6;
    for (s32 i = 0; i < blocks; i++)
    {
        const f32 x = r.x + (f32)i * (block + gap);
        const f32 t = (f32)i / (f32)(blocks - 1);
        bool lit = indeterminate ? (f32)i >= sweep && (f32)i < sweep + 6 : (f32)(i + 1) <= value * (f32)blocks + 0.001f;
        Color c = lit ? ColorLerp(theme.amber, theme.gold, t) : Fade(theme.edge, 0.6f);
        DrawRectangleRec((Rectangle){x, r.y, block, r.height}, c);
    }
}

void block_slider(Rectangle r, s32 steps, f32 value, f32 hover)
{
    FDS_ASSERT(steps > 1, "A slider needs at least two steps");
    const f32 gap = 3;
    const f32 block = (r.width - (f32)(steps - 1) * gap) / (f32)steps;
    const f32 thumb_x = r.x + r.width * value;
    for (s32 i = 0; i < steps; i++)
    {
        f32 x = r.x + (f32)i * (block + gap);
        bool lit = x + block / 2 <= thumb_x + (block + gap) / 2;
        Color c = lit ? ColorLerp(theme.amber, theme.gold, (f32)i / (f32)(steps - 1)) : Fade(theme.edge, 0.6f);
        DrawRectangleRec((Rectangle){x, r.y, block, r.height}, c);
    }
    Vector2 center = {thumb_x, r.y + r.height / 2};
    DrawPoly(center, 4, theme.thumb + 3 + 2 * hover, 0, theme.bg);
    DrawPoly(center, 4, theme.thumb + 1 + 2 * hover, 0, theme.ink);
    DrawPoly(center, 4, theme.thumb - 2 + 2 * hover, 0, ColorLerp(theme.gold, WHITE, 0.3f * hover));
}

static void engraved_g(Font font, Vector2 c, f32 radius, f32 squash, Color face)
{
    const f32 size = radius * 1.25f;
    Vector2 measure = MeasureTextEx(font, "G", size, 0);
    Vector2 origin = {-measure.x / 2, -size / 2 - radius * 0.02f};

    // Squash the glyph with the coin by scaling around the coin's center.
    rlPushMatrix();
    rlTranslatef(c.x, c.y, 0);
    rlScalef(squash, 1, 1);
    DrawTextEx(font, "G", (Vector2){origin.x + 1.5f, origin.y + 1.5f}, size, 0, ColorLerp(face, WHITE, 0.45f));
    DrawTextEx(font, "G", origin, size, 0, ColorLerp(theme.amber, theme.bg, 0.45f));
    rlPopMatrix();
}

void coin(Font font, Vector2 c, f32 radius, f32 angle)
{
    const f32 thickness = radius * 0.2f;
    const f32 squash = cosf(angle);
    const f32 rx = fmaxf(fabsf(squash) * radius, 0.75f);
    const f32 shift = sinf(angle) * thickness / 2;
    const bool front = squash >= 0;

    DrawCircleGradient(c, radius * 1.9f, Fade(theme.amber, 0.22f), Fade(theme.amber, 0));

    // The rim: the far face plus the band joining it to the near face.
    const Color rim = ColorLerp(theme.amber, theme.bg, 0.4f);
    DrawEllipseV((Vector2){c.x - shift, c.y}, rx, radius, rim);
    DrawRectangleRec((Rectangle){fminf(c.x - shift, c.x + shift), c.y - radius, fabsf(2 * shift), 2 * radius}, rim);

    const Vector2 f = {c.x + shift, c.y};
    const Color face = front ? theme.gold : ColorLerp(theme.gold, theme.amber, 0.35f);
    const f32 k = rx / radius;
    DrawEllipseV(f, rx, radius, ColorLerp(face, WHITE, 0.15f));
    DrawEllipseV(f, rx * 0.86f, radius * 0.86f, ColorLerp(theme.amber, theme.bg, 0.15f));
    DrawEllipseV(f, rx * 0.8f, radius * 0.8f, face);
    if (k > 0.08f)
        engraved_g(font, f, radius, k, face);

    // Moving glint: brightest when the coin faces the viewer.
    DrawEllipseV((Vector2){f.x - rx * 0.38f, f.y - radius * 0.5f}, rx * 0.22f, radius * 0.1f,
                 Fade(WHITE, 0.4f * fabsf(squash)));
}
