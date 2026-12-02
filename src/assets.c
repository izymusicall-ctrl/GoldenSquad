#include "assets.h"
#include "theme.h"
#include <stdio.h>
#include <string.h>

enum { ASSET_PATH_CAPACITY = 4096 };

static bool resolve(char *out, size_t cap, const char *relative) {
  const char *exe = GetApplicationDirectory();
  const char *roots[] = {exe, ".", exe};
  const char *folders[] = {"assets/", "assets/", ""};
  const char *base = strrchr(relative, '/');
  for (size_t i = 0; i < sizeof roots / sizeof roots[0]; i++) {
    const char *names[] = {relative, base ? base + 1 : relative};
    for (size_t j = 0; j < sizeof names / sizeof names[0]; j++) {
      int n = snprintf(out, cap, "%s/%s%s", roots[i], folders[i], names[j]);
      if (n >= 0 && (size_t)n < cap && FileExists(out))
        return true;
    }
  }
  return false;
}
static Font load_font(const char *file) {
  char path[ASSET_PATH_CAPACITY];
  if (resolve(path, sizeof path, file)) {
    Font f = LoadFontEx(path, FONT_ATLAS, NULL, 0);
    if (IsFontValid(f) && f.texture.id != GetFontDefault().texture.id) {
      SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
      return f;
    }
  }
  return GetFontDefault();
}
static Texture2D load_image(const char *file) {
  char path[ASSET_PATH_CAPACITY];
  Texture2D t = {0};
  if (resolve(path, sizeof path, file)) {
    t = LoadTexture(path);
    if (IsTextureValid(t))
      SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
  }
  return t;
}
void assets_load(Assets *a) {
  const char *icons[BUILD_COUNT] = {"images/vanilla.png", "images/rpg.png",
                                    "images/tech.png"};
  a->regular = load_font("fonts/Inter-Regular.ttf");
  a->bold = load_font("fonts/Inter-Bold.ttf");
  a->canyon = load_image("images/canyon.png");
  for (size_t i = 0; i < BUILD_COUNT; i++)
    a->icons[i] = load_image(icons[i]);
}
void assets_unload(Assets *a) {
  if (IsTextureValid(a->canyon))
    UnloadTexture(a->canyon);
  for (size_t i = 0; i < BUILD_COUNT; i++)
    if (IsTextureValid(a->icons[i]))
      UnloadTexture(a->icons[i]);
  unsigned int fallback = GetFontDefault().texture.id;
  if (a->regular.texture.id && a->regular.texture.id != fallback)
    UnloadFont(a->regular);
  if (a->bold.texture.id && a->bold.texture.id != fallback)
    UnloadFont(a->bold);
  *a = (Assets){0};
}
