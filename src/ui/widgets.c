#include "widgets.h"
#include <math.h>
#include <rlgl.h>
static float rounding(Rectangle r, float radius)
{
    return fminf(1, 2 * radius / fminf(r.width, r.height));
}
void panel(Rectangle r, Color fill, Color border, float radius)
{
    float curve = rounding(r, radius);
    DrawRectangleRounded(r, curve, CURVE_SEGMENTS, fill);
    DrawRectangleRoundedLinesEx(r, curve, CURVE_SEGMENTS, theme.line, border);
}
void label(Font f, const char *text, Rectangle r, float size, Color color,
           bool center)
{
    float width = MeasureTextEx(f, text, size, 0).x;
    if (width > r.width && width > 0)
    {
        size *= r.width / width;
        width = r.width;
    }
    DrawTextEx(f, text,
               (Vector2){r.x + (center ? (r.width - width) / 2 : 0),
                         r.y + (r.height - size) / 2},
               size, 0, color);
}
static Rectangle inset(Rectangle r, float d)
{
    return (Rectangle){r.x + d, r.y + d, r.width - 2 * d, r.height - 2 * d};
}
// TODO: ask izida why this is here
// static Color blend(Color a, Color b, float amount)
// {
//     return ColorLerp(a, b, amount);
// }


static Vector2 edge_point(Rectangle r, float rad, int index)
{
    const int per = CURVE_SEGMENTS + 1;
    int corner = (index / per) % 4;
    float angle =
        ((float)corner + (float)(index % per) / (float)CURVE_SEGMENTS) * PI / 2;
    float cx = corner == 0 || corner == 3 ? r.x + r.width - rad : r.x + rad;
    float cy = corner < 2 ? r.y + r.height - rad : r.y + rad;
    return (Vector2){cx + rad * cosf(angle), cy + rad * sinf(angle)};
}
static void vertex(Vector2 p, Rectangle r, Color top, Color bottom)
{
    Color c = ColorLerp(top, bottom, (p.y - r.y) / r.height);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex2f(p.x, p.y);
}
static void gradient(Rectangle r, float rad, Color top, Color bottom)
{
    const int points = 4 * (CURVE_SEGMENTS + 1);
    Vector2 center = {r.x + r.width / 2, r.y + r.height / 2};
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < points; i++)
    {
        vertex(center, r, top, bottom);
        vertex(edge_point(r, rad, (i + 1) % points), r, top, bottom);
        vertex(edge_point(r, rad, i), r, top, bottom);
    }
    rlEnd();
}
void button(Font font, Rectangle r, const char *text, float hover, float press,
            bool primary)
{
    r.y += press * theme.accent;
    if (primary)
    {
        for (int layer = 3; layer > 0; layer--)
        {
            float spread = (float)layer * theme.line * 2;
            Rectangle glow = inset(r, -spread);
            DrawRectangleRounded(glow, rounding(glow, theme.radius + spread),
                                 CURVE_SEGMENTS,
                                 Fade(theme.amber, 0.035f + 0.035f * hover));
        }
        gradient(r, theme.radius, ColorLerp(theme.gold, WHITE, hover * 0.32f),
                 ColorLerp(theme.amber, theme.gold, hover * 0.4f));
    }
    else
        panel(r, ColorLerp(theme.panel, theme.edge, hover * 0.55f),
              ColorLerp(theme.edge, theme.gold, hover), theme.radius);
    label(font, text, inset(r, theme.small), theme.body,
          primary ? theme.bg : theme.ink, true);
}
static void accent(Rectangle r)
{
    DrawRectangleRounded(r, 1, CURVE_SEGMENTS, theme.gold);
}


void build_card(const Assets *a, Rectangle r, const Build *b, Texture2D icon,
                bool active, float hover)
{
    Color base = ColorLerp(theme.glass, theme.amber, active ? 0.14f : hover * 0.07f);
    panel(r, base,
          ColorLerp(theme.edge, theme.gold, active ? 0.62f + 0.38f * hover : hover),
          theme.radius);
    if (active)
        accent((Rectangle){r.x, r.y + theme.small, theme.accent,
                           r.height - 2 * theme.small});
    float side = theme.heading;
    Rectangle box = {r.x + theme.gap, r.y + (r.height - side) / 2, side, side};
    if (IsTextureValid(icon))
        DrawTexturePro(icon,
                       (Rectangle){0, 0, (float)icon.width, (float)icon.height},
                       box, (Vector2){0}, 0, WHITE);
    else
    {
        Vector2 c = {box.x + side / 2, box.y + side / 2};
        DrawPoly(c, 6, side / 2, 30, active ? theme.gold : theme.muted);
        DrawLineV(c, (Vector2){c.x, c.y + side / 2}, theme.panel);
        DrawLineV(c, (Vector2){box.x, box.y + side / 4}, theme.panel);
        DrawLineV(c, (Vector2){box.x + side, box.y + side / 4}, theme.panel);
    }
    float x = box.x + side + theme.gap;
    Rectangle row = {x, r.y + theme.small, r.x + r.width - x - theme.small,
                     r.height / 2 - theme.small};
    label(a->bold, b->name, row, theme.body, theme.ink, false);
    row.y += row.height;
    label(a->regular, b->version, row, theme.caption, theme.muted, false);
}
void news_card(const Assets *a, Rectangle r, const NewsCard *card,
               float hover)
{
    Rectangle shadow = r;
    shadow.y += theme.accent;
    DrawRectangleRounded(shadow, rounding(r, theme.radius), CURVE_SEGMENTS,
                         Fade(theme.shadow, 0.36f));
    panel(r, theme.glass, ColorLerp(theme.edge, theme.gold, hover * 0.7f),
          theme.radius);
    Rectangle inner = inset(r, theme.line);
    DrawRectangleRounded(inner, rounding(inner, theme.radius), CURVE_SEGMENTS,
                         Fade(WHITE, 0.045f));
    accent((Rectangle){r.x + theme.gap, r.y + theme.gap, theme.accent,
                       r.height - 2 * theme.gap});
    Rectangle row = {r.x + theme.pad + theme.small, r.y + theme.gap,
                     r.width - 2 * theme.pad, r.height / 2 - theme.small};
    label(a->bold, card->title, row, theme.body, theme.ink, false);
    row.y += row.height;
    label(a->regular, card->category, row, theme.caption, theme.gold, false);
}
void text_input(const App *a, Rectangle r, bool caret)
{
    panel(r, theme.bg, ColorLerp(theme.edge, theme.gold, a->anim.hover[NICK]),
          theme.radius);
    Rectangle box = inset(r, theme.gap);
    label(a->assets.regular, a->nickname, box, theme.body, theme.ink, false);
    if (caret)
    {
        float width =
            MeasureTextEx(a->assets.regular, a->nickname, theme.body, 0).x;
        DrawRectangleRec((Rectangle){box.x + fminf(width, box.width) + theme.line,
                                     r.y + (r.height - theme.body) / 2, theme.line,
                                     theme.body},
                         theme.gold);
    }
}
void progress_bar(Rectangle r, float value)
{
    DrawRectangleRounded(r, 1, CURVE_SEGMENTS, theme.edge);
    if (value > 0)
    {
        r.width *= fminf(value, 1);
        DrawRectangleRounded(r, 1, CURVE_SEGMENTS, theme.gold);
    }
}
void slider(Rectangle r, float value, float hover)
{
    progress_bar(r, value);
    Vector2 p = {r.x + r.width * value, r.y + r.height / 2};
    DrawCircleV(p, theme.thumb + theme.line, ColorLerp(theme.ink, WHITE, hover));
    DrawCircleV(p, theme.thumb,
                ColorLerp(theme.amber, theme.gold, 0.6f + 0.4f * hover));
}
void badge(Font f, Rectangle r, const char *text)
{
    panel(r, theme.glass, theme.edge, r.height / 2);
    label(f, text, r, theme.caption, theme.gold, true);
}
