#ifndef GS_PLAY_H
#define GS_PLAY_H
#include "app.h"

// The Play button: starts the selected build (game.h does the work in the
// background) and follows it until the game has closed.

// Starts preparing and then starting the selected build.
void play_start(App *app);
// Call every frame: takes the progress and follows the game from PREPARING
// through PLAYING back to READY, or to LAUNCH_FAILED.
void play_poll(App *app);
#endif
