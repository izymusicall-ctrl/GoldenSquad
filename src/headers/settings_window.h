#ifndef GS_SETTINGS_WINDOW_H
#define GS_SETTINGS_WINDOW_H
#include "app.h"

// The settings window: memory for the game and the install folder. It edits
// a draft that only Save applies; settings.h stores what was saved.

// Opens the window with the current settings as the draft.
void settings_window_open(App *app);
// Sets the draft memory from the slider position, 0 (left) to 1 (right).
void settings_window_set_ram(App *app, f32 fraction);
// Opens the system folder dialog at the draft folder.
void settings_window_browse(App *app);
// Puts the default install folder into the draft.
void settings_window_reset_path(App *app);
// Applies the draft and closes the window. What is installed moves to the
// new folder; when it cannot, the window stays open and says why.
void settings_window_save(App *app);
// Call every frame: takes the folder the dialog returned.
void settings_window_poll(App *app);
#endif
