#include "news.h"
#include <stdlib.h>
#include <string.h>
#define FDS_PROFILE_ENABLE
#include "fds_profile.h"

// A news file is a short header, a blank line, then the text:
//
//   title: New Canyon Biome
//   category: Update 1.4.1
//   date: 01.12.2026
//
//   First paragraph...
//
// Files are named so that sorting them puts the newest last, for example
// 2026-12-01-canyon.txt; the launcher shows them newest first.

static s32 compare_desc(const void *a, const void *b)
{
    return strcmp(*(char *const *)b, *(char *const *)a);
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    usize len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r'))
        s[--len] = '\0';
    return s;
}

static void copy_field(char *dst, usize cap, const char *value)
{
    snprintf(dst, cap, "%s", value);
}

// Splits `text` in place into header fields and body. Returns false when the
// file has no title, which is the one field every news item needs.
static bool parse_news(char *text, NewsItem *item, const char *path)
{
    char *line = text;
    while (line && *line)
    {
        char *next = strchr(line, '\n');
        if (next)
            *next++ = '\0';
        char *content = trim(line);
        if (!*content)
        {
            line = next;
            break;
        }

        char *colon = strchr(content, ':');
        if (!colon)
        {
            fds_log(FWARN, "%s: header line without ':' ignored: %s", path, content);
            line = next;
            continue;
        }
        *colon = '\0';
        char *key = trim(content), *value = trim(colon + 1);
        if (!strcmp(key, "title"))
            copy_field(item->title, sizeof(item->title), value);
        else if (!strcmp(key, "category"))
            copy_field(item->category, sizeof(item->category), value);
        else if (!strcmp(key, "date"))
            copy_field(item->date, sizeof(item->date), value);
        else
            fds_log(FWARN, "%s: unknown header field '%s' ignored", path, key);
        line = next;
    }

    if (!item->title[0])
    {
        fds_log(FWARN, "%s: no 'title:' line, file skipped", path);
        return false;
    }

    // Drop the '\r' of files saved with Windows line endings.
    const char *body = line ? line : "";
    usize len = strlen(body);
    item->body = fds_alloc(len + 1);
    usize out = 0;
    for (usize i = 0; i < len; i++)
        if (body[i] != '\r')
            item->body[out++] = body[i];
    while (out > 0 && (item->body[out - 1] == '\n' || item->body[out - 1] == ' '))
        out--;
    item->body[out] = '\0';
    return true;
}

void news_load(NewsFeed *feed, const char *dir)
{
    FDS_PROFILE_SCOPE("Load news");
    FDS_ASSERT(feed && dir, "Invalid arguments to news_load()");
    *feed = (NewsFeed){0};
    if (!DirectoryExists(dir))
    {
        fds_log(FWARN, "News folder not found: %s", dir);
        return;
    }

    FilePathList files = LoadDirectoryFilesEx(dir, ".txt", false);
    qsort(files.paths, files.count, sizeof(char *), compare_desc);
    for (u32 i = 0; i < files.count && feed->count < NEWS_MAX; i++)
    {
        char *text = LoadFileText(files.paths[i]);
        if (!text)
            continue;
        NewsItem item = {0};
        if (parse_news(text, &item, files.paths[i]))
            feed->items[feed->count++] = item;
        UnloadFileText(text);
    }
    if (files.count > NEWS_MAX)
        fds_log(FWARN, "Only the newest %d of %u news files are shown", NEWS_MAX, files.count);
    UnloadDirectoryFiles(files);
    fds_log(FINFO, "Loaded %d news items from %s", feed->count, dir);
}

void news_unload(NewsFeed *feed)
{
    for (s32 i = 0; i < feed->count; i++)
        fds_free(feed->items[i].body);
    *feed = (NewsFeed){0};
}
