#ifndef GS_APP_H
#define GS_APP_H
#include "assets.h"
#include "theme.h"
#include <stddef.h>
enum {
  NICK_LIMIT = 16,
  RAM_DEFAULT = 4096,
  RAM_MIN = 2048,
  RAM_MAX = 16384,
  RAM_STEP = 512
};
typedef struct {
  const char *name, *version, *id;
} Build;
typedef struct {
  const char *title, *category;
} NewsCard;
extern const Build builds[BUILD_COUNT];
extern const NewsCard news[NEWS_COUNT];
typedef enum { READY, PREPARING, PREPARED, NEED_NICK } LauncherState;
typedef enum {
  NONE,
  NICK,
  BUILD_FIRST,
  BUILD_LAST = BUILD_FIRST + BUILD_COUNT - 1,
  NEWS_FIRST,
  NEWS_LAST = NEWS_FIRST + NEWS_COUNT - 1,
  SETTINGS,
  PLAY,
  SLIDER,
  SAVE,
  CONTROL_COUNT
} Control;
typedef struct {
  float hover[CONTROL_COUNT], press, ram;
} Animation;
typedef struct {
  Assets assets;
  char nickname[NICK_LIMIT + 1];
  size_t selected;
  int ram, draft_ram;
  bool modal, editing, waiting;
  Control held;
  LauncherState state;
  float progress;
  double caret_epoch;
  Animation anim;
} App;
bool app_init(App *app);
void app_shutdown(App *app);
bool app_update(App *app, const Layout *layout, float dt);
#endif
