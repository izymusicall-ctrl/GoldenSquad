#include "theme.h"
#include <math.h>

const Theme theme = {
    .margin       = 28,
    .gap          = 12,
    .pad          = 18,
    .small        = 6,
    .line         = 1,
    .accent       = 3,
    .radius       = 13,
    .cut          = 12,
    .topbar       = 72,
    .dock         = 148,
    .input        = 40,
    .nick_width   = 196,
    .account_width = 120,
    .icon_button  = 40,
    .news         = 80,
    .news_width   = 268,
    .play_width   = 260,
    .row          = 20,
    .track        = 14,
    .thumb        = 9,
    .modal_width  = 500,
    .modal_height = 446,
    .account_window_width  = 460,
    .account_window_height = 500,
    .reader_width = 1020,
    .reader_list  = 300,
    .reader_item  = 68,
    .reader_line  = 27,
    .update_width = 600,
    .update_height = 500,
    .body         = 17,
    .caption      = 13,
    .heading      = 22,
    .display      = 68,
    .coin         = 60,
    .coin_speed   = 2.2f,
    .tracking     = 1.4f,
    .splash_min   = 1.8f,
    .splash_max   = 6,
    .splash_open  = 1.1f,
    .bg      = {11, 11, 13, 255},
    .panel   = {22, 21, 24, 255},
    .glass   = {17, 16, 19, 214},
    .edge    = {72, 66, 58, 255},
    .ink     = {247, 242, 232, 255},
    .muted   = {158, 151, 142, 255},
    .gold    = {255, 204, 102, 255},
    .amber   = {219, 137, 38, 255},
    .shadow  = {0, 0, 0, 255},
    .error   = {255, 138, 112, 255},
    .success = {122, 222, 146, 255},
};

// Everything is anchored to the edges of the window: the top bar to the top,
// the dock to the bottom and the hero text stacks upwards from the dock, so the
// canyon arch on the right stays visible at every window size.
Layout layout_make(s32 width, s32 height)
{
    const Theme *t = &theme;
    const f32 w = (f32)width, h = (f32)height, m = t->margin, p = t->pad, g = t->gap;
    Layout l = {0};

    l.window = (Rectangle){0, 0, w, h};

    l.topbar   = (Rectangle){m, 0, w - 2 * m, t->topbar};
    f32 bar_y  = (t->topbar - t->input) / 2;
    l.brand    = (Rectangle){m, bar_y, 280, t->input};
    l.settings = (Rectangle){w - m - t->icon_button, bar_y, t->icon_button, t->input};
    l.account  = (Rectangle){l.settings.x - g - t->account_width, bar_y, t->account_width, t->input};
    l.nick     = (Rectangle){l.account.x - t->small - t->nick_width, bar_y, t->nick_width, t->input};
    l.avatar   = (Rectangle){l.nick.x - t->small - t->input, bar_y, t->input, t->input};
    // The launcher's version and update state, beside the name, never under the account fields.
    const f32 status_x = l.brand.x + 192;
    l.brand_status = (Rectangle){status_x, bar_y, fmaxf(0, fminf(360, l.avatar.x - g - status_x)), t->input};

    l.dock = (Rectangle){m, h - m - t->dock, w - 2 * m, t->dock};
    f32 inner_y = l.dock.y + p + t->row + g;
    f32 inner_h = l.dock.y + l.dock.height - p - inner_y;

    // On narrow windows the build cards need the room more than the Play button.
    f32 play_w = fminf(t->play_width, 0.22f * w);
    l.status = (Rectangle){l.dock.x + l.dock.width - p - play_w, l.dock.y + p, play_w, t->row};
    l.play   = (Rectangle){l.status.x, inner_y, play_w, inner_h};

    f32 builds_x = l.dock.x + p;
    f32 builds_w = l.play.x - 2 * p - builds_x;
    f32 card_w   = (builds_w - (f32)(BUILD_COUNT - 1) * g) / BUILD_COUNT;
    l.builds_header = (Rectangle){builds_x, l.dock.y + p, builds_w, t->row};
    for (s32 i = 0; i < BUILD_COUNT; i++)
        l.builds[i] = (Rectangle){builds_x + (f32)i * (card_w + g), inner_y, card_w, inner_h};

    f32 y = l.dock.y - 2 * g - t->news;
    for (s32 i = 0; i < NEWS_COUNT; i++)
        l.news[i] = (Rectangle){m + (f32)i * (t->news_width + g), y, t->news_width, t->news};

    l.tagline = (Rectangle){m, y - 2 * g - t->heading, w / 2, t->heading};
    l.coin    = (Rectangle){m, l.tagline.y - t->display + (t->display - t->coin) / 2, t->coin, t->coin};
    l.title   = (Rectangle){m + t->coin + 1.5f * g, l.tagline.y - t->display, w / 2, t->display};
    l.badge   = (Rectangle){m, l.title.y - g - 2 * t->row, 168, 1.4f * t->row};

    // Settings window, top to bottom: title, memory, install folder, actions.
    const f32 mp = 2 * p;
    l.modal  = (Rectangle){(w - t->modal_width) / 2, (h - t->modal_height) / 2,
                           t->modal_width, t->modal_height};
    const f32 mx = l.modal.x + mp, mw = l.modal.width - 2 * mp;
    l.slider = (Rectangle){mx, l.modal.y + 146, mw, t->track};
    l.path   = (Rectangle){mx, l.modal.y + 238, mw, t->input};
    l.path_reset    = (Rectangle){mx + mw - 104, l.path.y + l.path.height + g, 104, 34};
    l.browse        = (Rectangle){l.path_reset.x - g - 118, l.path_reset.y, 118, 34};
    l.settings_hint = (Rectangle){mx, l.path_reset.y + l.path_reset.height + g, mw, t->row};
    l.save   = (Rectangle){l.modal.x + l.modal.width - mp - 150,
                           l.modal.y + l.modal.height - mp - t->input, 150, t->input};

    // Account window, top to bottom: title, the two tabs, nickname, password,
    // the password again (only when creating an account), hint, action.
    const f32 aw = t->account_window_width, ah = t->account_window_height;
    l.account_window = (Rectangle){(w - aw) / 2, (h - ah) / 2, aw, ah};
    const f32 ax = l.account_window.x + mp, aiw = aw - 2 * mp, ay = l.account_window.y;
    l.account_close = (Rectangle){l.account_window.x + aw - 24 - t->icon_button, ay + 24, t->icon_button,
                                  t->icon_button};
    l.account_login_tab    = (Rectangle){ax, ay + 104, (aiw - g) / 2, 36};
    l.account_register_tab = (Rectangle){ax + (aiw + g) / 2, ay + 104, (aiw - g) / 2, 36};
    l.account_nick     = (Rectangle){ax, ay + 184, aiw, t->input};
    l.account_password = (Rectangle){ax, ay + 258, aiw, t->input};
    l.account_repeat   = (Rectangle){ax, ay + 332, aiw, t->input};
    l.account_hint     = (Rectangle){ax, ay + 384, aiw, 2 * t->row};
    l.account_submit   = (Rectangle){ax + aiw - 210, ay + ah - mp - t->input, 210, t->input};

    // News reader: list of items on the left, the open item on the right.
    const f32 rw = fminf(t->reader_width, w - 2 * 40), rh = fminf(660, h - 2 * 40);
    l.reader       = (Rectangle){(w - rw) / 2, (h - rh) / 2, rw, rh};
    l.reader_close = (Rectangle){l.reader.x + rw - 24 - t->icon_button, l.reader.y + 24,
                                 t->icon_button, t->icon_button};
    l.reader_list  = (Rectangle){l.reader.x + 24, l.reader.y + 24 + t->icon_button + g,
                                 t->reader_list, rh - 48 - t->icon_button - g};
    const f32 bx = l.reader_list.x + l.reader_list.width + 40;
    l.reader_body  = (Rectangle){bx, l.reader.y + 30, l.reader_close.x - 24 - bx, rh - 54};
    // Update window: header, steps, current file with progress, release notes.
    const f32 uw = fminf(t->update_width, w - 80), uh = fminf(t->update_height, h - 60);
    l.update      = (Rectangle){(w - uw) / 2, (h - uh) / 2, uw, uh};
    const f32 ux = l.update.x + mp, uiw = uw - 2 * mp;
    l.update_coin = (Rectangle){ux, l.update.y + mp - 4, 52, 52};
    l.update_item = (Rectangle){ux, l.update.y + 158, uiw, 44};
    l.update_progress = (Rectangle){ux, l.update_item.y + l.update_item.height + g, uiw, t->track};
    l.update_skip  = (Rectangle){ux + uiw - 120, l.update.y + uh - mp - 38, 120, 38};
    l.update_retry = (Rectangle){l.update_skip.x - g - 130, l.update_skip.y, 130, 38};
    const f32 notes_y = l.update_progress.y + l.update_progress.height + 2 * p;
    l.update_notes = (Rectangle){ux, notes_y, uiw, l.update_skip.y - g - notes_y};

    // Splash: the curtain parts along the middle of the window, so the coin and
    // the title sit on its upper half and the loading bar on its lower half.
    const f32 seam = h / 2, sw = 380;
    l.splash_coin     = (Rectangle){w / 2 - 56, seam - 196, 112, 112};
    l.splash_title    = (Rectangle){0, seam - 70, w, 48};
    l.splash_tagline  = (Rectangle){0, seam + 26, w, 16};
    l.splash_progress = (Rectangle){(w - sw) / 2, seam + 64, sw, 8};
    l.splash_status   = (Rectangle){l.splash_progress.x, seam + 84, sw, 18};
    return l;
}

Rectangle reader_item_rect(const Layout *l, s32 index, f32 scroll)
{
    const f32 step = theme.reader_item + theme.small;
    return (Rectangle){l->reader_list.x, l->reader_list.y + (f32)index * step - scroll,
                       l->reader_list.width, theme.reader_item};
}

f32 reader_items_height(s32 count)
{
    return count > 0 ? (f32)count * (theme.reader_item + theme.small) - theme.small : 0;
}
