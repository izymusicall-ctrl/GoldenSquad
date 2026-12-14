#ifndef GS_DOWNLOAD_H
#define GS_DOWNLOAD_H
#include "task.h"
#include "sha1.h"

// One file to fetch.
typedef struct
{
    char *url;  // owned
    char *path; // owned: where the file goes
    s64 size;   // -1 when unknown
    char sha1[SHA1_HEX_SIZE]; // empty when unknown
    bool executable;
} Download;

typedef struct
{
    Download *items; // owned, fds_alloc
    usize count, capacity;
} Downloads;

// `size` may be -1 and `sha1` NULL or "" when the source does not say.
void downloads_add(Downloads *list, const char *url, const char *path, s64 size, const char *sha1, bool executable);
void downloads_free(Downloads *list);
// Total bytes of the entries whose size is known.
s64 downloads_size(const Downloads *list);

// Keeps only the entries whose file is missing or has the wrong size. Files
// of Minecraft, Java and NeoForge never change once published, so their size
// is enough to tell whether they are in place; every download is still
// checked against its SHA-1.
void downloads_keep_missing(Downloads *list);

// Fetches every entry over several connections into `temp_dir`, checks its
// size and SHA-1, then moves it into place. Adds the bytes it fetches to the
// task's progress. Returns false when the task failed (with the reason set on
// it) or was cancelled.
bool downloads_run(Downloads *list, const char *temp_dir, Task *task);
#endif
