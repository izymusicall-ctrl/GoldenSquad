#ifndef GS_SETTINGS_H
#define GS_SETTINGS_H
#include "app.h"

// settings.cfg lives in platform_config_dir() and holds one "key=value" per
// line: nickname, ram, build and install_dir, and the saved account session
// (name, token and server, never the password). Missing or invalid values keep
// whatever `app` already holds, so call this after setting the defaults.
void settings_load(App *app);
bool settings_save(const App *app);
// Where builds are installed unless the player chooses another folder.
bool settings_default_install_dir(FdsPath *out);
#endif
