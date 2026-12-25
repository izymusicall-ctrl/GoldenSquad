#ifndef GS_NEWS_H
#define GS_NEWS_H
#include "app.h"

#define NEWS_DIR "assets/news"

// Loads every *.txt file in `dir`, newest (by file name) first.
void news_load(NewsFeed *feed, const char *dir);
void news_unload(NewsFeed *feed);
#endif
