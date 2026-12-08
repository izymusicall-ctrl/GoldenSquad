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
// ASCII, Cyrillic (Ukrainian included) and the typographic punctuation people
// tend to type in news: dashes, quotes, ellipsis, bullet, numero sign.
static s32 *font_codepoints(s32 *count)
{
    static s32 codepoints[512];
    static const s32 extra[] = {0x0490, 0x0491, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x201E,
                                0x00AB, 0x00BB, 0x2026, 0x2022, 0x2116, 0x00B0, 0x00A9, 0x00B7, 0x20B4, 0x2192};
    s32 n = 0;
    for (s32 c = 0x20; c <= 0x7E; c++)
        codepoints[n++] = c;
    for (s32 c = 0x0400; c <= 0x045F; c++)
        codepoints[n++] = c;
    for (usize i = 0; i < array_len(extra); i++)
        codepoints[n++] = extra[i];
    FDS_ASSERT(n <= (s32)array_len(codepoints), "Font codepoint table overflow");
    *count = n;
    return codepoints;
}

static Font load_font(const char *file)
{
    FDS_PROFILE_SCOPE("Load font");
    fds_log(FINFO, "Loading font: %s", file);
    s32 count = 0;
    s32 *codepoints = font_codepoints(&count);
    Font f = LoadFontEx(file, FONT_ATLAS, codepoints, count);
    if (IsFontValid(f) && f.texture.id != GetFontDefault().texture.id)
    {
        // The atlas is rasterised at FONT_ATLAS px and drawn far smaller for
        // captions; mipmaps keep small text sharp instead of aliased.
        GenTextureMipmaps(&f.texture);
        SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
        return f;
    }

    return GetFontDefault();
}
static Texture2D load_image(const char *file)
{
    FDS_PROFILE_SCOPE("Load image");
    Texture2D t = {0};
    if (!file || !FileExists(file))
    {
        if (file) fds_log(FWARN, "Image not found: %s", file);
        return t;
    }

    t = LoadTexture(file);
    if (IsTextureValid(t))
        SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);

    return t;
}
void assets_locate(void)
{
    const char *dir = GetApplicationDirectory();
    if (DirectoryExists(TextFormat("%sassets", dir)) && ChangeDirectory(dir) != 0)
        fds_log(FWARN, "Could not switch to %s", dir);
}

void assets_load(Assets *a)
{
    FDS_PROFILE_SCOPE("Load assets");
    a->regular = load_font("assets/fonts/Inter-Regular.ttf");
    a->bold    = load_font("assets/fonts/Inter-Bold.ttf");
    a->canyon  = load_image("assets/images/canyon.png");
    for (size_t i = 0; i < BUILD_COUNT; i++)
        a->icons[i] = load_image(builds[i].icon);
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
