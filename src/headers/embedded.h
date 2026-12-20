#ifndef GS_EMBEDDED_H
#define GS_EMBEDDED_H
#include "fds.h"

// The assets the launcher needs, compiled into the executable so it runs on
// its own, without assets/ beside it. fds.c generates the table
// (build/embedded_assets.c) from the files it lists. A file that exists on
// disk wins over its embedded copy, so assets/ can still be edited without a
// rebuild.

typedef struct
{
    const char *path; // as the launcher asks for it, "assets/fonts/Inter-Bold.ttf"
    const u8 *data;
    usize size;
} EmbeddedFile;

extern const EmbeddedFile embedded_files[];
extern const usize embedded_count;

// The embedded copy of `path`, or NULL.
const EmbeddedFile *embedded_find(const char *path);
// Makes raylib's file loading (fonts, images, LoadFileText) fall back to the
// embedded copies. Call once before loading anything.
void embedded_install(void);
// Appends to `out` the files in `dir` whose names end in `ext`: the ones on
// disk when `dir` exists there, the embedded ones otherwise.
void embedded_list(const char *dir, const char *ext, StringArray *out);
#endif
