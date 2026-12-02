#include "theme.h"
const Theme theme = {.margin = 16,
                     .gap = 12,
                     .pad = 18,
                     .small = 6,
                     .line = 1,
                     .accent = 3,
                     .radius = 10,
                     .titlebar = 36,
                     .sidebar = 238,
                     .footer = 86,
                     .input = 40,
                     .card = 58,
                     .news = 76,
                     .button = 42,
                     .play_width = 142,
                     .meta_width = 128,
                     .track = 8,
                     .thumb = 10,
                     .modal_width = 412,
                     .modal_height = 228,
                     .body = 17,
                     .caption = 13,
                     .heading = 22,
                     .display = 55,
                     .bg = {16, 17, 20, 255},
                     .panel = {26, 27, 31, 255},
                     .glass = {20, 21, 26, 211},
                     .edge = {66, 65, 67, 255},
                     .ink = {248, 244, 235, 255},
                     .muted = {187, 184, 179, 255},
                     .gold = {255, 208, 118, 255},
                     .amber = {214, 147, 51, 255},
                     .shadow = {0, 0, 0, 255},
                     .error = {255, 151, 130, 255}};
Layout layout_make(int width, int height) {
  const Theme *t = &theme;
  float w = (float)width, h = (float)height, m = t->margin, p = t->pad,
        g = t->gap;
  Layout l = {0};
  l.window = (Rectangle){0, 0, w, h};
  l.title = (Rectangle){m, 0, w - 2 * m, t->titlebar};
  float top = t->titlebar + g, s = t->sidebar, right = m + s + g,
        rw = w - m - right;
  l.side = (Rectangle){m, top, s, h - m - top};
  l.footer = (Rectangle){right, h - m - t->footer, rw, t->footer};
  l.hero = (Rectangle){right, top, rw, l.footer.y - g - top};
  l.nick = (Rectangle){m + p, top + p + t->heading, s - 2 * p, t->input};
  float y = l.nick.y + l.nick.height + p + t->heading + g;
  for (int i = 0; i < BUILD_COUNT; i++)
    l.builds[i] =
        (Rectangle){m + p, y + (float)i * (t->card + g), s - 2 * p, t->card};
  l.settings = (Rectangle){m + p, h - m - p - t->button, s - 2 * p, t->button};
  float nw = (rw - 2 * p - g) / 2;
  for (int i = 0; i < NEWS_COUNT; i++)
    l.news[i] =
        (Rectangle){right + p + (float)i * (nw + g),
                    l.hero.y + l.hero.height - p - t->news, nw, t->news};
  l.badge = (Rectangle){right + rw - p - t->meta_width, top + p, t->meta_width,
                        t->body + 2 * t->small};
  l.play = (Rectangle){w - m - p - t->play_width, l.footer.y + p, t->play_width,
                       t->footer - 2 * p};
  float px = right + p + t->meta_width;
  l.progress = (Rectangle){px, l.footer.y + t->footer - p - t->track,
                           l.play.x - g - px, t->track};
  l.modal = (Rectangle){(w - t->modal_width) / 2, (h - t->modal_height) / 2,
                        t->modal_width, t->modal_height};
  l.slider = (Rectangle){l.modal.x + p, l.modal.y + l.modal.height / 2,
                         l.modal.width - 2 * p, t->track};
  l.save = (Rectangle){l.modal.x + l.modal.width - p - t->play_width,
                       l.modal.y + l.modal.height - p - t->button,
                       t->play_width, t->button};
  return l;
}
