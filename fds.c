#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
#define FDS_REBUILD_CFLAGS                                                     \
  "-g -Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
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

// TODO: embedding git hash and compiler version in the binary
static bool sb_equals(const SB *a, const SB *b) {
  return a->count == b->count && memcmp(a->items, b->items, a->count) == 0;
}
s32 fds_needs_rebuild_sv(SV output_path, SV input_path) {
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

s32 fds_needs_rebuild_many_sv(SV output_path, const SV *inputs,
                              usize input_count) {
  if (!output_path.data || output_path.count == 0 ||
      (!inputs && input_count > 0))
    return -1;

  FixedArenaMark mark = temp_mark();
  const char *out_cstr = sv_to_cstr_arena(output_path, temp_arena_get());
  time_t out_mtime = fds_get_file_mtime(out_cstr);
  s32 out_missing = (out_mtime == (time_t)-1);
  temp_restore(mark);

  for (usize i = 0; i < input_count; ++i) {
    if (!inputs[i].data || inputs[i].count == 0)
      return -1;

    FixedArenaMark inner = temp_mark();
    const char *in_cstr = sv_to_cstr_arena(inputs[i], temp_arena_get());
    time_t in_mtime = fds_get_file_mtime(in_cstr);
    temp_restore(inner);

    if (in_mtime == (time_t)-1)
      return -1;
    if (out_missing || in_mtime > out_mtime)
      return 1;
  }
  return 0;
}
void sb_append_json_string(SB *sb, const char *str) {
  sb_append_char(sb, '"');
  for (const char *c = str; *c; c++) {
    if (*c == '"' || *c == '\\')
      sb_append_char(sb, '\\');
    sb_append_char(sb, *c);
  }
  sb_append_char(sb, '"');
}

typedef struct {
  s32 major;
  s32 minor;
  s32 patch;
} Version;

typedef struct {
  SV source_file;
  SV object_file;
} Source;

typedef struct {
  Source *items;
  DA_FIELDS;
} Sources;

typedef enum {
  DEV_BUILD = 0,
  RELEASE_BUILD,
} build_mode;

typedef struct {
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

#ifdef _WIN32
#define EXTERNALS_DIR "src/externals/win32"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_win64_mingw-w64"
#else
#define EXTERNALS_DIR "src/externals/linux"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_linux_amd64"
#endif

void add_standard_build_arguments(FdsCmd *cmd, build_mode mode) {
  sa_push(cmd, "-std=c23");

  sa_pushm(cmd, "-Wall", "-Wextra", "-pedantic", "-pipe");
  if (mode == DEV_BUILD) {
    sa_pushm(cmd, "-ggdb3", "-O0");
  } else {
    sa_push(cmd, "-O2");
  }
}

void add_additional_arguments(FdsCmd *cmd, const Config *config) {
  if (config->mode == DEV_BUILD) {
    if (sv_eq(config->compiler, SV("clang"))) {
      if (!config->no_sanitaze) {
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

void add_platform_libraries(FdsCmd *cmd) {
  sa_push(cmd, RAYLIB_DIR "/lib/libraylib.a");
#ifdef _WIN32
  sa_pushm(cmd, "-lgdi32", "-lwinmm", "-lole32", "-lshell32", "-lwininet");
#else
  sa_pushm(cmd, "-lcurl", "-lX11", "-lGL", "-lm", "-lpthread", "-ldl", "-lrt");
#endif
}

void make_compile_command(FdsCmd *cmd, const Config *config, SV source,
                          SV object_file) {
  FixedArenaMark mark = temp_mark();
  sa_push_sv(cmd, config->compiler);

  add_standard_build_arguments(cmd, config->mode);
  add_additional_arguments(cmd, config);
  sa_push(cmd, "-c");
  sa_pushm(cmd, "-I", RAYLIB_DIR "/include");
  sa_pushm(cmd, "-I", "src/headers");
  sa_pushm(cmd, "-I", "src");
  sa_pushm(cmd, "-I", EXTERNALS_DIR);
  sa_pushm(cmd, "-I", "build");
  sa_push_sv(cmd, source);
  sa_push(cmd, "-o");
  sa_push_sv(cmd, object_file);
  temp_restore(mark);
}

// clangd and other editor tooling read this to learn the include paths and
// flags.
void write_compile_commands(const Config *config, Sources *sources) {
  FdsCmd cmd zeroe;
  char cwd[4096];
  if (fds_get_cwd(cwd, sizeof(cwd)) != 0) {
    fds_log(
        FWARN,
        "Could not get working directory, compile_commands.json not written");
    return;
  }

  SB json = sb_new();
  sb_append(&json, "[\n");
  for (usize i = 0; i < sources->count; i++) {
    sa_clear(&cmd);
    SV src = sources->items[i].source_file;
    SV obj = sources->items[i].object_file;
    make_compile_command(&cmd, config, src, obj);

    sb_append(&json, "  {\n    \"directory\": ");
    sb_append_json_string(&json, cwd);
    sb_append(&json, ",\n    \"file\": ");
    sb_append(&json, "\"");
    sb_append_sv(&json, src);
    sb_append(&json, "\"");
    sb_append(&json, ",\n    \"arguments\": [");
    for (usize j = 0; j < cmd.size; j++) {
      if (j != 0)
        sb_append(&json, ", ");
      sb_append_json_string(&json, cmd.data[j]);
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

bool write_version_header(Config *config) {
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
  if (!sb_equals(&current, &header)) {
    if (fds_file_write_sb("build/version.h", &header) != 0 ||
        fds_file_write_sb("build/VERSION", &version_file) != 0) {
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

// Packs the executable and assets/ into the archive the auto-updater
// downloads. The archive has no top folder: it unpacks straight next to the
// installed launcher.
bool package_release(void) {
  if (fds_dir_create_all("dist") != 0) {
    fds_log(FERROR, "Could not create dist directory");
    return false;
  }
  FdsCmd cmd zeroe;
  sa_pushm(&cmd, "tar", "-czf", RELEASE_ARCHIVE, "-C", "build", EXE_FILE, "-C",
           ".", "assets");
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

void build_incremental(Config *config, Sources *sources, da_SV *headers) {
  if (fds_dir_create_all("build") != 0) {
    fds_log(FERROR, "Could not create build directory");
    config->is_build_successful = false;
    return;
  }

  FdsProcs procs zeroe;
  FdsCmd cmd zeroe;

  config->is_build_successful = true;
  config->needs_relinking = fds_file_exists(EXE_PATH) != 0;

  for (usize i = 0; i < sources->count; i++) {
    SV src = sources->items[i].source_file;
    SV obj = sources->items[i].object_file;

    if (config->force_rebuild || fds_needs_rebuild_sv(obj, src) != 0 ||
        fds_needs_rebuild_many_sv(obj, headers->items, headers->count) != 0) {
      sa_clear(&cmd);
      config->needs_relinking = true;
      make_compile_command(&cmd, config, src, obj);

      char *command = fds_cmd_render(&cmd);
      fds_log(FINFO, "%s", command);

      fds_procs_start(&procs, command);

      fds_free(command);
    }
  }

  if (procs.count != 0) {
    fds_cmd_result *results = New(fds_cmd_result, procs.count);

    fds_procs_wait_results(&procs, results);
    for (usize i = 0; i < procs.count; i++) {
      fds_cmd_result *result = &results[i];
      if (result->stdout_len > 0)
        printf("%.*s", (s32)result->stdout_len, result->stdout_data);
      if (result->stderr_len > 0)
        printf("%.*s", (s32)result->stderr_len, result->stderr_data);

      if (result->exit_code != 0) {
        fds_log(FERROR, "Build failed with exit code: %d", result->exit_code);
        config->is_build_successful = false;
      }
      fds_cmd_result_free(result);
    }
    fds_free(results);
  }
  fds_procs_free(&procs);

  if (!config->is_build_successful)
    return;

  if (config->needs_relinking) {
    sa_clear(&cmd);
    fds_log(FINFO, "Linking everything together...");
    sa_push_sv(&cmd, config->compiler);

    add_additional_arguments(&cmd, config);
    if (config->mode == RELEASE_BUILD) {
      sa_push(&cmd, "-s");
    }
    // Static libraries must come after the objects that use them.
    for (usize i = 0; i < sources->count; i++)
      sa_push_sv(&cmd, sources->items[i].object_file);

    add_platform_libraries(&cmd);
#ifdef _WIN32
    sa_pushm(&cmd, "-static", "-static-libgcc");
#endif
    sa_pushm(&cmd, "-o", EXE_PATH);
    char *command = fds_cmd_render(&cmd);
    fds_log(FINFO, "%s", command);

    fds_cmd_result result = fds_cmd_run_ext(command);
    printf("%.*s", (s32)result.stderr_len, result.stderr_data);
    if (result.exit_code != 0) {
      fds_log(FERROR, "Linking failed with exit code: %d", result.exit_code);
      config->is_build_successful = false;
    }
    fds_cmd_result_free(&result);
    fds_free(command);
  } else {
    fds_log(FINFO, "No build steps needed.");
  }
  sa_free(&cmd);
}

int main(int argc, char **argv) {
  FDS_REBUILD_YOURSELF(argc, argv);

  Config config zeroe;
  Sources sources zeroe;
  da_SV headers zeroe;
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

  da_push(&sources, ((Source){SV("src/main.c"), SV("build/main.o")}));
  da_push(&sources, ((Source){SV("src/fds_translation.c"),
                              SV("build/fds_translation.o")}));
  da_push(&sources, ((Source){SV("src/globals.c"), SV("build/globals.o")}));
  da_push(&sources, ((Source){SV("src/update.c"), SV("build/update.o")}));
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

  da_push(&sources,
          ((Source){SV(EXTERNALS_DIR "/json/json.c"), SV("build/json.o")}));
#ifdef _WIN32
  da_push(&sources,
          ((Source){SV("src/platforms/win32/win.c"), SV("build/win.o")}));
#else
  da_push(&sources,
          ((Source){SV("src/platforms/linux/linux.c"), SV("build/linux.o")}));
#endif

  da_push(&headers, SV("src/fds.h"));
  da_push(&headers, SV("src/headers/app.h"));
  da_push(&headers, SV("src/headers/assets.h"));
  da_push(&headers, SV("src/headers/theme.h"));
  da_push(&headers, SV("src/headers/views.h"));
  da_push(&headers, SV("src/headers/widgets.h"));
  da_push(&headers, SV("src/headers/news.h"));
  da_push(&headers, SV("src/headers/settings.h"));
  da_push(&headers, SV("src/headers/folder_picker.h"));
  da_push(&headers, SV("src/headers/updater.h"));
  da_push(&headers, SV("src/headers/files.h"));
  da_push(&headers, SV("src/headers/sha1.h"));
  da_push(&headers, SV("src/headers/pack.h"));
  da_push(&headers, SV("src/headers/task.h"));
  da_push(&headers, SV("src/headers/download.h"));
  da_push(&headers, SV("src/headers/md5.h"));
  da_push(&headers, SV("src/headers/minecraft.h"));
  da_push(&headers, SV("src/headers/game.h"));
  da_push(&headers, SV("src/headers/signin.h"));
  da_push(&headers, SV("src/headers/auth.h"));
  da_push(&headers, SV("build/version.h"));
  da_push(&headers, SV("src/platforms/platform.h"));
#ifndef _WIN32
  da_push(&headers, SV("src/platforms/linux/linux.h"));
#endif

  if (fds_dir_create_all("build") != 0 || !write_version_header(&config))
    return 1;

  f64 start = fds_time_now();
  build_incremental(&config, &sources, &headers);
  fds_log(FINFO, "Full build took: %.3fs", fds_time_now() - start);
  write_compile_commands(&config, &sources);

  da_free(&headers);
  da_free(&sources);
  temp_arena_destroy();

  if (!config.is_build_successful)
    return 1;
  if (config.package && !package_release())
    return 1;

  if (config.run_program_after_build) {
#ifdef _WIN32
    fds_cmd_run_detached(EXE_PATH);
#else
    fds_cmd_run_detached("./" EXE_PATH);
#endif
  }

  return 0;
#undef FDS_REBUILD_CFLAGS
#undef FDS_REBUILD_CC
#define FDS_REBUILD_CFLAGS                                                     \
  "-g -Wall -Wextra -pedantic -pipe -Wno-language-extension-token"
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

  // TODO: embedding git hash and compiler version in the binary
  static bool sb_equals(const SB *a, const SB *b) {
    return a->count == b->count && memcmp(a->items, b->items, a->count) == 0;
  }
  s32 fds_needs_rebuild_sv(SV output_path, SV input_path) {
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

  s32 fds_needs_rebuild_many_sv(SV output_path, const SV *inputs,
                                usize input_count) {
    if (!output_path.data || output_path.count == 0 ||
        (!inputs && input_count > 0))
      return -1;

    FixedArenaMark mark = temp_mark();
    const char *out_cstr = sv_to_cstr_arena(output_path, temp_arena_get());
    time_t out_mtime = fds_get_file_mtime(out_cstr);
    s32 out_missing = (out_mtime == (time_t)-1);
    temp_restore(mark);

    for (usize i = 0; i < input_count; ++i) {
      if (!inputs[i].data || inputs[i].count == 0)
        return -1;

      FixedArenaMark inner = temp_mark();
      const char *in_cstr = sv_to_cstr_arena(inputs[i], temp_arena_get());
      time_t in_mtime = fds_get_file_mtime(in_cstr);
      temp_restore(inner);

      if (in_mtime == (time_t)-1)
        return -1;
      if (out_missing || in_mtime > out_mtime)
        return 1;
    }
    return 0;
  }
  void sb_append_json_string(SB * sb, const char *str) {
    sb_append_char(sb, '"');
    for (const char *c = str; *c; c++) {
      if (*c == '"' || *c == '\\')
        sb_append_char(sb, '\\');
      sb_append_char(sb, *c);
    }
    sb_append_char(sb, '"');
  }

  typedef struct {
    s32 major;
    s32 minor;
    s32 patch;
  } Version;

  typedef struct {
    SV source_file;
    SV object_file;
  } Source;

  typedef struct {
    Source *items;
    DA_FIELDS;
  } Sources;

  typedef enum {
    DEV_BUILD = 0,
    RELEASE_BUILD,
  } build_mode;

  typedef struct {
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

#ifdef _WIN32
#define EXTERNALS_DIR "src/externals/win32"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_win64_mingw-w64"
#else
#define EXTERNALS_DIR "src/externals/linux"
#define RAYLIB_DIR EXTERNALS_DIR "/raylib-6.2_linux_amd64"
#endif

  void add_standard_build_arguments(FdsCmd * cmd, build_mode mode) {
    sa_push(cmd, "-std=c23");

    sa_pushm(cmd, "-Wall", "-Wextra", "-pedantic", "-pipe");
    if (mode == DEV_BUILD) {
      sa_pushm(cmd, "-ggdb3", "-O0");
    } else {
      sa_push(cmd, "-O2");
    }
  }

  void add_additional_arguments(FdsCmd * cmd, const Config *config) {
    if (config->mode == DEV_BUILD) {
      if (sv_eq(config->compiler, SV("clang"))) {
        if (!config->no_sanitaze) {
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

  void add_platform_libraries(FdsCmd * cmd) {
    sa_push(cmd, RAYLIB_DIR "/lib/libraylib.a");
#ifdef _WIN32
    sa_pushm(cmd, "-lgdi32", "-lwinmm", "-lole32", "-lshell32", "-lwininet");
#else
    sa_pushm(cmd, "-lcurl", "-lX11", "-lGL", "-lm", "-lpthread", "-ldl",
             "-lrt");
#endif
  }

  void make_compile_command(FdsCmd * cmd, const Config *config, SV source,
                            SV object_file) {
    FixedArenaMark mark = temp_mark();
    sa_push_sv(cmd, config->compiler);

    add_standard_build_arguments(cmd, config->mode);
    add_additional_arguments(cmd, config);
    sa_push(cmd, "-c");
    sa_pushm(cmd, "-I", RAYLIB_DIR "/include");
    sa_pushm(cmd, "-I", "src/headers");
    sa_pushm(cmd, "-I", "src");
    sa_pushm(cmd, "-I", EXTERNALS_DIR);
    sa_pushm(cmd, "-I", "build");
    sa_push_sv(cmd, source);
    sa_push(cmd, "-o");
    sa_push_sv(cmd, object_file);
    temp_restore(mark);
  }

  // clangd and other editor tooling read this to learn the include paths and
  // flags.
  void write_compile_commands(const Config *config, Sources *sources) {
    FdsCmd cmd zeroe;
    char cwd[4096];
    if (fds_get_cwd(cwd, sizeof(cwd)) != 0) {
      fds_log(
          FWARN,
          "Could not get working directory, compile_commands.json not written");
      return;
    }

    SB json = sb_new();
    sb_append(&json, "[\n");
    for (usize i = 0; i < sources->count; i++) {
      sa_clear(&cmd);
      SV src = sources->items[i].source_file;
      SV obj = sources->items[i].object_file;
      make_compile_command(&cmd, config, src, obj);

      sb_append(&json, "  {\n    \"directory\": ");
      sb_append_json_string(&json, cwd);
      sb_append(&json, ",\n    \"file\": ");
      sb_append(&json, "\"");
      sb_append_sv(&json, src);
      sb_append(&json, "\"");
      sb_append(&json, ",\n    \"arguments\": [");
      for (usize j = 0; j < cmd.size; j++) {
        if (j != 0)
          sb_append(&json, ", ");
        sb_append_json_string(&json, cmd.data[j]);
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

  bool write_version_header(Config * config) {
    bool ok = true;
    SB header = sb_new();
    SB current = sb_new();
    SB version_file = sb_new();
    Version ver = config->ver;

    fds_cmd_result git_hash = fds_cmd_run_ext("git rev-parse HEAD");
    sb_append(&header, "#pragma once\n");
    sb_append(&header,
              "// Generated by fds.c from config.ini . Do not edit.\n");
    sb_appendf(&header, "#define LAUNCHER_VERSION \"%d.%d.%d\"", ver.major,
               ver.minor, ver.patch);
    sb_append(&header, "\n");

    if (git_hash.exit_code == 0 && git_hash.stdout_len >= 6)
      sb_appendf(&header, "#define GIT_HASH \"%.*s\"", 6, git_hash.stdout_data);
    sb_append(&header, "\n");

    sb_appendf(&version_file, "%d.%d.%d", ver.major, ver.minor, ver.patch);

    fds_file_read_to_sb("build/version.h", &current);
    if (!sb_equals(&current, &header)) {
      if (fds_file_write_sb("build/version.h", &header) != 0 ||
          fds_file_write_sb("build/VERSION", &version_file) != 0) {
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

  // Packs the executable and assets/ into the archive the auto-updater
  // downloads. The archive has no top folder: it unpacks straight next to the
  // installed launcher.
  bool package_release(void) {
    if (fds_dir_create_all("dist") != 0) {
      fds_log(FERROR, "Could not create dist directory");
      return false;
    }
    FdsCmd cmd zeroe;
    sa_pushm(&cmd, "tar", "-czf", RELEASE_ARCHIVE, "-C", "build", EXE_FILE,
             "-C", ".", "assets");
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

  void build_incremental(Config * config, Sources * sources, da_SV * headers) {
    if (fds_dir_create_all("build") != 0) {
      fds_log(FERROR, "Could not create build directory");
      config->is_build_successful = false;
      return;
    }

    FdsProcs procs zeroe;
    FdsCmd cmd zeroe;

    config->is_build_successful = true;
    config->needs_relinking = fds_file_exists(EXE_PATH) != 0;

    for (usize i = 0; i < sources->count; i++) {
      SV src = sources->items[i].source_file;
      SV obj = sources->items[i].object_file;

      if (config->force_rebuild || fds_needs_rebuild_sv(obj, src) != 0 ||
          fds_needs_rebuild_many_sv(obj, headers->items, headers->count) != 0) {
        sa_clear(&cmd);
        config->needs_relinking = true;
        make_compile_command(&cmd, config, src, obj);

        char *command = fds_cmd_render(&cmd);
        fds_log(FINFO, "%s", command);

        fds_procs_start(&procs, command);

        fds_free(command);
      }
    }

    if (procs.count != 0) {
      fds_cmd_result *results = New(fds_cmd_result, procs.count);

      fds_procs_wait_results(&procs, results);
      for (usize i = 0; i < procs.count; i++) {
        fds_cmd_result *result = &results[i];
        if (result->stdout_len > 0)
          printf("%.*s", (s32)result->stdout_len, result->stdout_data);
        if (result->stderr_len > 0)
          printf("%.*s", (s32)result->stderr_len, result->stderr_data);

        if (result->exit_code != 0) {
          fds_log(FERROR, "Build failed with exit code: %d", result->exit_code);
          config->is_build_successful = false;
        }
        fds_cmd_result_free(result);
      }
      fds_free(results);
    }
    fds_procs_free(&procs);

    if (!config->is_build_successful)
      return;

    if (config->needs_relinking) {
      sa_clear(&cmd);
      fds_log(FINFO, "Linking everything together...");
      sa_push_sv(&cmd, config->compiler);

      add_additional_arguments(&cmd, config);
      if (config->mode == RELEASE_BUILD) {
        sa_push(&cmd, "-s");
      }
      // Static libraries must come after the objects that use them.
      for (usize i = 0; i < sources->count; i++)
        sa_push_sv(&cmd, sources->items[i].object_file);

      add_platform_libraries(&cmd);
#ifdef _WIN32
      sa_pushm(&cmd, "-static", "-static-libgcc");
#endif
      sa_pushm(&cmd, "-o", EXE_PATH);
      char *command = fds_cmd_render(&cmd);
      fds_log(FINFO, "%s", command);

      fds_cmd_result result = fds_cmd_run_ext(command);
      printf("%.*s", (s32)result.stderr_len, result.stderr_data);
      if (result.exit_code != 0) {
        fds_log(FERROR, "Linking failed with exit code: %d", result.exit_code);
        config->is_build_successful = false;
      }
      fds_cmd_result_free(&result);
      fds_free(command);
    } else {
      fds_log(FINFO, "No build steps needed.");
    }
    sa_free(&cmd);
  }

  int main(int argc, char **argv) {
    FDS_REBUILD_YOURSELF(argc, argv);

    Config config zeroe;
    Sources sources zeroe;
    da_SV headers zeroe;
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

    da_push(&sources, ((Source){SV("src/main.c"), SV("build/main.o")}));
    da_push(&sources, ((Source){SV("src/fds_translation.c"),
                                SV("build/fds_translation.o")}));
    da_push(&sources, ((Source){SV("src/globals.c"), SV("build/globals.o")}));
    da_push(&sources, ((Source){SV("src/update.c"), SV("build/update.o")}));
    da_push(&sources, ((Source){SV("src/assets.c"), SV("build/assets.o")}));
    da_push(&sources, ((Source){SV("src/theme.c"), SV("build/theme.o")}));
    da_push(&sources, ((Source){SV("src/ui/views.c"), SV("build/views.o")}));
    da_push(&sources,
            ((Source){SV("src/ui/widgets.c"), SV("build/widgets.o")}));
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
    da_push(&sources,
            ((Source){SV("src/minecraft.c"), SV("build/minecraft.o")}));
    da_push(&sources, ((Source){SV("src/game.c"), SV("build/game.o")}));
    da_push(&sources, ((Source){SV("src/signin.c"), SV("build/signin.o")}));
    da_push(&sources, ((Source){SV("src/auth.c"), SV("build/auth.o")}));

    da_push(&sources,
            ((Source){SV(EXTERNALS_DIR "/json/json.c"), SV("build/json.o")}));
#ifdef _WIN32
    da_push(&sources,
            ((Source){SV("src/platforms/win32/win.c"), SV("build/win.o")}));
#else
    da_push(&sources,
            ((Source){SV("src/platforms/linux/linux.c"), SV("build/linux.o")}));
#endif

    da_push(&headers, SV("src/fds.h"));
    da_push(&headers, SV("src/headers/app.h"));
    da_push(&headers, SV("src/headers/assets.h"));
    da_push(&headers, SV("src/headers/theme.h"));
    da_push(&headers, SV("src/headers/views.h"));
    da_push(&headers, SV("src/headers/widgets.h"));
    da_push(&headers, SV("src/headers/news.h"));
    da_push(&headers, SV("src/headers/settings.h"));
    da_push(&headers, SV("src/headers/folder_picker.h"));
    da_push(&headers, SV("src/headers/updater.h"));
    da_push(&headers, SV("src/headers/files.h"));
    da_push(&headers, SV("src/headers/sha1.h"));
    da_push(&headers, SV("src/headers/pack.h"));
    da_push(&headers, SV("src/headers/task.h"));
    da_push(&headers, SV("src/headers/download.h"));
    da_push(&headers, SV("src/headers/md5.h"));
    da_push(&headers, SV("src/headers/minecraft.h"));
    da_push(&headers, SV("src/headers/game.h"));
    da_push(&headers, SV("src/headers/signin.h"));
    da_push(&headers, SV("src/headers/auth.h"));
    da_push(&headers, SV("build/version.h"));
    da_push(&headers, SV("src/platforms/platform.h"));
#ifndef _WIN32
    da_push(&headers, SV("src/platforms/linux/linux.h"));
#endif

    if (fds_dir_create_all("build") != 0 || !write_version_header(&config))
      return 1;

    f64 start = fds_time_now();
    build_incremental(&config, &sources, &headers);
    fds_log(FINFO, "Full build took: %.3fs", fds_time_now() - start);
    write_compile_commands(&config, &sources);

    da_free(&headers);
    da_free(&sources);
    temp_arena_destroy();

    if (!config.is_build_successful)
      return 1;
    if (config.package && !package_release())
      return 1;

    if (config.run_program_after_build) {
#ifdef _WIN32
      fds_cmd_run_detached(EXE_PATH);
#else
      fds_cmd_run_detached("./" EXE_PATH);
#endif
    }

    return 0;
  }
