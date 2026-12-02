#ifndef GS_WIDGETS_H
#define GS_WIDGETS_H
#include "../app.h"
void panel(Rectangle r, Color fill, Color border, float radius);
void label(Font font, const char *text, Rectangle area, float size, Color ink,
           bool centered);
void button(Font font, Rectangle r, const char *text, float hover, float press,
            bool primary);
void build_card(const Assets *assets, Rectangle r, const Build *build,
                Texture2D icon, bool active, float hover);
void news_card(const Assets *assets, Rectangle r, const NewsCard *card,
               float hover);
void text_input(const App *app, Rectangle r, bool caret);
void progress_bar(Rectangle r, float value);
void slider(Rectangle r, float value, float hover);
void badge(Font font, Rectangle r, const char *text);
#endif
