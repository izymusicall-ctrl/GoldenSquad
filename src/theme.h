#ifndef GS_THEME_H
#define GS_THEME_H
#include <raylib.h>
enum {
  BUILD_COUNT = 3,
  NEWS_COUNT = 2,
  WINDOW_W = 1140,
  WINDOW_H = 660,
  MIN_W = 960,
  MIN_H = 560,
  FONT_ATLAS = 64,
  FPS = 60,
  CURVE_SEGMENTS = 10
};
/* All layout dimensions are logical pixels. */
typedef struct {
  float margin, gap, pad, small, line, accent, radius, titlebar, sidebar,
      footer, input, card, news, button, play_width, meta_width, track, thumb,
      modal_width, modal_height, body, caption, heading, display;
  Color bg, panel, glass, edge, ink, muted, gold, amber, shadow, error;
} Theme;
extern const Theme theme;
typedef struct {
  Rectangle window, title, side, hero, footer, nick, builds[BUILD_COUNT],
      news[NEWS_COUNT], badge, settings, play, progress, modal, slider, save;
} Layout;
Layout layout_make(int width, int height);
#endif
