#include "embedded.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const EmbeddedFile *embedded_find(const char *path)
{
    FDS_ASSERT(path, "Invalid arguments to embedded_find()");
    for (usize i = 0; i < embedded_count; i++)
        if (!strcmp(embedded_files[i].path, path))
            return &embedded_files[i];
    return NULL;
}

// Reads a whole file from disk into a buffer raylib frees with free(), with
// one extra zero byte so text can use it too. NULL when it is not there.
static u8 *read_disk(const char *path, usize *size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    u8 *data = NULL;
    long length = -1;
    if (fseek(file, 0, SEEK_END) == 0)
        length = ftell(file);
    if (length >= 0 && length < INT32_MAX && fseek(file, 0, SEEK_SET) == 0)
    {
        data = malloc((usize)length + 1);
        if (data && fread(data, 1, (usize)length, file) != (usize)length)
        {
            free(data);
            data = NULL;
        }
    }
    fclose(file);
    if (!data)
        return NULL;
    data[length] = 0;
    *size = (usize)length;
    return data;
}

// The file from disk, else its embedded copy, as a free()-able buffer with a
// zero byte after `size` bytes.
static u8 *load(const char *path, usize *size)
{
    u8 *data = read_disk(path, size);
    if (data)
        return data;
    const EmbeddedFile *file = embedded_find(path);
    if (!file)
        return NULL;
    data = malloc(file->size + 1);
    if (!data)
        return NULL;
    memcpy(data, file->data, file->size);
    data[file->size] = 0;
    *size = file->size;
    return data;
}

static unsigned char *load_data(const char *path, int *size)
{
    usize length = 0;
    u8 *data = load(path, &length);
    *size = data ? (int)length : 0;
    if (!data)
        TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to open file", path);
    return data;
}

static char *load_text(const char *path)
{
    usize length = 0;
    char *text = (char *)load(path, &length);
    if (!text)
        TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to open text file", path);
    return text;
}

void embedded_install(void)
{
    SetLoadFileDataCallback(load_data);
    SetLoadFileTextCallback(load_text);
}

static bool has_suffix(const char *s, usize len, const char *suffix)
{
    const usize n = strlen(suffix);
    return len >= n && !memcmp(s + len - n, suffix, n);
}

void embedded_list(const char *dir, const char *ext, StringArray *out)
{
    FDS_ASSERT(dir && ext && out, "Invalid arguments to embedded_list()");
    FdsDirIter iter;
    if (fds_dir_iter_open(dir, &iter) == 0)
    {
        SV name;
        s32 is_dir = 0;
        while (fds_dir_iter_next(&iter, &name, &is_dir) == 0)
        {
            if (is_dir || !has_suffix(name.data, name.count, ext))
                continue;
            const FixedArenaMark pass = temp_mark();
            const char *path = temp_sprintf("%s/%.*s", dir, (s32)name.count, name.data);
            if (path)
                sa_push(out, path);
            temp_restore(pass);
        }
        fds_dir_iter_close(&iter);
        return;
    }
    const usize dir_len = strlen(dir);
    for (usize i = 0; i < embedded_count; i++)
    {
        const char *path = embedded_files[i].path;
        // Only files directly in `dir`, as on disk.
        if (!strncmp(path, dir, dir_len) && path[dir_len] == '/' && !strchr(path + dir_len + 1, '/') &&
            has_suffix(path, strlen(path), ext))
            sa_push(out, path);
    }
}
