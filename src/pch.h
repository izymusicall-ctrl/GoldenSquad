#include "fds.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN


#define Rectangle   Win32_Rectangle
#define CloseWindow Win32_CloseWindow
#define ShowCursor  Win32_ShowCursor
#define DrawText    Win32_DrawText
#define DrawTextEx  Win32_DrawTextEx
#define LoadImage   Win32_LoadImage
#define PlaySound   Win32_PlaySound

#include <windows.h>

#undef Rectangle
#undef CloseWindow
#undef ShowCursor
#undef DrawText
#undef DrawTextEx
#undef LoadImage
#undef PlaySound



#endif