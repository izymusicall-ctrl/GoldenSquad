#include <raylib.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

#ifdef __linux__
#include "platforms/Linux/linuxos.h"
#endif

typedef struct {
  const char *name;
  const char *version;
} Build;

static const Build builds[] = {{"Vanilla", "1.21.1"}};
static const Color background = {17, 19, 22, 255};
static const Color panel_color = {25, 28, 33, 255};
static const Color panel_border = {55, 59, 68, 255};
static const Color gold = {245, 191, 91, 255};
static const Color amber_border = {119, 96, 60, 255};
static const Color amber_fill = {47, 39, 27, 255};
static const Color secondary_text = {190, 193, 200, 255};

static void show_startup_window(void) {
  const int monitor = GetCurrentMonitor();
  const Vector2 origin = GetMonitorPosition(monitor);
  Rectangle available = {origin.x, origin.y, GetMonitorWidth(monitor),
                         GetMonitorHeight(monitor)};

#ifdef __linux__
  LinuxWorkArea work_area;
  if (linux_get_work_area(&work_area)) {
    const Rectangle desktop = {work_area.x, work_area.y, work_area.width,
                               work_area.height};
    const Rectangle intersection = GetCollisionRec(available, desktop);
    if (intersection.width > 0 && intersection.height > 0) {
      available = intersection;
    }
  }
#endif

  int width = GetScreenWidth();
  int height = GetScreenHeight();
  if (available.width > 0 && available.height > 0) {
    width = (int)(available.width * 92) / 100;
    height = (int)(available.height * 90) / 100;
    SetWindowSize(width, height);
    SetWindowPosition((int)(available.x + (available.width - width) / 2),
                      (int)(available.y + (available.height - height) / 2));
  }
  SetWindowMinSize(width < 640 ? width : 640, height < 360 ? height : 360);
  ClearWindowState(FLAG_WINDOW_HIDDEN);
}

static const char *asset_path(const char *filename) {
  return TextFormat("%s/%s", GetApplicationDirectory(), filename);
}

static void draw_builds(Font font, Rectangle bounds, size_t *selected) {
  DrawRectangleRec(bounds, panel_color);
  DrawRectangleLinesEx(bounds, 1, panel_border);
  DrawTextEx(font, "Builds", (Vector2){bounds.x + 19, bounds.y + 20}, 24, 0,
             RAYWHITE);
  DrawRectangleRec(
      (Rectangle){bounds.x + 19, bounds.y + 57, bounds.width - 38, 1},
      panel_border);

  for (size_t i = 0; i < sizeof builds / sizeof builds[0]; i++) {
    const Rectangle item = {bounds.x + 12, bounds.y + 70 + 74 * i,
                            bounds.width - 24, 66};
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), item);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      *selected = i;
    }

    const bool active = i == *selected;
    const Color fill = (active || hovered) ? amber_fill : background;
    DrawRectangleRec(item, fill);
    DrawRectangleLinesEx(item, 1, active ? amber_border : panel_border);
    if (active) {
      DrawRectangleRec((Rectangle){item.x, item.y, 3, item.height}, gold);
    }

    const Vector2 icon = {item.x + 23, item.y + item.height / 2};
    DrawPoly(icon, 4, 8, 0, active ? gold : secondary_text);
    DrawTextEx(font, builds[i].name, (Vector2){item.x + 43, item.y + 11}, 21, 0,
               RAYWHITE);
    DrawTextEx(font, builds[i].version, (Vector2){item.x + 43, item.y + 37}, 17,
               0, secondary_text);
  }
}

static void draw_hero(Font font, Texture2D artwork, Rectangle bounds) {
  DrawRectangleRec(bounds, amber_fill);
  if (IsTextureValid(artwork)) {
    const float scale_x = bounds.width / artwork.width;
    const float scale_y = bounds.height / artwork.height;
    const float scale = scale_x > scale_y ? scale_x : scale_y;
    const float width = bounds.width / scale;
    const float height = bounds.height / scale;
    const Rectangle crop = {(artwork.width - width) * 0.58f,
                            (artwork.height - height) * 0.5f, width, height};
    DrawTexturePro(artwork, crop, bounds, (Vector2){0, 0}, 0, WHITE);
  }

  const float shade_height = bounds.height * 0.65f;
  DrawRectangleGradientV(
      (int)bounds.x, (int)(bounds.y + bounds.height - shade_height),
      (int)bounds.width, (int)shade_height, BLANK, (Color){12, 13, 15, 246});
  DrawRectangleLinesEx(bounds, 1, amber_border);

  const char *title = "GoldenSquad";
  const float inset = bounds.width >= 800 ? 46 : 22;
  float title_size = bounds.width >= 800 ? 88 : 57;
  const float available = bounds.width - 2 * inset;
  const float title_width = MeasureTextEx(font, title, title_size, 0).x;
  if (title_width > available) {
    title_size *= available / title_width;
  }
  const float x = bounds.x + inset;
  const float y = bounds.y + bounds.height - inset - title_size - 28;
  DrawRectangleRec((Rectangle){x, y - 13, 34, 3}, gold);
  DrawTextEx(font, title, (Vector2){x, y}, title_size, 0, gold);
  DrawTextEx(font, "Minecraft server launcher",
             (Vector2){x, y + title_size + 5}, 21, 0, RAYWHITE);
}

static void draw_launch_controls(Font font, Rectangle bounds, float progress) {
  DrawRectangleRec(bounds, panel_color);
  DrawRectangleLinesEx(bounds, 1, panel_border);

  const float inset = 18;
  const float button_width = bounds.width >= 620 ? 160 : 106;
  const Rectangle play = {bounds.x + bounds.width - inset - button_width,
                          bounds.y + 17, button_width, bounds.height - 34};
  const Rectangle track = {bounds.x + inset, bounds.y + 54,
                           play.x - bounds.x - 2 * inset, 8};
  const char *percentage = TextFormat("%d%%", (int)(progress * 100));
  const float percentage_width = MeasureTextEx(font, percentage, 17, 0).x;

  DrawTextEx(font, "Launch coming soon", (Vector2){track.x, track.y - 25}, 17,
             0, secondary_text);
  DrawTextEx(font, percentage,
             (Vector2){track.x + track.width - percentage_width, track.y - 25},
             17, 0, secondary_text);

  DrawRectangleRounded(track, 1.0f, 8, panel_border);
  if (progress > 0.0f) {
    const Rectangle fill = {track.x, track.y, track.width * progress,
                            track.height};
    DrawRectangleRounded(fill, 1.0f, 8, gold);
  }

  GuiDisable();
  GuiButton(play, GuiIconText(ICON_PLAYER_PLAY, "Play"));
  GuiEnable();
}

static void draw_launcher(Font font, Texture2D artwork, size_t *selected,
                          float progress) {
  const float width = GetScreenWidth();
  const float height = GetScreenHeight();
  const bool wide = width >= 1080;
  const float margin = wide ? 28 : 13;
  const float gap = wide ? 20 : 12;
  const float sidebar_width = wide ? 262 : width * 0.27f;
  const float footer_height = 88;
  const Rectangle sidebar = {margin, margin, sidebar_width,
                             height - 2 * margin};
  const Rectangle hero = {sidebar.x + sidebar.width + gap, margin,
                          width - 2 * margin - sidebar.width - gap,
                          sidebar.height - footer_height - gap};
  const Rectangle controls = {hero.x, hero.y + hero.height + gap, hero.width,
                              footer_height};

  ClearBackground(background);
  draw_builds(font, sidebar, selected);
  draw_hero(font, artwork, hero);
  draw_launch_controls(font, controls, progress);
}

int main(void) {
  SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
  InitWindow(720, 400, "GoldenSquad");
  if (!IsWindowReady()) {
    return 1;
  }
  show_startup_window();
  SetTargetFPS(60);

  const Font font = LoadFontEx(asset_path("Iosevka-Regular.ttf"), 64, NULL, 0);
  const bool custom_font = font.texture.id != GetFontDefault().texture.id;
  if (custom_font) {
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  }
  GuiSetFont(font);
  GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 0);
  GuiSetStyle(BUTTON, BORDER_COLOR_DISABLED, ColorToInt(amber_border));
  GuiSetStyle(BUTTON, BASE_COLOR_DISABLED, ColorToInt(amber_fill));
  GuiSetStyle(BUTTON, TEXT_COLOR_DISABLED,
              ColorToInt((Color){206, 174, 117, 255}));

  const Texture2D artwork = LoadTexture(asset_path("canyon.png"));
  if (IsTextureValid(artwork)) {
    SetTextureFilter(artwork, TEXTURE_FILTER_BILINEAR);
  }

  size_t selected = 0;
  const float progress = 0.0f;
  while (!WindowShouldClose()) {
    BeginDrawing();
    draw_launcher(font, artwork, &selected, progress);
    EndDrawing();
  }

  if (IsTextureValid(artwork)) {
    UnloadTexture(artwork);
  }
  if (custom_font) {
    UnloadFont(font);
  }
  CloseWindow();
  return 0;
}
