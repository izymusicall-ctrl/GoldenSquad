#ifndef GS_VIEWS_H
#define GS_VIEWS_H
#pragma once
#include "ui.h"

void render(const Ui *ui, const App *app, const Layout *layout, f64 now);

// Height of a news article laid out `width` pixels wide; the reader's scroll
// range comes from it.
f32 news_article_height(const Assets *assets, const NewsItem *item, f32 width);
#endif
