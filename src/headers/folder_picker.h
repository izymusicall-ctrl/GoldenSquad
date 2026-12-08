#ifndef GS_FOLDER_PICKER_H
#define GS_FOLDER_PICKER_H
#include "platforms/platform.h"

// Opens the system folder dialog on a background thread so the launcher keeps
// drawing while it is open. Only one dialog can be open at a time.
bool folder_picker_begin(const char *start);

// Call every frame while a dialog may be open. Returns PICK_RUNNING until the
// player closes it, then the outcome once (writing the folder to `out` on
// PICK_CHOSEN), and PICK_IDLE afterwards.
PickResult folder_picker_poll(char *out, usize cap);

// Lets a dialog that is still open outlive the launcher's shutdown.
void folder_picker_shutdown(void);
#endif
