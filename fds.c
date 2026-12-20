#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
// lld links the build program faster, where there is one: the Windows
// toolchain ships it, a Linux clang package usually does not.
#ifdef _WIN32
#define FDS_REBUILD_LINKER "-fuse-ld=lld "
#else
#define FDS_REBUILD_LINKER ""
#endif
#define FDS_REBUILD_CFLAGS \
    "-O0 " FDS_REBUILD_LINKER "-Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
#define FDS_REBUILD_CC "clang"

#define SHORT_LOG
#define NO_FAKEMAIN
#define FDS_IMPL
#include "src/fds.h"



#ifdef _WIN32
#define EXTERNALS_DIR "src/externals/win32"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_win64_mingw-w64"
#else
#define EXTERNALS_DIR "src/externals/linux"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_linux_amd64"
#endif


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

// TODO: embedding git hash and compiler version in the binary
static bool sb_equals(const SB *a, const SB *b)
{
    return a->count == b->count && memcmp(a->items, b->items, a->count) == 0;
}
s32 fds_needs_rebuild_sv(SV output_path, SV input_path)
{
    if (!output_path.data || output_path.count == 0 || !input_path.data ||
        input_path.count == 0)
        return -1;

    FixedArenaMark mark = temp_mark();
    const char *out_cstr = sv_to_cstr_arena(output_path, temp_arena_get());
    const char *in_cstr = sv_to_cstr_arena(input_path, temp_arena_get());

    s32 res = fds_needs_rebuild(out_cstr, in_cstr);
    temp_restore(mark);
    return res;
}

void print_cmd_result(const fds_cmd_result *result)
{
    if (result->stdout_len > 0 && result->stdout_data)
        fds_printf( "{sv}" ,(SV){.count = result->stdout_len, .data = result->stdout_data});
    if (result->stderr_len > 0 && result->stderr_data)
        fds_printf("{sv}",(SV){.data = result->stderr_data, .count = result->stderr_len});
}


typedef struct
{
    s32 major;
    s32 minor;
    s32 patch;
} Version;

typedef struct
{
    SV source_file;
    SV object_file;
} Source;

typedef struct
{
    Source *items;
    DA_FIELDS;
} Sources;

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
    bool run_program_after_build;
    bool force_rebuild;
    bool is_build_successful;
    bool package;
    SV build_type;
    SV compiler;
    Version ver;
} Config;

void print_pool_result(Config *config, FdsProcsPool *pool)
{
     for (usize i = 0; i < pool->count; i++)
    {
        FdsProcTaskState state = fds_procs_pool_task_state(pool, i);
        const fds_cmd_result *result = fds_procs_pool_result(pool, i);

        print_cmd_result(result);

        if (!result)
        {
            fds_log(FERROR, "Compilation task {zu} has no result", i);
            config->is_build_successful = false;
            continue;
        }

        if (state == FDS_PROC_TASK_START_FAILED)
        {
            fds_log(FERROR, "Could not start compilation process");
            config->is_build_successful = false;
        }
        else if (state != FDS_PROC_TASK_DONE)
        {
            fds_log(FERROR, "Compilation task {zu} did not complete", i);
            config->is_build_successful = false;
        }
        else if (!result->success)
        {
            fds_log(FERROR, "Could not capture compilation process output");
            config->is_build_successful = false;
        }
        else if (result->exit_code != 0)
        {
            fds_log(FERROR,
                    "Compilation failed with exit code: {d}",
                    result->exit_code);
            config->is_build_successful = false;
        }
    }
}

void add_standard_build_arguments(FdsCmd *cmd, build_mode mode)
{
    sa_push(cmd, "-std=c23");

    sa_pushm(cmd, "-Wall", "-Wextra", "-pedantic", "-Wswitch-enum");
    if (mode == DEV_BUILD)
    {
        // sa_pushm(cmd, "-ggdb3", "-O0");
    }
    else
    {
        sa_push(cmd, "-O2");
    }
}

void add_additional_arguments(FdsCmd *cmd, const Config *config)
{
    if (config->mode == DEV_BUILD)
    {
        if (sv_eq(config->compiler, SV("clang")))
        {
            if (!config->no_sanitaze)
            {
                sa_pushm(cmd, "-fsanitize=address", "-fsanitize=undefined");
            }
        }
        sa_pushm(cmd, "-fno-omit-frame-pointer", "-Wno-language-extension-token");
        sa_pushm(cmd, "-Wshadow", "-Wformat=2");
        sa_pushm(cmd, "-Wnull-dereference", "-Wdouble-promotion",
                 "-Werror=implicit-function-declaration");

        // sa_push(cmd, "-DDEBUG_MEM");
    }
}

void add_platform_libraries(FdsCmd *cmd)
{
    sa_push(cmd, RAYLIB_DIR "/lib/libraylib.a");
#ifdef _WIN32
    sa_pushm(cmd, "-lgdi32", "-lwinmm", "-lole32", "-lshell32", "-lwininet",
             "-lws2_32", "-liphlpapi");
#else
    sa_pushm(cmd, "-lcurl", "-lX11", "-lGL", "-lm", "-lpthread", "-ldl", "-lrt");
#endif
}

#define PCH_FILE "build/pch.pch"

// The precompiled header is clang's own format; gcc builds go without it.
static bool uses_pch(const Config *config)
{
    return sv_eq(config->compiler, SV("clang"));
}

void make_compile_command(FdsCmd *cmd, const Config *config, SV source,
                          SV object_file)
{
    FixedArenaMark mark = temp_mark();
    sa_push_sv(cmd, config->compiler);

    add_standard_build_arguments(cmd, config->mode);
    add_additional_arguments(cmd, config);
    if (uses_pch(config) && !sv_eq(source, SV("src/fds_translation.c")))
    {
        sa_pushm(cmd, "-include-pch", PCH_FILE);
    }
    sa_push(cmd, "-c");
    sa_pushm(cmd, "-I", RAYLIB_DIR "/include");
    sa_pushm(cmd, "-I", "src/headers");
    sa_pushm(cmd, "-I", "src");
    sa_pushm(cmd, "-I", EXTERNALS_DIR);
    sa_pushm(cmd, "-I", "build");
    // The compiler lists every header the source really includes beside the
    // object ("build/x.o.d"), which is what decides the next rebuild.
    sa_pushm(cmd, "-MMD", "-MF",
             temp_sprintf("%.*s.d", (s32)object_file.count, object_file.data));
    sa_push_sv(cmd, source);
    sa_push(cmd, "-o");
    sa_push_sv(cmd, object_file);
    temp_restore(mark);
}

void precompile_header(Config *config, FdsCmd *cmd, FdsProcsPool *pool)
{
    if (!uses_pch(config))
        return;
    if (config->force_rebuild || fds_needs_rebuild(PCH_FILE, "src/fds.h") != 0 ||
        fds_needs_rebuild(PCH_FILE, "src/pch.h") != 0)
    {
        sa_clear(cmd);

        sa_push_sv(cmd, config->compiler);
        if (sv_eq(config->compiler, SV("clang")) && config->mode == DEV_BUILD)
        {
            if (!config->no_sanitaze)
            {
                sa_pushm(cmd, "-fsanitize=address", "-fsanitize=undefined");
            }
        }
        if(config->mode == RELEASE_BUILD)
        {
            sa_push(cmd, "-O2");
        }
        sa_push(cmd, "-std=c23");
        sa_pushm(cmd, "-x", "c-header");
        sa_push(cmd, "src/pch.h");
        sa_pushm(cmd, "-o", PCH_FILE);
        char* cmd_rendered = fds_cmd_render(cmd);
        fds_log(FINFO, "{s}", cmd_rendered);
        fds_procs_pool_submit(pool, cmd_rendered);
        fds_free(cmd_rendered);
        if (!fds_procs_pool_wait(pool))
            config->is_build_successful = false;
        print_pool_result(config, pool);
    }
}

// clangd and other editor tooling read this to learn the include paths and
// flags.
void write_compile_commands(const Config *config, Sources *sources)
{
    FdsCmd cmd zeroe;
    char cwd[4096];
    if (fds_get_cwd(cwd, sizeof(cwd)) != 0)
    {
        fds_log(
            FWARN,
            "Could not get working directory, compile_commands.json not written");
        return;
    }

    SB json = sb_new();
    sb_append(&json, "[\n");
    for (usize i = 0; i < sources->count; i++)
    {
        sa_clear(&cmd);
        SV src = sources->items[i].source_file;
        SV obj = sources->items[i].object_file;
        make_compile_command(&cmd, config, src, obj);

        sb_append(&json, "  {\n    \"directory\": ");
        sb_append_json_string(&json, sv_from_cstr(cwd));
        sb_append(&json, ",\n    \"file\": ");
        sb_append(&json, "\"");
        sb_append_sv(&json, src);
        sb_append(&json, "\"");
        sb_append(&json, ",\n    \"arguments\": [");
        for (usize j = 0; j < cmd.size; j++)
        {
            if (j != 0)
                sb_append(&json, ", ");
            sb_append_json_string(&json, sv_from_cstr(cmd.data[j]));
        }
        sb_append(&json, "]\n  }");
        sb_append(&json, i + 1 < sources->count ? ",\n" : "\n");
    }

    sb_append(&json, "]\n");

    if (fds_file_write_sb("build/compile_commands.json", &json) != 0)
        fds_log(FWARN, "Could not write compile_commands.json");
    sa_free(&cmd);
    sb_free(&json);
}

bool write_version_header(Config *config)
{
    bool ok = true;
    SB header = sb_new();
    SB current = sb_new();
    SB version_file = sb_new();
    Version ver = config->ver;

    fds_cmd_result git_hash = fds_cmd_run_ext("git rev-parse HEAD");
    sb_append(&header, "#pragma once\n");
    sb_append(&header, "// Generated by fds.c from config.ini . Do not edit.\n");
    sb_appendf(&header, "#define LAUNCHER_VERSION \"%d.%d.%d\"", ver.major,
               ver.minor, ver.patch);
    sb_append(&header, "\n");

    if (git_hash.exit_code == 0 && git_hash.stdout_len >= 6)
        sb_appendf(&header, "#define GIT_HASH \"%.*s\"", 6, git_hash.stdout_data);
    sb_append(&header, "\n");

    sb_appendf(&version_file, "%d.%d.%d", ver.major, ver.minor, ver.patch);

    fds_file_read_to_sb("build/version.h", &current);
    if (!sb_equals(&current, &header))
    {
        if (fds_file_write_sb("build/version.h", &header) != 0 ||
            fds_file_write_sb("build/VERSION", &version_file) != 0)
        {
            fds_log(FERROR, "Could not write version files");
            ok = false;
        }
    }

    fds_cmd_result_free(&git_hash);
    sb_free(&version_file);
    sb_free(&current);
    sb_free(&header);
    return ok;
}

// Files compiled into the launcher (src/headers/embedded.h), so it runs
// without assets/ beside it: what it loads, not every file in assets/. An
// entry with `ext` takes the files in that folder with that extension.
typedef struct
{
    const char *path;
    const char *ext;
} EmbeddedAsset;

static const EmbeddedAsset embedded_assets[] = {
    {"assets/fonts/Inter-Regular.ttf", NULL},
    {"assets/fonts/Inter-Bold.ttf", NULL},
    {"assets/images", ".png"},
    {"assets/news", ".txt"},
};

#define EMBEDDED_SOURCE "build/embedded_assets.c"

static void collect_embedded(StringArray *out)
{
    for (usize i = 0; i < sizeof(embedded_assets) / sizeof(*embedded_assets); i++)
    {
        const EmbeddedAsset *e = &embedded_assets[i];
        if (!e->ext)
        {
            sa_push(out, e->path);
            continue;
        }
        FdsDirIter iter;
        if (fds_dir_iter_open(e->path, &iter) != 0)
            continue;
        SV name;
        s32 is_dir = 0;
        const usize ext_len = strlen(e->ext);
        while (fds_dir_iter_next(&iter, &name, &is_dir) == 0)
        {
            if (is_dir || name.count < ext_len ||
                memcmp(name.data + name.count - ext_len, e->ext, ext_len) != 0)
                continue;
            char path[4096];
            snprintf(path, sizeof(path), "%s/%.*s", e->path, (s32)name.count,
                     name.data);
            sa_push(out, path);
        }
        fds_dir_iter_close(&iter);
    }
    sa_sort(out, NULL);
}

// Writes EMBEDDED_SOURCE when it changed. The assembler copies each file
// into the object with .incbin, which takes milliseconds where an array of
// "0x00," literals took the compiler ten seconds. The size and the
// modification time of every file are part of the text, so an edited asset
// changes it and its object is rebuilt.
bool write_embedded_assets(void)
{
    StringArray files zeroe;
    SB source = sb_new();
    SB current = sb_new();
    SB table = sb_new();
    bool ok = true;

    collect_embedded(&files);
    sb_append(&source,
              "// Generated by fds.c from assets/. Do not edit.\n"
              "#include \"embedded.h\"\n\n"
              "#ifdef _WIN32\n"
              "#define EMBED_SECTION \".section .rdata,\\\"dr\\\"\\n\"\n"
              "#else\n"
              "#define EMBED_SECTION \".section .rodata\\n\"\n"
              "#endif\n"
              "// Paths are relative to the folder the compiler runs in: the "
              "repository root.\n"
              "#define EMBED(name, path) \\\n"
              "  __asm__(EMBED_SECTION \".balign 16\\n\" #name \":\\n.incbin "
              "\\\"\" path \"\\\"\\n.byte 0\\n.text\\n\"); \\\n"
              "  extern const u8 name[]\n\n");
    for (usize i = 0; ok && i < files.size; i++)
    {
        FdsFileInfo info;
        if (fds_file_stat(files.data[i], &info) != 0)
        {
            fds_log(FERROR, "Could not read %s to embed it", files.data[i]);
            ok = false;
            break;
        }
        sb_appendf(&source, "EMBED(embedded_file_%zu, ", i);
        sb_append_json_string(&source, sv_from_cstr(files.data[i]));
        sb_appendf(&source, "); // modified %lld.%09u\n",
                   (long long)info.modified_sec, (unsigned)info.modified_nsec);
        sb_append(&table, "    {");
        sb_append_json_string(&table, sv_from_cstr(files.data[i]));
        sb_appendf(&table, ", embedded_file_%zu, %zu},\n", i, (usize)info.size);
    }
    if (ok)
    {
        sb_appendf(&source, "\nconst EmbeddedFile embedded_files[%zu] = {\n",
                   files.size ? files.size : 1);
        sb_append_sv(&source, sb_to_sv(&table));
        sb_appendf(&source, "};\nconst usize embedded_count = %zu;\n",
                   files.size);

        fds_file_read_to_sb(EMBEDDED_SOURCE, &current);
        if (!sb_equals(&current, &source) &&
            fds_file_write_sb(EMBEDDED_SOURCE, &source) != 0)
        {
            fds_log(FERROR, "Could not write " EMBEDDED_SOURCE);
            ok = false;
        }
    }

    sa_free(&files);
    sb_free(&table);
    sb_free(&current);
    sb_free(&source);
    return ok;
}

#define FLAGS_STAMP "build/flags"

// The objects only match the options they were compiled with: a switch
// between dev and release, another compiler or sanitizers on or off rebuilds
// everything. Returns the stamp for those options in `stamp`.
bool build_options_changed(const Config *config, SB *stamp)
{
    sb_appendf(stamp, "%.*s %d %d\n", (s32)config->compiler.count,
               config->compiler.data, (s32)config->mode,
               (s32)config->no_sanitaze);
    SB previous = sb_new();
    fds_file_read_to_sb(FLAGS_STAMP, &previous);
    const bool changed = !sb_equals(&previous, stamp);
    sb_free(&previous);
    return changed;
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
    // Each -C is relative to the one before it.
    sa_pushm(&cmd, "tar", "-czf", RELEASE_ARCHIVE, "-C", "build", EXE_FILE, "-C",
             "..", "assets");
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

void link_executable(Config *config, FdsCmd *cmd, Sources *sources)
{
    // Link.
    if (config->needs_relinking)
    {
        f64 start = fds_time_now();
        sa_clear(cmd);
        fds_log(FINFO, "Linking everything together...");
        sa_push_sv(cmd, config->compiler);
        #ifdef _WIN32
            sa_push(cmd, "-fuse-ld=lld");
        #endif
        add_additional_arguments(cmd, config);
        if (config->mode == RELEASE_BUILD)
            sa_push(cmd, "-s");

        // Static libraries must come after the objects that use them.
        for (usize i = 0; i < sources->count; i++)
            sa_push_sv(cmd, sources->items[i].object_file);

        add_platform_libraries(cmd);

        #ifdef _WIN32
            sa_pushm(cmd, "-static", "-static-libgcc");
        #endif
        sa_pushm(cmd, "-o", EXE_PATH);

        char *command = fds_cmd_render(cmd);
        if (!command)
        {
            fds_log(FERROR, "Could not render linking command");
            config->is_build_successful = false;
            return;
        }

        fds_log(FINFO, "%s", command);

        fds_cmd_result result = fds_cmd_run_ext(command);

        print_cmd_result(&result);
        
        if (result.exit_code != 0)
        {
            fds_log(FERROR,
                    "Linking failed with exit code: %d",
                    result.exit_code);
            config->is_build_successful = false;
        }

        fds_cmd_result_free(&result);
        fds_free(command);
        fds_log(FINFO, "Link took: %.5fs", fds_time_now() - start);

    }
}

// Whether `obj` is older than its source, than a header the source included
// the last time it was compiled, or than the precompiled header.
static bool needs_compiling(const Config *config, SV obj)
{
    FixedArenaMark mark = temp_mark();
    const char *object = sv_to_cstr_arena(obj, temp_arena_get());
    const bool needed =
        fds_needs_rebuild_depfile(object, temp_sprintf("%s.d", object)) != 0 ||
        (uses_pch(config) && fds_needs_rebuild(object, PCH_FILE) != 0);
    temp_restore(mark);
    return needed;
}

void build_incremental(Config *config, FdsCmd *cmd, FdsProcsPool *pool, Sources *sources)
{
    if (fds_dir_create_all("build") != 0)
    {
        fds_log(FERROR, "Could not create build directory");
        config->is_build_successful = false;
        return;
    }


    config->is_build_successful = true;
    config->needs_relinking = fds_file_exists(EXE_PATH) != 0;

    // Submit compilation jobs.
    for (usize i = 0; i < sources->count; i++)
    {
        SV src = sources->items[i].source_file;
        SV obj = sources->items[i].object_file;

        if (config->force_rebuild || needs_compiling(config, obj))
        {
            config->needs_relinking = true;
            sa_clear(cmd);
            make_compile_command(cmd, config, src, obj);

            char *command = fds_cmd_render(cmd);
            if (!command)
            {
                fds_log(FERROR, "Could not render compilation command");
                config->is_build_successful = false;
                break;
            }

            fds_log(FINFO, "{s}", command);

            if (!fds_procs_pool_submit(pool, command))
            {
                fds_log(FERROR, "Could not submit compilation job");
                config->is_build_successful = false;
                fds_free(command);
                break;
            }

            fds_free(command);
        }
    }
    // Wait for all compilation jobs and inspect their results.
    if (!fds_procs_pool_wait(pool))
        config->is_build_successful = false;

    print_pool_result(config, pool);


    if (!config->is_build_successful)
    {
        return;
    }
}


int main(int argc, char **argv)
{
    FDS_REBUILD_YOURSELF(argc, argv);
	
	// TODO: add finding compiler before start executing commands!
	FdsProcsPool pool zeroe;
	FdsCmd cmd zeroe;
    Config config zeroe;
    Sources sources zeroe;
    char *build_type;
    char *compiler;
    FlagSet *f = flagset_new();

    flagset_string(f, &build_type, "build_type", "dev",
                   "Switch between dev and release mode");
    flagset_string(f, &compiler, "compiler", "clang",
                   "Sets compiler work with gcc and clang");
    flagset_bool(f, &config.run_program_after_build, "run", false,
                 "When provided automatically start program after build.");
    flagset_bool(f, &config.no_sanitaze, "no_sanitaze", false, "Disable Asan.");
    flagset_bool(f, &config.force_rebuild, "force", false,
                 "Force rebuild everything");
    flagset_bool(f, &config.package, "package", false,
                 "Release build packed into " RELEASE_ARCHIVE
                 " for GitHub Releases");

    flagset_parse(f, argc, argv);
    config.compiler = sv_from_cstr(compiler);
    config.build_type = sv_from_cstr(build_type);
    if (sv_eq(config.build_type, SV("release")) || config.package)
        config.mode = RELEASE_BUILD;
    else
        config.mode = DEV_BUILD;

    IniConfig ini = ini_parse("config.ini");
    config.ver.major = ini_get_int(&ini, "Version", "major", 999);
    config.ver.minor = ini_get_int(&ini, "Version", "minor", 999);
    config.ver.patch = ini_get_int(&ini, "Version", "patch", 999);

    ini_free(&ini);

    if(!fds_procs_pool_init(&pool, 3))
    {
        fds_log(FERROR, "Could not init procs pool");
        return 1;
    }


    da_push(&sources, ((Source){SV("src/main.c"), SV("build/main.o")}));
    da_push(&sources, ((Source){SV("src/fds_translation.c"),
                                SV("build/fds_translation.o")}));
    da_push(&sources, ((Source){SV("src/globals.c"), SV("build/globals.o")}));
    da_push(&sources, ((Source){SV("src/app.c"), SV("build/app.o")}));
    da_push(&sources, ((Source){SV("src/status.c"), SV("build/status.o")}));
    da_push(&sources, ((Source){SV("src/ui/ui.c"), SV("build/ui.o")}));
    da_push(&sources, ((Source){SV("src/ui/input.c"), SV("build/input.o")}));
    da_push(&sources,
            ((Source){SV("src/ui/animation.c"), SV("build/animation.o")}));
    da_push(&sources, ((Source){SV("src/account.c"), SV("build/account.o")}));
    da_push(&sources, ((Source){SV("src/play.c"), SV("build/play.o")}));
    da_push(&sources, ((Source){SV("src/settings_window.c"),
                                SV("build/settings_window.o")}));
    da_push(&sources, ((Source){SV("src/assets.c"), SV("build/assets.o")}));
    da_push(&sources, ((Source){SV("src/theme.c"), SV("build/theme.o")}));
    da_push(&sources, ((Source){SV("src/ui/views.c"), SV("build/views.o")}));
    da_push(&sources, ((Source){SV("src/ui/widgets.c"), SV("build/widgets.o")}));
    da_push(&sources, ((Source){SV("src/news.c"), SV("build/news.o")}));
    da_push(&sources, ((Source){SV("src/settings.c"), SV("build/settings.o")}));
    da_push(&sources,
            ((Source){SV("src/folder_picker.c"), SV("build/folder_picker.o")}));
    da_push(&sources, ((Source){SV("src/updater.c"), SV("build/updater.o")}));
    da_push(&sources, ((Source){SV("src/net.c"), SV("build/net.o")}));
    da_push(&sources, ((Source){SV("src/files.c"), SV("build/files.o")}));
    da_push(&sources, ((Source){SV("src/sha1.c"), SV("build/sha1.o")}));
    da_push(&sources, ((Source){SV("src/pack.c"), SV("build/pack.o")}));
    da_push(&sources, ((Source){SV("src/task.c"), SV("build/task.o")}));
    da_push(&sources, ((Source){SV("src/download.c"), SV("build/download.o")}));
    da_push(&sources, ((Source){SV("src/md5.c"), SV("build/md5.o")}));
    da_push(&sources, ((Source){SV("src/minecraft.c"), SV("build/minecraft.o")}));
    da_push(&sources, ((Source){SV("src/game.c"), SV("build/game.o")}));
    da_push(&sources, ((Source){SV("src/signin.c"), SV("build/signin.o")}));
    da_push(&sources, ((Source){SV("src/auth.c"), SV("build/auth.o")}));
    da_push(&sources, ((Source){SV("src/lan.c"), SV("build/lan.o")}));
    da_push(&sources, ((Source){SV("src/embedded.c"), SV("build/embedded.o")}));
    da_push(&sources,
            ((Source){SV(EMBEDDED_SOURCE), SV("build/embedded_assets.o")}));

    da_push(&sources,
            ((Source){SV(EXTERNALS_DIR "/json/json.c"), SV("build/json.o")}));
#ifdef _WIN32
    da_push(&sources,
            ((Source){SV("src/platforms/win32/win.c"), SV("build/win.o")}));
#else
    da_push(&sources,
            ((Source){SV("src/platforms/linux/linux.c"), SV("build/linux.o")}));
#endif

    if (fds_dir_create_all("build") != 0 || !write_version_header(&config) ||
        !write_embedded_assets())
        return 1;

    SB stamp = sb_new();
    if (build_options_changed(&config, &stamp))
        config.force_rebuild = true;

    precompile_header(&config, &cmd, &pool);

    f64 start = fds_time_now();
    build_incremental(&config, &cmd, &pool, &sources);
    f64 build_time = fds_time_now() - start;

    if (config.is_build_successful)
        link_executable(&config, &cmd, &sources);
    // Written only after a good build, so a failed one is retried in full.
    if (config.is_build_successful &&
        fds_file_write_sb(FLAGS_STAMP, &stamp) != 0)
        fds_log(FWARN, "Could not write " FLAGS_STAMP);
    sb_free(&stamp);
    fds_log(FINFO, "Build took: %.5fs", build_time);

    // clang -std=c23 -fsanitize=address -x c-header src/pch.h

    write_compile_commands(&config, &sources);
    
    sa_free(&cmd);
    fds_procs_pool_free(&pool);
    da_free(&sources);
    temp_arena_destroy();

    if (!config.is_build_successful)
        return 1;
    if (config.package && !package_release())
        return 1;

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