#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
#define FDS_REBUILD_CFLAGS "-g -Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
#define FDS_REBUILD_CC "clang"


#define NO_FAKEMAIN
#define FDS_IMPL
#include "src/fds.h"

static bool run_build_step(const char *cmd)
{
    fds_log(FINFO, "Cmd: %s", cmd);
    fds_cmd_result result = fds_cmd_run_ext(cmd);

    if (result.stdout_len > 0) printf("%s", result.stdout_data);
    if (result.stderr_len > 0) printf("%s", result.stderr_data);

    bool ok = (result.exit_code == 0);
    if (!ok) {
        fds_log(FERROR, "Build failed with exit code: %d", result.exit_code);
    }

    fds_cmd_result_free(&result);
    return ok;
}



int main(int argc, char **argv)
{
    FDS_REBUILD_YOURSELF(argc, argv);

    FdsCmd cmd zeroe;

    #ifdef _WIN32
    sa_push(&cmd, "clang");
    // Debug
    sa_push(&cmd, "-std=c11");
    sa_pushm(&cmd, "-Wall", "-Wextra", "-pedantic", "-Wno-unused-parameter");
    sa_pushm(&cmd, "-ggdb3", "-pipe", "-O0" ,"-Wno-language-extension-token");
    // Includes
    sa_pushm(&cmd, "-I","src/externals/win32/raylib-6.2_win64_mingw-w64/include");
    // Libs
    sa_pushm(&cmd, "-lgdi32", "-lwinmm");
    sa_push(&cmd, "src/externals/win32/raylib-6.2_win64_mingw-w64/lib/libraylib.a");
    // Sources
    sa_push(&cmd, "src/main.c");

    sa_pushm(&cmd, "-o", "build/goldensquad");
    #else
        sa_push(&cmd, "clang");
        // Debug
        sa_pushm(&cmd, "-Wall", "-Wextra", "-pedantic", "-Wno-unused-parameter");
        sa_pushm(&cmd, "-ggdb3", "-pipe", "-O0" ,"-Wno-language-extension-token");
        sa_push(&cmd, "-Wno-missing-field-initializers");
        // Includes
        sa_pushm(&cmd, "-I","./src/externals/linux/raylib-6.2_linux_amd64/include");
        sa_pushm(&cmd, "-I","./src/externals");
        // Sources
        sa_push(&cmd, "./src/platforms/Linux/launcher.c");
        sa_push(&cmd, "./src/main.c");

        sa_push(&cmd, "./src/externals/linux/raylib-6.2_linux_amd64/lib/libraylib.a");
        sa_pushm(&cmd, "-lX11", "-lGL", "-lopenal", "-lm", "-pthread", "-ldl");
        
        // Libs
        sa_pushm(&cmd, "-o", "./build/goldensquad");
    #endif
    char* build_command = fds_cmd_render(&cmd);


    if (fds_dir_exists("build")) {
        fds_log(FINFO, "Build directory doesn't exist, creating...");
        fds_dir_create("build");
    }

    if(!run_build_step(build_command))
    {
        fds_log(FFATAL, "some probles fix!!!");
    }

    return 0;
}