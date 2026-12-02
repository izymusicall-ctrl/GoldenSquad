#include <raylib.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifdef __linux__
#include "platforms/linux/linux.h"
#endif

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define MAX_NICK_LEN 16

typedef struct {
  const char *name;
  const char *version;
  const char *id;
} Build;

typedef enum {
  STATE_IDLE = 0,
  STATE_PREPARING,
  STATE_RUNNING,
  STATE_ERROR
} LauncherState;

typedef struct {
  Font font;
  Texture2D banner;
  bool has_custom_font;

  size_t selected_build;
  char username[MAX_NICK_LEN + 1];
  bool editing_username;

  LauncherState state;
  float progress;
  char status_text[128];
} App;

static const Build BUILDS[] = {
    {"Vanilla", "1.21.1", "vanilla-1.21.1"},
};

/* Палітра */
static const Color COL_BG = {17, 19, 22, 255};
static const Color COL_PANEL = {25, 28, 33, 255};
static const Color COL_BORDER = {55, 59, 68, 255};
static const Color COL_GOLD = {245, 191, 91, 255};
static const Color COL_AMBER_BORDER = {119, 96, 60, 255};
static const Color COL_AMBER_FILL = {47, 39, 27, 255};
static const Color COL_TEXT_DIM = {190, 193, 200, 255};

static void setup_window(void) {
  int mon = GetCurrentMonitor();
  Vector2 pos = GetMonitorPosition(mon);
  Rectangle area = {pos.x, pos.y, (float)GetMonitorWidth(mon),
                    (float)GetMonitorHeight(mon)};

#ifdef __linux__
  LinuxWorkArea wa;
  if (linux_get_work_area(&wa)) {
    Rectangle desktop = {(float)wa.x, (float)wa.y, (float)wa.width,
                         (float)wa.height};
    Rectangle hit = GetCollisionRec(area, desktop);
    if (hit.width > 0 && hit.height > 0) {
      area = hit;
    }
  }
#endif

  if (area.width > 0 && area.height > 0) {
    int w = (int)(area.width * 0.92f);
    int h = (int)(area.height * 0.90f);
    SetWindowSize(w, h);
    SetWindowPosition((int)(area.x + (area.width - w) * 0.5f),
                      (int)(area.y + (area.height - h) * 0.5f));
    SetWindowMinSize(w < 640 ? w : 640, h < 360 ? h : 360);
  }

  ClearWindowState(FLAG_WINDOW_HIDDEN);
}

static void init_ui_style(Font font) {
  GuiSetFont(font);
  GuiSetStyle(DEFAULT, TEXT_SIZE, 19);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 0);

  GuiSetStyle(TEXTBOX, BASE_COLOR_NORMAL, ColorToInt(COL_BG));
  GuiSetStyle(TEXTBOX, BASE_COLOR_FOCUSED, ColorToInt(COL_BG));
  GuiSetStyle(TEXTBOX, BORDER_COLOR_NORMAL, ColorToInt(COL_BORDER));
  GuiSetStyle(TEXTBOX, BORDER_COLOR_FOCUSED, ColorToInt(COL_GOLD));
  GuiSetStyle(TEXTBOX, TEXT_COLOR_NORMAL, ColorToInt(RAYWHITE));
  GuiSetStyle(TEXTBOX, TEXT_COLOR_FOCUSED, ColorToInt(RAYWHITE));

  GuiSetStyle(BUTTON, BASE_COLOR_NORMAL, ColorToInt(COL_AMBER_FILL));
  GuiSetStyle(BUTTON, BASE_COLOR_FOCUSED, ColorToInt((Color){64, 52, 35, 255}));
  GuiSetStyle(BUTTON, BASE_COLOR_PRESSED, ColorToInt(COL_GOLD));
  GuiSetStyle(BUTTON, BORDER_COLOR_NORMAL, ColorToInt(COL_AMBER_BORDER));
  GuiSetStyle(BUTTON, BORDER_COLOR_FOCUSED, ColorToInt(COL_GOLD));
  GuiSetStyle(BUTTON, TEXT_COLOR_NORMAL, ColorToInt(COL_GOLD));
  GuiSetStyle(BUTTON, TEXT_COLOR_FOCUSED, ColorToInt(RAYWHITE));
  GuiSetStyle(BUTTON, TEXT_COLOR_PRESSED, ColorToInt(COL_BG));

  GuiSetStyle(BUTTON, BORDER_COLOR_DISABLED, ColorToInt(COL_BORDER));
  GuiSetStyle(BUTTON, BASE_COLOR_DISABLED, ColorToInt(COL_PANEL));
  GuiSetStyle(BUTTON, TEXT_COLOR_DISABLED, ColorToInt(COL_TEXT_DIM));
}

static void draw_sidebar(App *app, Rectangle r) {
  DrawRectangleRec(r, COL_PANEL);
  DrawRectangleLinesEx(r, 1, COL_BORDER);

  DrawTextEx(app->font, "Versions", (Vector2){r.x + 18, r.y + 18}, 24, 0,
             RAYWHITE);
  DrawRectangleRec((Rectangle){r.x + 18, r.y + 54, r.width - 36, 1},
                   COL_BORDER);

  Vector2 mouse = GetMousePosition();
  for (size_t i = 0; i < ARRAY_LEN(BUILDS); i++) {
    Rectangle item = {r.x + 12, r.y + 68 + 74.0f * i, r.width - 24, 66};
    bool hovered = CheckCollisionPointRec(mouse, item);
    bool active = (i == app->selected_build);

    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        app->state == STATE_IDLE) {
      app->selected_build = i;
      active = true;
    }

    DrawRectangleRec(item, (active || hovered) ? COL_AMBER_FILL : COL_BG);
    DrawRectangleLinesEx(item, 1, active ? COL_AMBER_BORDER : COL_BORDER);

    if (active) {
      DrawRectangleRec((Rectangle){item.x, item.y, 3, item.height}, COL_GOLD);
    }

    DrawPoly((Vector2){item.x + 22, item.y + item.height * 0.5f}, 4, 8, 0,
             active ? COL_GOLD : COL_TEXT_DIM);

    DrawTextEx(app->font, BUILDS[i].name, (Vector2){item.x + 42, item.y + 11},
               21, 0, RAYWHITE);
    DrawTextEx(app->font, BUILDS[i].version,
               (Vector2){item.x + 42, item.y + 37}, 17, 0, COL_TEXT_DIM);
  }
}

static void draw_hero(App *app, Rectangle r) {
  DrawRectangleRec(r, COL_AMBER_FILL);

  if (IsTextureValid(app->banner)) {
    float sx = r.width / app->banner.width;
    float sy = r.height / app->banner.height;
    float scale = (sx > sy) ? sx : sy;

    float cw = r.width / scale;
    float ch = r.height / scale;
    Rectangle src = {(app->banner.width - cw) * 0.58f,
                     (app->banner.height - ch) * 0.50f, cw, ch};
    DrawTexturePro(app->banner, src, r, (Vector2){0, 0}, 0, WHITE);
  }

  float shade_h = r.height * 0.65f;
  DrawRectangleGradientV((int)r.x, (int)(r.y + r.height - shade_h),
                         (int)r.width, (int)shade_h, BLANK,
                         (Color){12, 13, 15, 246});
  DrawRectangleLinesEx(r, 1, COL_AMBER_BORDER);

  float pad = (r.width >= 800) ? 44.0f : 22.0f;
  float title_sz = (r.width >= 800) ? 84.0f : 54.0f;
  const char *title = "GoldenSquad";

  float title_w = MeasureTextEx(app->font, title, title_sz, 0).x;
  if (title_w > r.width - pad * 2) {
    title_sz *= (r.width - pad * 2) / title_w;
  }

  float x = r.x + pad;
  float y = r.y + r.height - pad - title_sz - 28;

  DrawRectangleRec((Rectangle){x, y - 12, 34, 3}, COL_GOLD);
  DrawTextEx(app->font, title, (Vector2){x, y}, title_sz, 0, COL_GOLD);
  DrawTextEx(app->font, "GoldenSquad Minecraft Server",
             (Vector2){x, y + title_sz + 6}, 20, 0, RAYWHITE);
}

static void start_launch(App *app) {
  if (app->username[0] == '\0') {
    app->state = STATE_ERROR;
    snprintf(app->status_text, sizeof(app->status_text),
             "Enter nickname first");
    return;
  }

  app->state = STATE_PREPARING;
  app->progress = 0.0f;
  snprintf(app->status_text, sizeof(app->status_text), "Preparing %s...",
           BUILDS[app->selected_build].name);
}

static void draw_footer(App *app, Rectangle r) {
  DrawRectangleRec(r, COL_PANEL);
  DrawRectangleLinesEx(r, 1, COL_BORDER);

  float pad = 16.0f;
  float btn_w = (r.width >= 680) ? 150.0f : 110.0f;
  float nick_w = (r.width >= 680) ? 190.0f : 140.0f;

  Rectangle nick_box = {r.x + pad, r.y + 24, nick_w, r.height - 48};
  Rectangle play_btn = {r.x + r.width - pad - btn_w, r.y + 18, btn_w,
                        r.height - 36};

  float bar_x = nick_box.x + nick_box.width + pad;
  float bar_w = play_btn.x - bar_x - pad;
  Rectangle track = {bar_x, r.y + 54, bar_w, 8};

  DrawTextEx(app->font, "Nickname", (Vector2){nick_box.x, r.y + 6}, 15, 0,
             COL_TEXT_DIM);

  bool busy = (app->state == STATE_PREPARING || app->state == STATE_RUNNING);
  if (busy)
    GuiDisable();

  if (GuiTextBox(nick_box, app->username, sizeof(app->username),
                 app->editing_username)) {
    app->editing_username = !app->editing_username;
  }

  Color status_col =
      (app->state == STATE_ERROR) ? (Color){235, 95, 95, 255} : COL_TEXT_DIM;
  DrawTextEx(app->font, app->status_text, (Vector2){track.x, track.y - 24}, 17,
             0, status_col);

  const char *pct = TextFormat("%d%%", (int)(app->progress * 100.0f));
  float pct_w = MeasureTextEx(app->font, pct, 17, 0).x;
  DrawTextEx(app->font, pct,
             (Vector2){track.x + track.width - pct_w, track.y - 24}, 17, 0,
             COL_TEXT_DIM);

  DrawRectangleRounded(track, 1.0f, 8, COL_BORDER);
  if (app->progress > 0.0f) {
    Rectangle fill = {track.x, track.y, track.width * app->progress,
                      track.height};
    DrawRectangleRounded(fill, 1.0f, 8, COL_GOLD);
  }

  const char *btn_label = (app->state == STATE_RUNNING) ? "Running" : "Play";
  if (GuiButton(play_btn, GuiIconText(ICON_PLAYER_PLAY, btn_label))) {
    start_launch(app);
  }

  if (busy)
    GuiEnable();
}

static void draw_frame(App *app) {
  float w = (float)GetScreenWidth();
  float h = (float)GetScreenHeight();
  bool wide = (w >= 1080.0f);

  float margin = wide ? 26.0f : 12.0f;
  float gap = wide ? 18.0f : 12.0f;
  float side_w = wide ? 260.0f : w * 0.27f;
  float foot_h = 88.0f;

  Rectangle sidebar = {margin, margin, side_w, h - margin * 2};
  Rectangle hero = {sidebar.x + sidebar.width + gap, margin,
                    w - margin * 2 - sidebar.width - gap,
                    sidebar.height - foot_h - gap};
  Rectangle footer = {hero.x, hero.y + hero.height + gap, hero.width, foot_h};

  ClearBackground(COL_BG);
  draw_sidebar(app, sidebar);
  draw_hero(app, hero);
  draw_footer(app, footer);
}

int main(void) {
  SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
  InitWindow(720, 400, "GoldenSquad");
  if (!IsWindowReady()) {
    return 1;
  }

  setup_window();
  SetTargetFPS(60);

  const char *dir = GetApplicationDirectory();
  App app = {.username = "Player",
             .state = STATE_IDLE,
             .status_text = "Ready to launch"};

  app.font = LoadFontEx(TextFormat("%s/Iosevka-Regular.ttf", dir), 64, NULL, 0);
  app.has_custom_font = (app.font.texture.id != GetFontDefault().texture.id);
  if (app.has_custom_font) {
    SetTextureFilter(app.font.texture, TEXTURE_FILTER_BILINEAR);
  }
  init_ui_style(app.font);

  app.banner = LoadTexture(TextFormat("%s/canyon.png", dir));
  if (IsTextureValid(app.banner)) {
    SetTextureFilter(app.banner, TEXTURE_FILTER_BILINEAR);
  }

  while (!WindowShouldClose()) {
    BeginDrawing();
    draw_frame(&app);
    EndDrawing();
  }

  if (IsTextureValid(app.banner)) {
    UnloadTexture(app.banner);
  }
  if (app.has_custom_font) {
    UnloadFont(app.font);
  }
  CloseWindow();
  return 0;
}
