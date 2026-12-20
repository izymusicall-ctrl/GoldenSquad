#ifndef GS_WIDGETS_H
#define GS_WIDGETS_H
#include "ui.h"

typedef enum
{
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT,
} Align;

// Text is shrunk to fit `area` and vertically centered in it.
void label(Font font, const char *text, Rectangle area, f32 size, f32 spacing, Color ink, Align align);

// Left-aligned text broken between words onto as many lines as `area` is
// tall; what is left over is shrunk into the last one.
void label_lines(Font font, const char *text, Rectangle area, f32 size, f32 line_height, Color ink);
// How many lines label_lines() needs for `text` in an area `width` wide.
usize text_lines(Font font, const char *text, f32 size, f32 width);
// Uppercase, letter-spaced caption.
void eyebrow(const Assets *assets, const char *text, Rectangle area, Color ink, Align align);

// The launcher's signature shape: a rectangle with its top-left and
// bottom-right corners cut off at 45 degrees.
void blade(Rectangle r, f32 cut, Color top, Color bottom);
void blade_outline(Rectangle r, f32 cut, f32 thickness, Color color);
void blade_glow(Rectangle r, f32 cut, Color color, f32 strength);

void pill(Rectangle r, Color fill, Color border);

// A negative `progress` while `busy` means its length is unknown: a spinner.
void play_button(const Assets *assets, Rectangle r, const char *title, const char *subtitle, f32 progress,
                 f32 hover, f32 press, bool busy, f64 now);
void action_button(const Assets *assets, Rectangle r, const char *text, f32 hover);
void ghost_button(const Assets *assets, Rectangle r, const char *text, f32 hover, bool enabled);
void icon_button(Rectangle r, f32 hover);
void close_button(Rectangle r, f32 hover);

void build_card(const Assets *assets, Rectangle r, const Build *build, Texture2D icon, bool active, f32 hover);
void news_card(const Assets *assets, Rectangle r, const NewsItem *item, f32 hover);
void reader_item(const Assets *assets, Rectangle r, const NewsItem *item, bool active, f32 hover, f32 alpha);

// Shows `placeholder` while empty and not being edited; a `secret` shows as bullets.
void text_field(const Assets *assets, Rectangle r, const char *placeholder, const char *text, bool secret,
                bool editing, bool caret, f32 hover);
void path_field(const Assets *assets, Rectangle r, const char *path, bool editing, bool caret, f32 hover);
void tab_button(const Assets *assets, Rectangle r, const char *text, bool active, f32 hover);
void account_badge(const Assets *assets, Rectangle r, const char *name, bool signed_in, f32 hover);
void identicon(Rectangle r, const char *seed, f32 hover);

void block_slider(Rectangle r, s32 steps, f32 value, f32 hover);
// Progress in lit blocks; `indeterminate` sweeps a lit run instead.
void block_progress(Rectangle r, f32 value, f64 now, bool indeterminate);

// The GoldenSquad coin with an engraved G. `angle` spins it around its
// vertical axis; 0 faces the viewer.
void coin(Font font, Vector2 center, f32 radius, f32 angle);
#endif
