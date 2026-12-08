#ifndef GS_THEME_H
#define GS_THEME_H

#pragma once

#include "app.h"

Layout layout_make(s32 width, s32 height);

// Rows of the news reader's list scroll, so they are placed on demand.
Rectangle reader_item_rect(const Layout *layout, s32 index, f32 scroll);
f32 reader_items_height(s32 count);
#endif
