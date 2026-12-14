#ifndef GS_FILES_H
#define GS_FILES_H
#include "fds.h"

// Paths the launcher builds itself use '/', which Windows accepts as well.

// Writes "a/b" to `out`. False when it does not fit in `cap`.
bool files_join(char *out, usize cap, const char *a, const char *b);

// Appends every file under `root`/`relative` to `out`, as paths relative to
// `root` separated by '/'. Pass "" as `relative` to list all of `root`.
void files_collect(const char *root, const char *relative, StringArray *out);
#endif
