#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
#define FDS_REBUILD_CFLAGS "-g -Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
#define FDS_REBUILD_CC "clang"

#define NO_FAKEMAIN
#define FDS_IMPL
#include "src/fds.h"

#define EXE_NAME "goldensquad"

typedef enum
{
    DEV_BUILD = 0,
    RELEASE_BUILD,
} build_mode;

typedef struct
{
    build_mode mode;
    bool needs_relinking;
    bool run_program_after_build ;
    bool force_rebuild;
    bool is_build_successful;
    char *build_type;
    char *compiler;
} Config;



// static bool run_build_step(const char *cmd)
// {
//     fds_log(FINFO, "Cmd: %s", cmd);
//     f64 start = fds_time_now();
//     fds_cmd_result result = fds_cmd_run_ext(cmd);
//     fds_log(FINFO, "Build step took: %.3fs", fds_time_now() - start);
//     if (result.stdout_len > 0)
//         printf("%s", result.stdout_data);
//     if (result.stderr_len > 0)
//         printf("%s", result.stderr_data);

//     bool ok = (result.exit_code == 0);
//     if (!ok)
//     {
//         fds_log(FERROR, "Build failed with exit code: %d", result.exit_code);
//     }

//     fds_cmd_result_free(&result);
//     return ok;
// }

void add_standard_build_arguments(FdsCmd *cmd, build_mode mode, char *compiler)
{
    fds_unused(compiler);
    sa_push(cmd, "-std=c23");

    sa_pushm(cmd, "-Wall", "-Wextra", "-pedantic", "-pipe");
    if (mode == DEV_BUILD)
    {
        sa_pushm(cmd, "-ggdb3", "-Werror", "-O0");
    }
    else
    {
        sa_pushm(cmd, "-O2");
    }
}

void add_additional_arguments(FdsCmd *cmd, build_mode mode, char *compiler)
{
    if (mode == DEV_BUILD)
    {
        if (!strcmp(compiler, "clang"))
        {
            sa_pushm(cmd, "-fsanitize=address", "-fsanitize=undefined");
        }
        sa_pushm(cmd, "-fno-omit-frame-pointer", "-Wno-language-extension-token");
        sa_pushm(cmd, "-Wshadow", "-Wformat=2");
        sa_pushm(cmd, "-Wnull-dereference", "-Wdouble-promotion", "-Werror=implicit-function-declaration");
    }
}

void build_incremental(Config *config, char **sources, s32 sources_size, char **object_files)
{
    if (fds_dir_exists("build")) fds_dir_create("build"); 
    
    FdsProcs procs zeroe;

    for (s32 i = 0; i < sources_size; i++)
    {
        if (config->force_rebuild || fds_needs_rebuild(object_files[i], sources[i]))
        {
            config->needs_relinking = true;
            FdsCmd cmd zeroe;
            sa_push(&cmd, config->compiler);

            add_standard_build_arguments(&cmd, config->mode, config->compiler);
            add_additional_arguments(&cmd, config->mode, config->compiler);
            sa_push(&cmd, "-c");
            sa_pushm(&cmd, "-I", "src/externals/win32/raylib-6.2_win64_mingw-w64/include");
            sa_push(&cmd, sources[i]);
            sa_push(&cmd, "-o");
            sa_push(&cmd, object_files[i]);

            char *command = fds_cmd_render(&cmd);
            fds_log(FINFO, "%s", command);

            fds_procs_start(&procs, command);

            fds_free(command);
            sa_free(&cmd);
        }
    }

    // fds_procs_wait(&procs);
    if (procs.count != 0)
    {
        
        fds_cmd_result *results = fds_calloc(procs.count, sizeof(fds_cmd_result));
        fds_procs_wait_results(&procs, results);
        for(usize i = 0; i < procs.count; i++)
        {
            fds_cmd_result *result = &results[i];
            if (result->stdout_len > 0)
            printf("%.*s", (s32)result->stdout_len, result->stdout_data);
            if (result->stderr_len > 0)
            printf("%.*s", (s32)result->stderr_len, result->stderr_data);
    
            if (result->exit_code != 0)
            {
                fds_log(FERROR, "Build failed with exit code: %d", result->exit_code);
                config->is_build_successful = false;
            }
        }
    } else
    {
        fds_log(FINFO, "No build steps needed.");
        config->is_build_successful = true;
    }
    if(config->needs_relinking)
    {
        FdsCmd cmd zeroe;
        fds_log(FINFO, "Linking everything together...");
        sa_push(&cmd, config->compiler);

        add_additional_arguments(&cmd, config->mode,config->compiler);
        if(config->mode == DEV_BUILD)
        {
            sa_push(&cmd, "-s");
        }
        sa_push(&cmd, "src/externals/win32/raylib-6.2_win64_mingw-w64/lib/libraylib.a");
        sa_pushm(&cmd, "-lgdi32", "-lwinmm");
        for (s32 i = 0; i < sources_size; i++)   sa_push(&cmd, object_files[i]);

        sa_pushm(&cmd, "-o", "build/" EXE_NAME);

        char *command = fds_cmd_render(&cmd);

        fds_cmd_result result = fds_cmd_run_ext(command);
        printf("%.*s", (s32)result.stderr_len, result.stderr_data);
        if (result.exit_code != 0)
        {
            fds_log(FERROR, "Linking failed with exit code: %d", result.exit_code);
            config->is_build_successful = false;
        }
        else { config->is_build_successful = true; }
        fds_cmd_result_free(&result);
        sa_free(&cmd);
        fds_free(command);
    }
}

int main(int argc, char **argv)
{
    FDS_REBUILD_YOURSELF(argc, argv);

    Config config zeroe;
    FlagSet *f = flagset_new();


    flagset_string(f, &config.build_type, "build_type", "dev", "Switch between dev and release mode");
    flagset_string(f, &config.compiler, "compiler", "clang", "Sets compiler work with gcc and clang");
    flagset_bool  (f, &config.run_program_after_build, "run", false, "When provided automatically start program after build.");
    flagset_bool  (f, &config.force_rebuild, "force", false, "Force rebuild everything");

    flagset_parse(f, argc, argv);

    if (!strcmp(config.build_type, "release")) config.mode = RELEASE_BUILD;
    else  config.mode = DEV_BUILD;

#ifdef _WIN32

    char *sources[] = {
        "src/main.c",
        "src/fds_translation.c",
        "src/update.c",
        "src/assets.c",
        "src/theme.c",
        "src/ui/views.c",
        "src/ui/widgets.c",
    };
    char *object_files[] = {
        "build/main.o",
        "build/fds_translation.o",
        "build/update.o",
        "build/assets.o",
        "build/theme.o",
        "build/views.o",
        "build/widgets.o",
    };

    f64 start = fds_time_now();
    build_incremental(&config, sources, array_len(sources), object_files);
    fds_log(FINFO, "Full build took: %.3fs", fds_time_now() - start);

#else
    sa_pushm(&cmd, "sh", "build.sh", "release");
#endif


    if (config.is_build_successful && config.run_program_after_build)
    {
        #ifdef __linux__
            fds_cmd_run_detached("./build/" EXE_NAME);
        #else
            fds_cmd_run_detached("build/" EXE_NAME);
        #endif
    }

return 0;
}