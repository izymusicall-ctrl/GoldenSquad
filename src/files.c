#include "files.h"
#include "platforms/platform.h"
#include <stdarg.h>
#include <stdio.h>

bool files_valid_relative(SV path)
{
    if (path.count == 0 || path.count >= PATH_CAP)
        return false;
    usize start = 0;
    for (usize i = 0; i <= path.count; i++)
    {
        if (i < path.count && path.data[i] != '/')
        {
            const u8 c = (u8)path.data[i];
            if (c < 0x20 || c == '\\' || c == ':')
                return false;
            continue;
        }
        const SV part = {.count = i - start, .data = path.data + start};
        if (part.count == 0 || sv_eq(part, SV(".")) || sv_eq(part, SV("..")))
            return false;
        start = i + 1;
    }
    return true;
}

static char fold(char c)
{
#ifdef _WIN32
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
#else
    return c;
#endif
}

bool files_same_prefix(const char *a, const char *b, usize n)
{
    FDS_ASSERT(a && b, "Invalid arguments to files_same_prefix()");
    for (usize i = 0; i < n; i++)
    {
        if (fold(a[i]) != fold(b[i]))
            return false;
        if (!a[i])
            return true;
    }
    return true;
}

bool files_same_path(const char *a, const char *b)
{
    FDS_ASSERT(a && b, "Invalid arguments to files_same_path()");
    return files_same_prefix(a, b, (usize)-1);
}

const char *files_name(const char *path)
{
    FDS_ASSERT(path != NULL, "Path is NULL");
    const char *name = path;
    for (const char *c = path; *c; c++)
    {
#ifdef _WIN32
        if (*c == '\\')
            name = c + 1;
#endif
        if (*c == '/')
            name = c + 1;
    }
    return name;
}

bool files_join(char *out, usize cap, const char *a, const char *b)
{
    FDS_ASSERT(out && cap > 0 && a && b, "Invalid arguments to files_join()");
    s32 n = snprintf(out, cap, "%s/%s", a, b);
    return n > 0 && (usize)n < cap;
}

char *files_temp_path(const char *fmt, ...)
{
    FDS_ASSERT(fmt != NULL, "Format is NULL");
    va_list args, measure;
    va_start(args, fmt);
    va_copy(measure, args);
    const s32 length = vsnprintf(NULL, 0, fmt, measure);
    va_end(measure);
    char *path = length > 0 && length < PATH_CAP ? temp_buf((usize)length + 1) : NULL;
    if (path)
        vsnprintf(path, (usize)length + 1, fmt, args);
    va_end(args);
    return path;
}

void files_collect(const char *root, const char *relative, StringArray *out)
{
    FDS_ASSERT(root && relative && out, "Invalid arguments to files_collect()");
    TEMP_SCOPE();
    const char *dir = relative[0] ? files_temp_path("%s/%s", root, relative) : root;
    if (!dir || (relative[0] && platform_is_link(dir)))
        return;
    FdsDirIter iter;
    if (fds_dir_iter_open(dir, &iter) != 0)
        return;
    SV name;
    s32 is_dir = 0;
    while (fds_dir_iter_next(&iter, &name, &is_dir) == 0)
    {
        const FixedArenaMark pass = temp_mark();
        const char *child = relative[0] ? files_temp_path("%s/%.*s", relative, (s32)name.count, name.data)
                                        : files_temp_path("%.*s", (s32)name.count, name.data);
        const char *full = child ? files_temp_path("%s/%s", root, child) : NULL;
        // A link (a player's mods/extra -> ~/my-mods) is not part of the
        // folder: listing what is behind it would let the caller delete it.
        if (full && !platform_is_link(full))
        {
            if (is_dir)
                files_collect(root, child, out);
            else
                sa_push(out, child);
        }
        temp_restore(pass);
    }
    fds_dir_iter_close(&iter);
}
