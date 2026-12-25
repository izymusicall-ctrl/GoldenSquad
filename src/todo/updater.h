#ifndef GS_UPDATER_H
#define GS_UPDATER_H
#include "app.h"

// Releases are published on GitHub. Each release carries one archive per
// platform, named as below, holding the executable and assets/ (see
// `./fd -package` and .github/workflows/release.yml).
#define UPDATE_REPO "izymusicall-ctrl/GoldenSquad"
#define UPDATE_API  "https://api.github.com/repos/" UPDATE_REPO "/releases/latest"
#ifdef _WIN32
#define UPDATE_ASSET "goldensquad-windows-x86_64.tar.gz"
#else
#define UPDATE_ASSET "goldensquad-linux-x86_64.tar.gz"
#endif
// Set GOLDENSQUAD_UPDATE_URL to read the release JSON from another URL
// (file:// works too) when testing an update without publishing one.
#define UPDATE_URL_ENV "GOLDENSQUAD_UPDATE_URL"

// Checks GitHub in the background and, when a newer release exists, downloads
// and installs it into `app_dir`. Does nothing when `app_dir` has no assets/
// folder next to the executable, which is the case for development builds.
void updater_start(const char *app_dir);

// Copies the current state for the UI. Cheap enough to call every frame.
void updater_poll(UpdateStatus *out);

// Starts over after UPDATE_FAILED.
void updater_retry(void);

// Stops a download in progress. Waits for an install, never leaving it half done.
void updater_shutdown(void);

// Starts the freshly installed launcher. Call after UPDATE_RESTART, once the
// window is closed.
bool updater_relaunch(void);
#endif
