#include "files.h"
#include "platforms/platform.h"
#include <stdio.h>

bool files_join(char *out, usize cap, const char *a, const char *b)
{
    FDS_ASSERT(out && cap > 0 && a && b, "Invalid arguments to files_join()");
    s32 n = snprintf(out, cap, "%s/%s", a, b);
    return n > 0 && (usize)n < cap;
}

void files_collect(const char *root, const char *relative, StringArray *out)
{
    FDS_ASSERT(root && relative && out, "Invalid arguments to files_collect()");
    char dir[PATH_CAP];
    if (relative[0] ? !files_join(dir, sizeof(dir), root, relative) : snprintf(dir, sizeof(dir), "%s", root) <= 0)
        return;
    FdsDirIter iter;
    if (fds_dir_iter_open(dir, &iter) != 0)
        return;
    SV name;
    s32 is_dir = 0;
    while (fds_dir_iter_next(&iter, &name, &is_dir) == 0)
    {
        char child[PATH_CAP];
        s32 n = relative[0] ? snprintf(child, sizeof(child), "%s/%.*s", relative, (s32)name.count, name.data)
                            : snprintf(child, sizeof(child), "%.*s", (s32)name.count, name.data);
        if (n <= 0 || (usize)n >= sizeof(child))
            continue;
        if (is_dir)
            files_collect(root, child, out);
        else
            sa_push(out, child);
    }
    fds_dir_iter_close(&iter);
}
