# clang++ -I src\externals\win32\raylib-6.2_win64_mingw-w64\include -lgdi32 -lwinmm src\externals\win32\raylib-6.2_win64_mingw-w64\lib\libraylib.a src\main.cpp



clang++ -Wall -Wextra -Werror -pedantic -ggdb3 -O0 -Wno-missing-field-initializers -Wno-unused-parameter -I ./src/externals/linux/raylib-6.2_linux_amd64/include ./src/main.cpp ./src/externals/linux/raylib-6.2_linux_amd64/lib/libraylib.a -lX11 -lGL -lopenal -lm -pthread -ldl
