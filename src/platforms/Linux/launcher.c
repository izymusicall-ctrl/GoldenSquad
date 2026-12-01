#include <raylib.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

static const Color background = {17, 19, 22, 255};
static const Color panel_color = {25, 28, 33, 255};
static const Color panel_border = {55, 59, 68, 255};
static const Color gold = {245, 191, 91, 255};
static const Color secondary_text = {190, 193, 200, 255};

static void size_window_to_monitor(void) {
  const int monitor = GetCurrentMonitor();
  const int monitor_width = GetMonitorWidth(monitor);
  const int monitor_height = GetMonitorHeight(monitor);
  if (monitor_width > 0 && monitor_height > 0) {
    const int width = monitor_width * 92 / 100;
    const int height = monitor_height * 90 / 100;
    const Vector2 origin = GetMonitorPosition(monitor);

    SetWindowSize(width, height);
    SetWindowPosition((int)origin.x + (monitor_width - width) / 2,
                      (int)origin.y + (monitor_height - height) / 2);
  }
  const int width = GetScreenWidth();
  const int height = GetScreenHeight();
  SetWindowMinSize(width < 640 ? width : 640, height < 360 ? height : 360);
  ClearWindowState(FLAG_WINDOW_HIDDEN);
}

static void draw_panel(Rectangle bounds, Color fill, Color border) {
  const float shorter_side =
      bounds.width < bounds.height ? bounds.width : bounds.height;
  const float roundness = 16.0f / shorter_side;
  DrawRectangleRounded(bounds, roundness, 8, fill);
  DrawRectangleRoundedLines(bounds, roundness, 8, border);
}

static void draw_progress(Font font, Rectangle track, float progress) {
  const float text_size = 17;
  const char *percentage = TextFormat("%d%%", (int)(progress * 100));
  const float percentage_width =
      MeasureTextEx(font, percentage, text_size, 0).x;

  DrawTextEx(font, "Launch coming soon", (Vector2){track.x, track.y - 26},
             text_size, 0, secondary_text);
  DrawTextEx(font, percentage,
             (Vector2){track.x + track.width - percentage_width, track.y - 26},
             text_size, 0, secondary_text);

  DrawRectangleRounded(track, 1.0f, 8, panel_border);
  if (progress > 0.0f) {
    track.width *= progress;
    DrawRectangleRounded(track, 1.0f, 8, gold);
  }
}

static void draw_launcher(Font font, int *build, float progress) {
  const float width = GetScreenWidth();
  const float height = GetScreenHeight();
  const bool wide = width >= 1080;
  const float margin = wide ? 36 : 20;
  const float gap = wide ? 24 : 16;
  const float sidebar_width = wide ? 292 : width * 0.30f;
  const float footer_height = 104;
  const Rectangle sidebar = {margin, margin, sidebar_width,
                             height - 2 * margin};
  const Rectangle banner = {sidebar.x + sidebar.width + gap, margin,
                            width - 2 * margin - sidebar.width - gap,
                            sidebar.height - footer_height - gap};
  const Rectangle actions = {banner.x, banner.y + banner.height + gap,
                             banner.width, footer_height};
  const float title_size = wide ? 80 : 52;
  const float title_x = banner.x + (wide ? 48 : 24);
  const float title_y = banner.y + (banner.height - title_size - 54) / 2;
  const float play_width = wide ? 160 : 106;
  const Rectangle play = {actions.x + actions.width - play_width - 20,
                          actions.y + 25, play_width, 54};
  const float progress_x = actions.x + 20;
  const Rectangle progress_track = {progress_x, actions.y + 61,
                                    play.x - progress_x - 18, 9};

  ClearBackground(background);

  draw_panel(sidebar, panel_color, panel_border);
  DrawTextEx(font, "Builds", (Vector2){sidebar.x + 20, sidebar.y + 22}, 24, 0,
             secondary_text);
  GuiToggleGroup(
      (Rectangle){sidebar.x + 16, sidebar.y + 66, sidebar.width - 32, 50},
      "Vanilla 1.21.1", build);

  draw_panel(banner, (Color){39, 32, 24, 255}, (Color){96, 73, 43, 255});
  DrawRectangleRec((Rectangle){title_x, title_y, 34, 4}, gold);
  DrawTextEx(font, "GoldenSquad", (Vector2){title_x, title_y + 20}, title_size,
             0, gold);
  DrawTextEx(font, "Minecraft server launcher",
             (Vector2){title_x, title_y + title_size + 29}, 22, 0,
             secondary_text);

  draw_panel(actions, panel_color, panel_border);
  draw_progress(font, progress_track, progress);
  GuiDisable();
  GuiButton(play, "Play");
  GuiEnable();
}

int main(void) {
  SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
  InitWindow(720, 400, "GoldenSquad");
  if (!IsWindowReady()) {
    return 1;
  }
  size_window_to_monitor();
  SetTargetFPS(60);

  const Font font = LoadFontEx(
      TextFormat("%s/Iosevka-Regular.ttf", GetApplicationDirectory()), 64, NULL,
      0);
  const bool custom_font = font.texture.id != GetFontDefault().texture.id;
  if (custom_font) {
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  }
  GuiSetFont(font);
  GuiSetStyle(DEFAULT, TEXT_SIZE, 20);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 0);
  GuiSetStyle(TOGGLE, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
  GuiSetStyle(TOGGLE, TEXT_PADDING, 13);
  GuiSetStyle(TOGGLE, BORDER_COLOR_PRESSED,
              ColorToInt((Color){119, 96, 60, 255}));
  GuiSetStyle(TOGGLE, BASE_COLOR_PRESSED, ColorToInt((Color){47, 39, 27, 255}));
  GuiSetStyle(TOGGLE, TEXT_COLOR_PRESSED, ColorToInt(gold));
  GuiSetStyle(BUTTON, BORDER_COLOR_DISABLED,
              ColorToInt((Color){119, 96, 60, 255}));
  GuiSetStyle(BUTTON, BASE_COLOR_DISABLED,
              ColorToInt((Color){47, 39, 27, 255}));
  GuiSetStyle(BUTTON, TEXT_COLOR_DISABLED,
              ColorToInt((Color){206, 174, 117, 255}));

  int build = 0;
  const float progress = 0.0f;

  while (!WindowShouldClose()) {
    BeginDrawing();
    draw_launcher(font, &build, progress);
    EndDrawing();
  }

  if (custom_font) {
    UnloadFont(font);
  }
  CloseWindow();
  return 0;
}
