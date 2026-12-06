#include "app.h"

const char *icons[BUILD_COUNT] = {"images/vanilla.png", "images/rpg.png", "images/tech.png",""};

const Build builds[BUILD_COUNT] = {
    {"Vanilla", "1.21.1", "vanilla-1.21.1"},
    {"RPG Adventure", "1.20.1", "rpg-1.20.1"},
    {"Tech Pack", "1.20.1", "tech-1.20.1"},
    {"Experimental Pack", "1.21.1", "chaos-1.21.1"}
};
const NewsCard news[NEWS_COUNT] = {
    {"New Canyon Biome", "Update 1.4.1"},
    {"Golden Boss Battle", "Weekend event"}
};