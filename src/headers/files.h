#ifndef GS_FILES_H
#define GS_FILES_H
#include "fds.h"

// Paths the launcher builds itself use '/', which Windows accepts as well.

// Whether `path` is relative, '/' separated and without empty, "." or ".."
// parts, '\\', ':' or control characters: joined to a folder it can only
// ever point inside that folder. For paths that come from the network.
bool files_valid_relative(SV path);

// Whether two '/' separated paths name the same file: exactly on Linux,
// ignoring ASCII case on Windows, whose file names are case-insensitive.
// files_same_prefix() compares the first `n` bytes only.
bool files_same_path(const char *a, const char *b);
bool files_same_prefix(const char *a, const char *b, usize n);

// The last part of `path`: "mods/a.jar" -> "a.jar". Understands '\\' on Windows.
const char *files_name(const char *path);

// Writes "a/b" to `out`. False when it does not fit in `cap`.
bool files_join(char *out, usize cap, const char *a, const char *b);

// Formats a path into the calling thread's temp arena (fds.h), which keeps
// long paths off the stack. The result lives until the caller's TEMP_SCOPE()
// ends. NULL when the path is longer than the platform functions take.
char *files_temp_path(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);

// Appends every file under `root`/`relative` to `out`, as paths relative to
// `root` separated by '/'. Pass "" as `relative` to list all of `root`.
// Symbolic links and junctions are skipped, and so is everything behind
// them: callers delete what they list.
void files_collect(const char *root, const char *relative, StringArray *out);
#endif
