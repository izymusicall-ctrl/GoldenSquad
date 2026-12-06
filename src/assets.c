#include "assets.h"
#include "theme.h"
#include <stdio.h>
#include <string.h>
#define FDS_PROFILE_ENABLE
#include "fds_profile.h"

// For release build i want to use baked assets into executable because of this i dont need resolve function anymore

// static bool resolve(char *out, size_t cap, const char *relative)
// {
//     FDS_ASSERT((out && cap > 0 && relative), "Invalid arguments to resolve()");
//     const char *exe = GetApplicationDirectory();
//     const char *roots[] = {exe, ".", exe};
//     const char *folders[] = {"assets/", "assets/", ""};
//     fds_log(FINFO, "%s", relative);
//     const char *base = strrchr(relative, '/');
//     for (size_t i = 0; i < array_len(roots); i++)
//     {
//         const char *names[] = {relative, base ? base + 1 : relative};
//         for (size_t j = 0; j < array_len(names); j++)
//         {
//             int n = snprintf(out, cap, "%s/%s%s", roots[i], folders[i], names[j]);
//             if (n >= 0 && (size_t)n < cap && FileExists(out))
//                 return true;
//         }
//     }
//     return false;
// }
static Font load_font(const char *file)
{
    FDS_PROFILE_SCOPE("Load font");
    fds_log(FINFO, "Loading font: %s", file);
    Font f = LoadFontEx(file, FONT_ATLAS, NULL, 0);
    if (IsFontValid(f) && f.texture.id != GetFontDefault().texture.id)
    {
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
        return f;
    }

    return GetFontDefault();
}
static Texture2D load_image(const char *file)
{
    FDS_PROFILE_SCOPE("Load image");
    Texture2D t = {0};

    t = LoadTexture(file);
    if (IsTextureValid(t))
        SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);

    return t;
}
void assets_load(Assets *a)
{
    FDS_PROFILE_SCOPE("Load assets");
    a->regular = load_font("assets/fonts/Inter-Regular.ttf");
    a->bold    = load_font("assets/fonts/Inter-Bold.ttf");
    a->canyon  = load_image("assets/images/canyon.png");
    for (size_t i = 0; i < BUILD_COUNT; i++)
        a->icons[i] = load_image(icons[i]);
}
void assets_unload(Assets *a)
{
    FDS_PROFILE_SCOPE("Unload assets");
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
