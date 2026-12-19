#ifndef GS_VIEWS_H
#define GS_VIEWS_H
#pragma once
#include "app.h"

void fit_initial_window(void);

// Draws a complete UI frame, including raylib's BeginDrawing/EndDrawing.
void ui_render_frame(const App *app, const Layout *layout, f64 now);

// Height of a news article laid out `width` pixels wide; the reader's scroll
// range comes from it.
f32 news_article_height(const Assets *assets, const NewsItem *item, f32 width);
#endif
