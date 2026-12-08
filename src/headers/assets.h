#ifndef GS_ASSETS_H
#define GS_ASSETS_H
#pragma once
#include "app.h"

// An installed launcher keeps assets/ beside its executable; make that the
// working directory so it starts from anywhere. A development build runs from
// the repository root and is left alone.
void assets_locate(void);

void assets_load(Assets *assets);
void assets_unload(Assets *assets);
#endif
