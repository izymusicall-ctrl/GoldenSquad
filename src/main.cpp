#include <stdio.h>

#ifdef _WIN32
#include "externals/win32/raylib-6.2_win64_mingw-w64/include/raylib.h"
#else
#include "externals/linux/raylib-6.2_linux_amd64/include/raylib.h"
#endif
#define RAYGUI_IMPLEMENTATION
#include "externals/raygui.h"

int main()
{
    InitWindow(800, 600, "Launcher");
    SetTargetFPS(60);

    while(!WindowShouldClose())
    {
        BeginDrawing();

        ClearBackground(BLUE);

        EndDrawing();
    }
    CloseWindow();
}