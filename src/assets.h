#ifndef GS_ASSETS_H
#define GS_ASSETS_H
#include "theme.h"
typedef struct {
  Font regular, bold;
  Texture2D canyon, icons[BUILD_COUNT];
} Assets;
void assets_load(Assets *assets);
void assets_unload(Assets *assets);
#endif
