#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
#define FDS_REBUILD_CFLAGS "-g -Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
#define FDS_REBUILD_CC "clang"

#define NO_FAKEMAIN
#define FDS_IMPL
#include "src/fds.h"

#define EXE_NAME "goldensquad"
#ifdef _WIN32
#define EXE_FILE EXE_NAME ".exe"
#define PLATFORM_NAME "windows-x86_64"
#else
#define EXE_FILE EXE_NAME
#define PLATFORM_NAME "linux-x86_64"
#endif
#define EXE_PATH "build/" EXE_FILE
// Must match UPDATE_ASSET in src/headers/updater.h: the launcher looks for
// this file name among the assets of a GitHub release.
#define RELEASE_ARCHIVE "dist/" EXE_NAME "-" PLATFORM_NAME ".tar.gz"

// Windows branch are maintain by temaune502
//
// Linux branch are maintain by izymusicall-ctrl

//TODO: embedding git hash and compiler version in the binary

typedef enum
{
    DEV_BUILD = 0,
    RELEASE_BUILD,
} build_mode;

typedef struct
{
    build_mode mode;
    bool needs_relinking;
    bool no_sanitaze;
    bool run_program_after_build ;
    bool force_rebuild;
    bool is_build_successful;
    bool package;
    char *build_type;
    char *compiler;
} Config;



#ifdef _WIN32
#define EXTERNALS_DIR "src/externals/win32"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_win64_mingw-w64"
#else
#define EXTERNALS_DIR "src/externals/linux"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_linux_amd64"
#endif

// Every translation unit includes these through app.h, so touching any of them
// must recompile everything.
static const char *headers[] = {
    "src/fds.h",
    "src/fds_profile.h",
    "src/headers/app.h",
    "src/headers/assets.h",
    "src/headers/theme.h",
    "src/headers/views.h",
    "src/headers/widgets.h",
    "src/headers/news.h",
    "src/headers/settings.h",
    "src/headers/folder_picker.h",
    "src/headers/updater.h",
    "build/version.h",
    "src/platforms/platform.h",
    "src/platforms/linux/linux.h",
};

void add_standard_build_arguments(FdsCmd *cmd, build_mode mode, char *compiler)
{
    fds_unused(compiler);
    sa_push(cmd, "-std=c23");

    sa_pushm(cmd, "-Wall", "-Wextra", "-pedantic", "-pipe");
    if (mode == DEV_BUILD)
    {
        // sa_pushm(cmd, "-ggdb3", "-Werror", "-O0");
        sa_pushm(cmd, "-ggdb3", "-O0");
    }
    else
    {
        sa_pushm(cmd, "-O2");
    }
}

void add_additional_arguments(FdsCmd *cmd, Config *config)
{
    if (config->mode == DEV_BUILD)
    {
        if (!strcmp(config->compiler, "clang"))
        {
            if(!config->no_sanitaze){sa_pushm(cmd, "-fsanitize=address", "-fsanitize=undefined");}
        }
        sa_pushm(cmd, "-fno-omit-frame-pointer", "-Wno-language-extension-token");
        sa_pushm(cmd, "-Wshadow", "-Wformat=2");
        sa_pushm(cmd, "-Wnull-dereference", "-Wdouble-promotion", "-Werror=implicit-function-declaration");
    }
}

void add_platform_libraries(FdsCmd *cmd)
{
    sa_push(cmd, RAYLIB_DIR "/lib/libraylib.a");
#ifdef _WIN32
    sa_pushm(cmd, "-lgdi32", "-lwinmm", "-lole32", "-lshell32", "-lwininet");
#else
    sa_pushm(cmd, "-lcurl", "-lX11", "-lGL", "-lm", "-lpthread", "-ldl", "-lrt");
#endif
}

bool needs_rebuild(Config *config, const char *object_file, const char *source)
{
    if (config->force_rebuild) return true;

    const char *inputs[array_len(headers) + 1];
    inputs[0] = source;
    for (usize i = 0; i < array_len(headers); i++) inputs[i + 1] = headers[i];

    return fds_needs_rebuild_many(object_file, inputs, array_len(inputs)) != 0;
}

void make_compile_command(FdsCmd *cmd, Config *config, const char *source, const char *object_file)
{
    sa_push(cmd, config->compiler);

    add_standard_build_arguments(cmd, config->mode, config->compiler);
    add_additional_arguments(cmd, config);
    sa_push(cmd, "-c");
    sa_pushm(cmd, "-isystem", RAYLIB_DIR "/include");
    sa_pushm(cmd, "-I", "src/headers");
    sa_pushm(cmd, "-I", "src");
    sa_pushm(cmd, "-I", EXTERNALS_DIR);
    sa_pushm(cmd, "-I", "build");
    sa_push(cmd, source);
    sa_push(cmd, "-o");
    sa_push(cmd, object_file);
}

void sb_append_json_string(SB *sb, const char *str)
{
    sb_append_char(sb, '"');
    for (const char *c = str; *c; c++)
    {
        if (*c == '"' || *c == '\\') sb_append_char(sb, '\\');
        sb_append_char(sb, *c);
    }
    sb_append_char(sb, '"');
}

// clangd and other editor tooling read this to learn the include paths and flags.
void write_compile_commands(Config *config, char **sources, s32 sources_size, char **object_files)
{
    char cwd[4096];
    if (fds_get_cwd(cwd, sizeof(cwd)) != 0)
    {
        fds_log(FWARN, "Could not get working directory, compile_commands.json not written");
        return;
    }

    SB json = sb_new();
    sb_append(&json, "[\n");
    for (s32 i = 0; i < sources_size; i++)
    {
        FdsCmd cmd zeroe;
        make_compile_command(&cmd, config, sources[i], object_files[i]);

        sb_append(&json, "  {\n    \"directory\": ");
        sb_append_json_string(&json, cwd);
        sb_append(&json, ",\n    \"file\": ");
        sb_append_json_string(&json, sources[i]);
        sb_append(&json, ",\n    \"arguments\": [");
        for (usize j = 0; j < cmd.size; j++)
        {
            if (j != 0) sb_append(&json, ", ");
            sb_append_json_string(&json, cmd.data[j]);
        }
        sb_append(&json, "]\n  }");
        sb_append(&json, i + 1 < sources_size ? ",\n" : "\n");

        sa_free(&cmd);
    }
    sb_append(&json, "]\n");

    if (fds_file_write_sb("compile_commands.json", &json) != 0)
        fds_log(FWARN, "Could not write compile_commands.json");
    sb_free(&json);
}

// The launcher's version lives in VERSION; it becomes build/version.h so the
// updater can compare it with the newest GitHub release. The file is only
// rewritten when the version changes, to keep incremental builds incremental.
bool write_version_header(void)
{
    SB version = sb_new();
    if (fds_file_read_to_sb("VERSION", &version) != 0)
    {
        fds_log(FERROR, "VERSION file is missing");
        sb_free(&version);
        return false;
    }
    while (version.count > 0 && (version.items[version.count - 1] == '\n' || version.items[version.count - 1] == '\r' ||
                                 version.items[version.count - 1] == ' '))
        version.count--;
    for (usize i = 0; i < version.count; i++)
    {
        char c = version.items[i];
        if (!((c >= '0' && c <= '9') || c == '.'))
        {
            fds_log(FERROR, "VERSION must look like 1.2.3, got '%.*s'", (s32)version.count, version.items);
            sb_free(&version);
            return false;
        }
    }

    SB header = sb_new();
    sb_appendf(&header, "#pragma once\n// Generated by fds.c from VERSION. Do not edit.\n#define LAUNCHER_VERSION \"%.*s\"\n",
               (s32)version.count, version.items);
    sb_free(&version);

    SB current = sb_new();
    bool same = fds_file_read_to_sb("build/version.h", &current) == 0 && current.count == header.count &&
                memcmp(current.items, header.items, header.count) == 0;
    sb_free(&current);
    bool ok = same || fds_file_write_sb("build/version.h", &header) == 0;
    if (!ok)
        fds_log(FERROR, "Could not write build/version.h");
    sb_free(&header);
    return ok;
}

// Packs the executable and assets/ into the archive the auto-updater
// downloads. The archive has no top folder: it unpacks straight next to the
// installed launcher.
bool package_release(void)
{
    if (fds_dir_create_all("dist") != 0)
    {
        fds_log(FERROR, "Could not create dist directory");
        return false;
    }
    FdsCmd cmd zeroe;
    sa_pushm(&cmd, "tar", "-czf", RELEASE_ARCHIVE, "-C", "build", EXE_FILE, "-C", ".", "assets");
    char *command = fds_cmd_render(&cmd);
    fds_log(FINFO, "%s", command);
    fds_cmd_result result = fds_cmd_run_ext(command);
    printf("%.*s", (s32)result.stderr_len, result.stderr_data);
    bool ok = result.exit_code == 0;
    if (ok)
        fds_log(FINFO, "Release archive: %s", RELEASE_ARCHIVE);
    else
        fds_log(FERROR, "Packaging failed with exit code: %d", result.exit_code);
    fds_cmd_result_free(&result);
    fds_free(command);
    sa_free(&cmd);
    return ok;
}

void build_incremental(Config *config, char **sources, s32 sources_size, char **object_files)
{
    FDS_ASSERT(sources_size > 0, "Nothing to build");
    if (fds_dir_create_all("build") != 0)
    {
        fds_log(FERROR, "Could not create build directory");
        config->is_build_successful = false;
        return;
    }

    config->is_build_successful = true;
    config->needs_relinking = fds_file_exists(EXE_PATH) != 0;

    FdsProcs procs zeroe;

    for (s32 i = 0; i < sources_size; i++)
    {
        if (needs_rebuild(config, object_files[i], sources[i]))
        {
            config->needs_relinking = true;
            FdsCmd cmd zeroe;
            make_compile_command(&cmd, config, sources[i], object_files[i]);

            char *command = fds_cmd_render(&cmd);
            fds_log(FINFO, "%s", command);

            fds_procs_start(&procs, command);

            fds_free(command);
            sa_free(&cmd);
        }
    }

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
            fds_cmd_result_free(result);
        }
        fds_free(results);
    }
    fds_procs_free(&procs);

    if (!config->is_build_successful) return;

    if(config->needs_relinking)
    {
        FdsCmd cmd zeroe;
        fds_log(FINFO, "Linking everything together...");
        sa_push(&cmd, config->compiler);

        add_additional_arguments(&cmd, config);
        if(config->mode == RELEASE_BUILD)
        {
            sa_push(&cmd, "-s");
        }
        // Static libraries must come after the objects that use them.
        for (s32 i = 0; i < sources_size; i++)   sa_push(&cmd, object_files[i]);
        add_platform_libraries(&cmd);

        sa_pushm(&cmd, "-o", EXE_PATH);

        char *command = fds_cmd_render(&cmd);
        fds_log(FINFO, "%s", command);

        fds_cmd_result result = fds_cmd_run_ext(command);
        printf("%.*s", (s32)result.stderr_len, result.stderr_data);
        if (result.exit_code != 0)
        {
            fds_log(FERROR, "Linking failed with exit code: %d", result.exit_code);
            config->is_build_successful = false;
        }
        fds_cmd_result_free(&result);
        sa_free(&cmd);
        fds_free(command);
    }
    else
    {
        fds_log(FINFO, "No build steps needed.");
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
    flagset_bool  (f, &config.no_sanitaze, "no_sanitaze", false, "Disable Asan.");
    flagset_bool  (f, &config.force_rebuild, "force", false, "Force rebuild everything");
    flagset_bool  (f, &config.package, "package", false, "Release build packed into " RELEASE_ARCHIVE " for GitHub Releases");

    flagset_parse(f, argc, argv);

    if (!strcmp(config.build_type, "release") || config.package) config.mode = RELEASE_BUILD;
    else  config.mode = DEV_BUILD;

    char *sources[] = {
        "src/main.c",
        "src/fds_translation.c",
        "src/globals.c",
        "src/update.c",
        "src/assets.c",
        "src/theme.c",
        "src/ui/views.c",
        "src/ui/widgets.c",
        "src/news.c",
        "src/settings.c",
        "src/folder_picker.c",
        "src/updater.c",
        "src/net.c",
        EXTERNALS_DIR "/json/json.c",
#ifdef _WIN32
        "src/platforms/win32/win.c",
#else
        "src/platforms/linux/linux.c",
#endif
    };
    char *object_files[] = {
        "build/main.o",
        "build/fds_translation.o",
        "build/globals.o",
        "build/update.o",
        "build/assets.o",
        "build/theme.o",
        "build/views.o",
        "build/widgets.o",
        "build/news.o",
        "build/settings.o",
        "build/folder_picker.o",
        "build/updater.o",
        "build/net.o",
        "build/json.o",
#ifdef _WIN32
        "build/win.o",
#else
        "build/linux.o",
#endif
    };
    static_assert(array_len(sources) == array_len(object_files), "Every source needs an object file");

    if (fds_dir_create_all("build") != 0 || !write_version_header()) return 1;
    write_compile_commands(&config, sources, array_len(sources), object_files);

    f64 start = fds_time_now();
    build_incremental(&config, sources, array_len(sources), object_files);
    fds_log(FINFO, "Full build took: %.3fs", fds_time_now() - start);

    if (!config.is_build_successful) return 1;
    if (config.package && !package_release()) return 1;

    if (config.run_program_after_build)
    {
        #ifdef _WIN32
            fds_cmd_run_detached(EXE_PATH);
        #else
            fds_cmd_run_detached("./" EXE_PATH);
        #endif
    }

    return 0;
}
