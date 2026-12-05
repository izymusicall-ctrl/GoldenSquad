#include "app.h"
#include "ui/views.h"
#include <math.h>
#ifdef __linux__
#include "platforms/linux/linux.h"
#endif

static void fit_initial_window(void)
{
  const int monitor = GetCurrentMonitor();
  const Vector2 origin = GetMonitorPosition(monitor);
  Rectangle area = {origin.x, origin.y, (float)GetMonitorWidth(monitor),
                    (float)GetMonitorHeight(monitor)};
#ifdef __linux__
  LinuxWorkArea desktop;
  if (linux_get_work_area(&desktop))
  {
    Rectangle usable = GetCollisionRec(
        area, (Rectangle){(float)desktop.x, (float)desktop.y,
                          (float)desktop.width, (float)desktop.height});
    if (usable.width > 0 && usable.height > 0)
      area = usable;
  }
#endif
  if (area.width > 0 && area.height > 0)
  {
    int width = (int)fmaxf(MIN_W, fminf(WINDOW_W, area.width));
    int height = (int)fmaxf(MIN_H, fminf(WINDOW_H, area.height));
    SetWindowSize(width, height);
    SetWindowPosition(
        (int)(area.x + fmaxf(0, area.width - (float)width) / 2),
        (int)(area.y + fmaxf(0, area.height - (float)height) / 2));
  }
  SetWindowMinSize(MIN_W, MIN_H);
  ClearWindowState(FLAG_WINDOW_HIDDEN);
}

bool app_init(App *a)
{
  *a = (App){
      .nickname = "GoldenPlayer", .ram = RAM_DEFAULT, .draft_ram = RAM_DEFAULT};
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE |
                 FLAG_WINDOW_HIDDEN);
  InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");
  if (!IsWindowReady())
    return false;
  fit_initial_window();
  SetExitKey(KEY_NULL);
  SetTargetFPS(FPS);
  assets_load(&a->assets);
  return true;
}
void app_shutdown(App *a)
{
  DisableEventWaiting();
  assets_unload(&a->assets);
  CloseWindow();
}
int main(void)
{
  App a;
  if (!app_init(&a))
    return 1;
  while (!WindowShouldClose())
  {
    Layout l = layout_make(GetScreenWidth(), GetScreenHeight());
    bool active = app_update(&a, &l, fminf(GetFrameTime(), 0.05f));
    const bool should_wait = !active;
    if (a.waiting != should_wait)
    {
      if (active)
        DisableEventWaiting();
      else
        EnableEventWaiting();
      a.waiting = should_wait;
    }
    BeginDrawing();
    render(&a, &l, GetTime());
    EndDrawing();
  }
  app_shutdown(&a);
  return 0;
}
