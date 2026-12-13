#ifndef FDS_H
#define FDS_H
/*//////////////////////////////////////////////////////////////////////////////////////////////////////
//
//                                              FDS
//      Author: temaune(Arti Elorian)
//      This is my library with different useful features made only for my
project.
//
//	Version: 0.2.5
//
//
//
//
//
//
//
//
//////////////////////////////////////////////////////////////////////////////////////////////////////*/

#ifdef _MSC_VER
#error "Unsupported compiler. Please use GCC, Clang, TCC, or any other."
#endif

#if !defined(_WIN32)
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#endif

#ifdef __cplusplus
#define zeroe = {}
#define zero \
    {        \
    }
#else
#define zeroe = {0}
#define zero {0}
#endif

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#include <assert.h>
#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#ifndef _WIN32
#include <pthread.h>
#endif

    typedef int64_t s64;
    typedef int32_t s32;
    typedef int16_t s16;
    typedef int8_t s8;
    typedef uint8_t u8;
    typedef uint16_t u16;
    typedef uint32_t u32;
    typedef uint64_t u64;
    typedef size_t usize;
    typedef ptrdiff_t isize;
    typedef float f32;
    typedef double f64;
    typedef uintptr_t uptr;
    typedef intptr_t iptr;

// ANTI AI POLICY 
// DO NOT TOUCH THIS IN ANY CASE!!!!!!!!!!!!!!!!!!!!!!!!!!!!!! 
#define SV(cstr_lit) (SV){ .data = cstr_lit, .count = sizeof(cstr_lit) - 1}



#define SV_STATIC(cstr_lit) {sizeof(cstr_lit) - 1, (cstr_lit)}

#define KB ((usize)1024)
#define MB (KB * 1024)
#define GB (MB * 1024)
#define TB (GB * 1024)

#ifndef TEMP_ARENA_SIZE
#define TEMP_ARENA_SIZE (4 * MB)
#endif

#if defined(__clang__) || defined(__GNUC__)
#define FDS_PRINTF_FMT(fmt_idx, first_arg) __attribute__((format(printf, fmt_idx, first_arg)))
#else
#define FDS_PRINTF_FMT(fmt_idx, first_arg)
#endif

// Temp arena size for threads started with fds_thread_create (the main thread
// keeps TEMP_ARENA_SIZE). Overflowing a temp arena is fatal, size it for the
// biggest temporary you need.
#ifndef FDS_THREAD_TEMP_ARENA_SIZE
#define FDS_THREAD_TEMP_ARENA_SIZE (1 * MB)
#endif

#ifndef SV_NPOS
#define SV_NPOS SIZE_MAX
#endif

#ifndef SB_INITIAL_CAPACITY
#define SB_INITIAL_CAPACITY 64
#endif

#ifndef ALIGNMENT
#define ALIGNMENT 16 /* must be a power of two */
#endif
#define ALIGN(s) (((usize)(s) + (ALIGNMENT - 1)) & ~((usize)(ALIGNMENT - 1)))

#define FOOTER_SIZE sizeof(usize)
#define MIN_BLOCK_SIZE ALIGN(HEADER_SIZE + FOOTER_SIZE)

#define array_len(arr) (sizeof(arr) / sizeof((arr)[0]))

#define SV_FMT "%.*s"
#define SV_ARGS(sv) \
    (s32)(sv).count, (sv).data /* s32 cast is required by printf's "%.*s" */

#define TODO(...)                                                             \
    do                                                                        \
    {                                                                         \
        fprintf(stderr, "[TODO] %s:%d (%s): ", __FILE__, __LINE__, __func__); \
        fprintf(stderr, __VA_ARGS__);                                         \
        fprintf(stderr, "\n");                                                \
    } while (0)

#define FDS_UNIMPLEMENTED() fds_log(FFATAL, "unimplemented: %s", __func__)
#define FDS_UNREACHABLE() \
    fds_log(FFATAL, "unreachable reached: %s:%d", __FILE__, __LINE__)

#define fds_unused(e) (void)(e)

// --- Macros for writing ---
// Writes the value of a variable directly to the file (by its address and size).
// &)
#define fds_file_write_val(file, val) \
    fds_file_write((file), &(val), sizeof(val))

// ---  Macros for writing and reading ---
#define fds_file_read_val(file, val_ptr) \
    fds_file_read((file), (val_ptr), sizeof(*(val_ptr)))

#define fds_file_skip_type(file, type) \
    fds_file_skip((file), (s64)sizeof((type)))

// example: x =
// fds_file_get(f, s32))
#define fds_file_get(file, type)                                                 \
    ({                                                                           \
        type _tmp;                                                               \
        fds_file_read((file), &_tmp, sizeof(type)) == sizeof(type) ? _tmp        \
                                                                   : (type)zero; \
    })

#define DA_FIELDS \
    usize count;  \
    usize capacity

#ifdef __cplusplus
#define FDS_THREAD_LOCAL thread_local
#else
#define FDS_THREAD_LOCAL _Thread_local
#endif

// Platform constants, so user code needs no #ifdef of its own.
//   FDS_OS_NAME        matches the "os.name" values used by my other project for JSON rules
//   FDS_PATH_LIST_SEP  separator inside PATH / Java classpath style lists
#if defined(_WIN32)
#define FDS_OS_NAME "windows"
#define FDS_PATH_LIST_SEP ";"
#elif defined(__APPLE__)
#define FDS_OS_NAME "osx"
#define FDS_PATH_LIST_SEP ":"
#else
#define FDS_OS_NAME "linux"
#define FDS_PATH_LIST_SEP ":"
#endif

#ifndef FDS_ASSERT
#define FDS_ASSERT(cond, msg) assert((cond) && (msg))
#endif

#define TEMP_THREAD_SCOPE()                                                     \
    __attribute__((                                                             \
        cleanup(_temp_arena_thread_cleanup))) s32 _temp_arena_thread_dummy = 0; \
    /* Immediately initialize the arena (optional, but useful) */               \
    (void)temp_arena_get()

#define temp_buf(size) fixed_arena_alloc(temp_arena_get(), (size))

// Allocate an array of the given type
#define temp_array(Type, count) \
    ((Type *)fixed_arena_alloc_array(temp_arena_get(), (count), sizeof(Type)))

// Copy the line
#define temp_strdup(str) fixed_arena_strdup(temp_arena_get(), (str))

// Generate a string via sprintf in a temporary buffer
// Returns a char* null-terminated string.
// Format: temp_sprintf("Hello %s", name)
#define temp_sprintf(fmt, ...) \
    temp_arena_sprintf(temp_arena_get(), (fmt), __VA_ARGS__)

#define temp_restore(mark) fixed_arena_restore(temp_arena_get(), (mark))
#define temp_mark() fixed_arena_mark(temp_arena_get())

#define TEMP_SCOPE()                                                             \
    __attribute__((cleanup(temp_arena_restore_mark))) FixedArenaMark temp_mark = \
        fixed_arena_mark(temp_arena_get())

// Macros work with StringArray
// A macro for quick initialization + adding a few lines.
// Example: SA_INIT(&arr, "gcc", "-Wall", "-O2");
// The macro will insert a NULL sentinel as the last argument.
#define sa_init(sa, ...) sa_init_from_strings((sa), __VA_ARGS__, NULL)
#define sa_pushm(sa, ...) sa_push_many_impl((sa), __VA_ARGS__, NULL)

#define SA_FOREACH(sa, it) \
    for (char **it = (sa)->data; it != (sa)->data + (sa)->size; ++it)

//   Macro for loging
#define fds_log(level, ...) \
    fds_log_impl(level, __FILE__, __LINE__, __func__, __VA_ARGS__)

// ANSI colors for logger
#define CLR_RESET "\x1b[0m"
#define CLR_RED "\x1b[31m"
#define CLR_GREEN "\x1b[32m"
#define CLR_YELLOW "\x1b[33m"
#define CLR_BLUE "\x1b[34m"
#define CLR_MAGENTA "\x1b[35m"
#define CLR_CYAN "\x1b[36m"
#define CLR_GRAY "\x1b[90m"

#ifdef _WIN32
#define FDS_ISATTY _isatty
#define FDS_FILENO _fileno
#else
#include <unistd.h>
#define FDS_ISATTY isatty
#define FDS_FILENO fileno
#endif

    // Allocator functions from reading file
    typedef void *(*allocator)(usize);

    //=======================================================
    //                    Allocator
    //=======================================================
    typedef struct fds_allocator fds_allocator;

    typedef struct
    {
        usize alloc_count;
        usize realloc_count;
        usize free_count;
        usize tmp_alloc_calls;
        usize tmp_new_blocks;
        usize permanent_count;
        usize current_allocated;
        usize peak_allocated;
        usize total_allocated;
        usize total_freed;
    } fds_allocator_stats;

    struct fds_allocator
    {
        void *(*alloc_fn)(fds_allocator *a, usize size);
        void *(*calloc_fn)(fds_allocator *a, usize num, usize size);
        void *(*realloc_fn)(fds_allocator *a, void *ptr, usize size);
        void (*free_fn)(fds_allocator *a, void *ptr);
        void *(*alloc_tmp_fn)(fds_allocator *a, usize size);
        void *(*alloc_permanent_fn)(fds_allocator *a, usize size);

        void *all_blocks;
        void *tmp_active;
        void *tmp_free;

        usize live_blocks_count;

        // Cross-thread plumbing (see fds_alloc_transfer / fds_free_impl):
        // `inbox` is a lock-free LIFO stack (linked through block_header.inbox_next)
        // that OTHER threads push blocks onto; only the owner thread consumes it.
        void *inbox;
        u64 owner_tid; // thread that may touch the lists; see fds_allocator_adopt

#ifdef DEBUG_MEM
        usize stats_alloc_count;
        usize stats_realloc_count;
        usize stats_free_count;
        usize stats_tmp_alloc_calls;
        usize stats_tmp_new_blocks;
        usize stats_permanent_count;
        usize stats_current_allocated;
        usize stats_peak_allocated;
        usize stats_total_allocated;
        usize stats_total_freed;
#endif
    };

    typedef struct block_header
    {
        u32 magic;
        u32 is_tmp : 1;
        u32 is_permanent : 1;
        u32 is_remote_free : 1; // pushed to owner's inbox to be freed by the owner
        fds_allocator *owner;
        usize size;
        struct block_header *next; // owner's list links (owner thread only)
        struct block_header *prev;
        struct block_header *inbox_next; // inbox link (lock-free, any thread)
#ifdef DEBUG_MEM
        const char *file;
        s32 line;
#endif
    } block_header;

    //=======================================================
    //                    Log levels
    //=======================================================

    typedef enum
    {
        FINFO = 0,
        FWARN,
        FERROR,
        FDEBUG,
        FFATAL
    } fds_log_level;

    //=======================================================
    //                    String Array
    //=======================================================

    typedef struct
    {
        char **data;    // array of owned strings
        usize size;     // number of strings currently stored
        usize capacity; // allocated slots
    } StringArray;

    //=======================================================
    //                    String builder
    //=======================================================
    typedef struct
    {
        usize count;
        usize capacity;
        char *items;
    } SB;

    //=======================================================
    //                     String view
    //=======================================================
    typedef struct
    {
        usize count;
        const char *data;
    } SV;

    /* SV_NULL means "no value"; an empty but valid view is created with sv_new().
    Keep this distinct from sv_from_parts(NULL, 0), which normalizes to
    EMPTY_STR. */
    static inline SV sv_null(void)
    {
        // FUCKING AI
        // I USE zero BECAUSE cross-compile with c++
        SV sv = zero;
        return sv;
    }

#define SV_NULL sv_null()

    //=======================================================
    //                        Fixed Arena
    //=======================================================
    typedef struct
    {
        unsigned char *data;
        usize offset;
        usize capacity;
    } FixedArena;

    typedef usize FixedArenaMark;

    //=======================================================
    //                     Growing Arena
    //=======================================================
    typedef struct GrowingArenaBlock GrowingArenaBlock;

    struct GrowingArenaBlock
    {
        unsigned char *data;
        size_t offset;
        size_t capacity;
        GrowingArenaBlock *next;
    };

    typedef struct
    {
        GrowingArenaBlock *first;
        GrowingArenaBlock *current;
        size_t initial_capacity;
    } GrowingArena;

    typedef struct
    {
        GrowingArenaBlock *block;
        size_t offset;
    } GrowingArenaMark;

    //=======================================================
    //          INI parser structs
    //=======================================================
    // A structure for storing an INI key-value pair
    typedef struct
    {
        SV key;
        SV value;
        u8 save_state; // used internally by ini_save
    } IniKV;

    // A structure for a section (eg [Window]) of the INI
    typedef struct
    {
        SV name;
        IniKV *items; // Dynamic array (controlled by macros da_*)
        usize count;
        usize capacity;
    } IniSection;

    // The main structure of the INI config
    typedef struct
    {
        IniSection *items; // Dynamic array of sections
        usize count;
        usize capacity;
        FixedArena arena; // An arena for storing the entire contents of an INI file
    } IniConfig;

    //=======================================================
    //              FDS folders manipulation struct
    //=======================================================
    typedef struct
    {
        void *internal_handle;
        void *internal_find_data;
        s32 is_first;
    } FdsDirIter;

    //=======================================================
    //                  Flag parser
    //=======================================================
    typedef enum
    {
        FLAG_BOOL,
        FLAG_STRING,
        FLAG_INT,
        FLAG_FLOAT,
        FLAG_STRING_LIST,
        FLAG_INT_LIST,
        FLAG_FLOAT_LIST
    } FlagType;

    typedef struct
    {
        char *name;
        FlagType type;
        void *ptr;
        char *defval;
        char *usage;
        bool set;
        bool required;
    } Flag;

    typedef struct
    {
        Flag *items;
        usize count;
        usize capacity;

        SV *args;
        usize args_count;
        usize args_cap;

        char *name;
        void (*usage_func)(void);
    } FlagSet;

    typedef struct
    {
        SV *items;
        usize count;
        usize capacity;
    } da_SV;
    typedef struct
    {
        s32 *items;
        usize count;
        usize capacity;
    } da_int;
    typedef struct
    {
        f32 *items;
        usize count;
        usize capacity;
    } da_float;

    // Procs struct
    typedef struct
    {
        bool success;

        s32 exit_code;
        char *stdout_data;
        char *stderr_data;
        usize stdout_len;
        usize stderr_len;
    } fds_cmd_result;

    typedef enum
    {
        FDS_PROC_PIPE = 0,
        FDS_PROC_INHERIT = 1
    } FdsProcIOMode;

    typedef struct
    {
        uptr process_handle;
        uptr thread_handle;
        uptr stdin_wr;
        uptr stdout_rd;
        uptr stderr_rd;
        bool stdin_open;
        bool stdout_open;
        bool stderr_open;
        bool exited;
        s32 exit_code;
        bool is_valid;
    } FdsProc;

    typedef struct
    {
        FdsProc *items;
        usize count;
        usize capacity;
    } FdsProcs;

    /////////////////////////////////////////////
    ////               Compression        ///////
    /////////////////////////////////////////////
    typedef struct
    {
        void (*log)(const char *fmt, ...);
        void (*info)(const char *fmt, ...);
        void (*warn)(const char *fmt, ...);
        void (*error)(const char *fmt, ...);
        void (*debug)(const char *fmt, ...);
        void (*newline)(void);

        void (*setLevel)(fds_log_level level);
        void (*setFile)(const char *path);
    } FdsConsole;

    /////////////////////////////////////////////
    ////               Compression        ///////
    /////////////////////////////////////////////
    typedef enum
    {
        FDS_CMP_ERROR = -1,
        FDS_CMP_STORED = 0,
        FDS_CMP_COMPRESSED = 1
    } FdsCompressStatus;

    /////////////////////////////////////////////
    ////               File               ///////
    /////////////////////////////////////////////

#define FDS_FILE_PTR(f) ((FILE *)(f).handle)

    typedef enum
    {
        FDS_FILE_READ = 1 << 0,
        FDS_FILE_WRITE = 1 << 1,
        FDS_FILE_CREATE = 1 << 2,
        FDS_FILE_APPEND = 1 << 3,
    } FdsFileFlags;

#pragma pack(push, 1)
    typedef struct
    {
        char magic[4]; // 4-byte format identifier, e.g. "FDS1"
        u32 version;   // version of the file format, e.g. 1
    } FdsFileHeader;
#pragma pack(pop)

    typedef enum
    {
        FDS_SEEK_SET = 0,
        FDS_SEEK_CUR = 1,
        FDS_SEEK_END = 2,
    } FdsSeekOrigin;

    typedef struct
    {
        uptr handle;
        bool is_valid;
    } FdsFile;

    //=================================================================================================================================
    //                                          Functions declaration
    //=================================================================================================================================

    // ============================================================================
    // Allocator functions
    // ============================================================================

    fds_allocator *fds_allocator_create(void);
    void fds_allocator_destroy(fds_allocator *a);

    void fds_allocator_push(fds_allocator *a);
    void fds_allocator_pop(void);
    fds_allocator *fds_allocator_current(void);

    void fds_allocator_clear_tmp(fds_allocator *a);

    // Ownership rules
    //  * Every allocator has an OWNER THREAD (its creator, or whoever called
    //    fds_allocator_adopt). Only the owner may alloc / realloc-in-place /
    //    clear_tmp on it; anything else logs FERROR and returns NULL.
    //  * fds_free() and fds_realloc() of a block whose allocator belongs to
    //    another thread are SAFE: free is forwarded to the owner through a
    //    lock-free inbox (executed on the owner's next allocator call or at
    //    destroy), realloc allocates a replacement here and forwards the old one.
    //  * The owning allocator must outlive every forwarded free (join first).
    //
    // Moves one allocation to `dst` (NULL = current allocator) without copying;
    // the pointer stays valid and unchanged. Must be called by the thread that
    // owns the block's current allocator. `dst` may belong to another thread: the
    // block then waits in dst's inbox until its owner next uses it.
    // Temporary (alloc_tmp) blocks cannot be transferred. Returns ptr or NULL.
    void *fds_alloc_transfer(void *ptr, fds_allocator *dst);
    // Moves ALL non-temporary blocks of `src` into `dst` in one go. Returns the
    // number of blocks moved. Typical use: a worker hands its results to the parent.
    usize fds_allocator_transfer_all(fds_allocator *src, fds_allocator *dst);
    // Makes the calling thread the owner of `a` (e.g. a worker taking an
    // allocator created by the main thread). The previous owner must not use it
    // afterwards.
    void fds_allocator_adopt(fds_allocator *a);
    // Moves everything the calling thread's default allocator holds into `dst`
    // and destroys the (now empty) default allocator.
    void fds_allocator_thread_handoff(fds_allocator *dst);

    usize fds_allocator_live_blocks_count(fds_allocator *a);
#ifdef DEBUG_MEM
    void fds_allocator_get_stats(fds_allocator *a, fds_allocator_stats *out_stats);
    void fds_allocator_print_stats(fds_allocator *a);
#endif

    // Internal implementations of the allocator functions. Use the macros fds_alloc, fds_calloc, etc. instead.
    void *fds_alloc_impl(fds_allocator *a, usize size);
    void *fds_calloc_impl(fds_allocator *a, usize num, usize size);
    void *fds_realloc_impl(fds_allocator *a, void *ptr, usize size);
    void fds_free_impl(fds_allocator *a, void *ptr);
    void *fds_alloc_tmp_impl(fds_allocator *a, usize size);
    void *fds_alloc_permanent_impl(fds_allocator *a, usize size);

#ifdef DEBUG_MEM
    void *fds_alloc_impl_tracked(fds_allocator *a, usize size, const char *file,
                                 s32 line);
    void *fds_calloc_impl_tracked(fds_allocator *a, usize num, usize size,
                                  const char *file, s32 line);
    void *fds_realloc_impl_tracked(fds_allocator *a, void *ptr, usize size,
                                   const char *file, s32 line);
    void *fds_alloc_tmp_impl_tracked(fds_allocator *a, usize size, const char *file,
                                     s32 line);
    void *fds_alloc_permanent_impl_tracked(fds_allocator *a, usize size,
                                           const char *file, s32 line);
#endif

#ifdef DEBUG_MEM
#define fds_alloc(size) fds_alloc_impl_tracked(NULL, size, __FILE__, __LINE__)
#define fds_calloc(num, size) \
    fds_calloc_impl_tracked(NULL, num, size, __FILE__, __LINE__)
#define fds_free(ptr) fds_free_impl(NULL, ptr)
#define fds_realloc(ptr, size) \
    fds_realloc_impl_tracked(NULL, ptr, size, __FILE__, __LINE__)
#define fds_alloc_tmp(size) \
    fds_alloc_tmp_impl_tracked(NULL, size, __FILE__, __LINE__)
#define fds_alloc_permanent(size) \
    fds_alloc_permanent_impl_tracked(NULL, size, __FILE__, __LINE__)

#define fds_alloc_a(a, size) fds_alloc_impl_tracked(a, size, __FILE__, __LINE__)
#define fds_calloc_a(a, num, size) \
    fds_calloc_impl_tracked(a, num, size, __FILE__, __LINE__)
#define fds_free_a(a, ptr) fds_free_impl(a, ptr)
#define fds_realloc_a(a, ptr, size) \
    fds_realloc_impl_tracked(a, ptr, size, __FILE__, __LINE__)
#define fds_alloc_tmp_a(a, size) \
    fds_alloc_tmp_impl_tracked(a, size, __FILE__, __LINE__)
#define fds_alloc_permanent_a(a, size) \
    fds_alloc_permanent_impl_tracked(a, size, __FILE__, __LINE__)
#else
#define fds_alloc(size) fds_alloc_impl(NULL, size)
#define fds_calloc(num, size) fds_calloc_impl(NULL, num, size)
#define fds_free(ptr) fds_free_impl(NULL, ptr)
#define fds_realloc(ptr, size) fds_realloc_impl(NULL, ptr, size)
#define fds_alloc_tmp(size) fds_alloc_tmp_impl(NULL, size)
#define fds_alloc_permanent(size) fds_alloc_permanent_impl(NULL, size)

#define fds_alloc_a(a, size) fds_alloc_impl(a, size)
#define fds_calloc_a(a, num, size) fds_calloc_impl(a, num, size)
#define fds_free_a(a, ptr) fds_free_impl(a, ptr)
#define fds_realloc_a(a, ptr, size) fds_realloc_impl(a, ptr, size)
#define fds_alloc_tmp_a(a, size) fds_alloc_tmp_impl(a, size)
#define fds_alloc_permanent_a(a, size) fds_alloc_permanent_impl(a, size)
#endif

#define FDS_GET_NEW_MACRO(_1, _2, NAME, ...) NAME
#define New(...) \
    FDS_GET_NEW_MACRO(__VA_ARGS__, FDS_NEW_ARRAY, FDS_NEW_SINGLE)(__VA_ARGS__)
#define FDS_NEW_SINGLE(Type) ((Type *)fds_calloc(1, sizeof(Type)))
#define FDS_NEW_ARRAY(Type, count) ((Type *)fds_calloc((count), sizeof(Type)))

#define New_a(...) \
    FDS_GET_NEW_MACRO(__VA_ARGS__, FDS_NEW_ARRAY_A, FDS_NEW_SINGLE_A)(__VA_ARGS__)
#define FDS_NEW_SINGLE_A(a, Type) ((Type *)fds_calloc_a((a), 1, sizeof(Type)))
#define FDS_NEW_ARRAY_A(a, Type, count) \
    ((Type *)fds_calloc_a((a), (count), sizeof(Type)))

#define FDS_ALIGNMENT 16
#define FDS_MAGIC 0x46445332U
#define FDS_ALIGN_UP(size, align) (((size) + (align) - 1) & ~((align) - 1))
#define HEADER_SIZE FDS_ALIGN_UP(sizeof(block_header), FDS_ALIGNMENT)

    typedef StringArray FdsCmd;

    // honestly, I don't remember why I wrote it, but for something important, so it
    // should be left
    s32 safe_add(usize a, usize b, usize *res);

    // Logging fuctions Start
    // ================================================================================================================
    bool fds_should_use_color(FILE *stream);
    const char *fds_shift_args(s32 *argc, char ***argv);
    void fds_log_impl(fds_log_level level, const char *file, s32 line,
                      const char *func, const char *fmt, ...) FDS_PRINTF_FMT(5, 6);

    void print_indent(const char *meta_color, const char *reset);
    void impl_newline(void);
    void impl_set_file(const char *path);
    void impl_set_level(fds_log_level level);

    void impl_debug(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);
    void impl_error(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);
    void impl_warn(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);
    void impl_info(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);
    void impl_log(const char *fmt, ...) FDS_PRINTF_FMT(1, 2);

    void core_log(fds_log_level level, const char *level_str,
                  const char *base_color, const char *fmt, va_list args) FDS_PRINTF_FMT(4, 0);
    // Logging fuctions End
    // ================================================================================================================

    // Console utils fuctions Start
    // ================================================================================================================

    void fds_cli_init(s32 *argc, char ***argv);
#ifdef _WIN32
    char *fds_internal_utf16_to_utf8(const wchar_t *utf16_str);
    wchar_t *fds_internal_utf8_to_utf16(const char *utf8_str);
#endif
    usize utf8_strlen(const char *s);

    // Console utils fuctions End
    // ================================================================================================================

    // Flag parser fuctions Start
    // ================================================================================================================

    FlagSet *flagset_new(void);
    void flagset_free(FlagSet *fs);
    void flagset_var(FlagSet *fs, FlagType type, void *ptr, const char *name,
                     const char *defval, const char *usage);
    void flagset_required(FlagSet *fs); // marks the last added checkbox as required

    void flagset_parse(FlagSet *fs, s32 argc, char **argv);
    usize flagset_narg(FlagSet *fs);
    SV flagset_arg(FlagSet *fs, usize i);
    void flagset_usage(FlagSet *fs);
    Flag *find_flag(FlagSet *fs, SV name);
    void set_flag_value(Flag *f, SV val);

    static inline void flagset_bool(FlagSet *fs, bool *ptr, const char *name,
                                    bool defval, const char *usage)
    {
        flagset_var(fs, FLAG_BOOL, ptr, name, defval ? "true" : "false", usage);
    }
    static inline void flagset_string(FlagSet *fs, char **ptr, const char *name,
                                      const char *defval, const char *usage)
    {
        flagset_var(fs, FLAG_STRING, ptr, name, defval, usage);
    }
    static inline void flagset_int(FlagSet *fs, s32 *ptr, const char *name,
                                   s32 defval, const char *usage)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d", defval);
        flagset_var(fs, FLAG_INT, ptr, name, buf, usage);
    }
    static inline void flagset_float(FlagSet *fs, f32 *ptr, const char *name,
                                     f32 defval, const char *usage)
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "%g", (f64)defval);
        flagset_var(fs, FLAG_FLOAT, ptr, name, buf, usage);
    }
    static inline void flagset_string_list(FlagSet *fs, void *list,
                                           const char *name, const char *usage)
    {
        flagset_var(fs, FLAG_STRING_LIST, list, name, "", usage);
    }
    static inline void flagset_int_list(FlagSet *fs, void *list, const char *name,
                                        const char *usage)
    {
        flagset_var(fs, FLAG_INT_LIST, list, name, "", usage);
    }

    static inline void flagset_float_list(FlagSet *fs, void *list, const char *name,
                                          const char *usage)
    {
        flagset_var(fs, FLAG_FLOAT_LIST, list, name, "", usage);
    }

    // Flag parser fuctions End
    // ================================================================================================================

    // String Array fuctions
    // Start================================================================================================================

    // A function that accepts strings via a variable list,
    // NULL terminated.
    bool sa_init_from_strings(StringArray *sa, const char *first, ...);

    char *fds_strdup(const char *s);

    // Work with many arrays
    bool sa_copy(StringArray *dst, const StringArray *src); // deep copy
    bool sa_append_array(StringArray *dst,
                         const StringArray *src); // add all rows from another array

    void sa_trim(StringArray *sa);               // trim spaces on both sides of each line
    bool sa_trim_at(StringArray *sa, usize idx); // trim a specific line

    // Find the index of the first row that exactly matches (case sensitive).
    // Returns -1 (or SIZE_MAX) if not found.
    usize sa_find(const StringArray *sa, const char *str);
    bool sa_contains(const StringArray *sa,
                     const char *str); // is there such a line?

    // Combine all lines into one, inserting a delimiter between them.
    // Returns a new string (release via free()).
    char *sa_join(const StringArray *sa, const char *delimiter);

    // Split the str string by the delimiter separator and add all parts to the
    // array. If skip_empty == true, empty fragments are not added.
    bool sa_split(StringArray *sa, const char *str, const char *delimiter,
                  bool skip_empty);

    usize sa_find_custom(const StringArray *sa, const char *needle,
                         s32 (*cmp)(const char *, const char *));
    void sa_to_lower(StringArray *sa);
    void sa_to_upper(StringArray *sa);
    void sa_reverse(StringArray *sa);
    // Sort the array. If cmp == NULL, strcmp() is used.
    void sa_sort(StringArray *sa, s32 (*cmp)(const void *, const void *));

    bool sa_pushf(StringArray *sa, const char *fmt, ...) FDS_PRINTF_FMT(2, 3);
    
    bool sa_push_sv(StringArray *sa, SV sv);
    
    // Just print the array, each line on a new line (or with a prefix).
    void sa_print(const StringArray *sa); // uses printf for each line
    void sa_fprint(FILE *stream, const StringArray *sa);

    // --- Lifecycle ---
    bool sa_new(StringArray *sa, usize initial_cap);
    void sa_free(StringArray *sa);

    // --- Adding / removing ---
    bool sa_push(StringArray *sa, const char *str); // copies the string
    bool sa_push_many_impl(StringArray *sa, const char *first, ...);
    char *sa_pop(StringArray *sa); // caller must free() the returned string
    bool sa_insert(StringArray *sa, usize idx, const char *str);
    bool sa_remove(StringArray *sa, usize idx);

    // --- Access ---
    char *sa_get(StringArray *sa, usize idx);                 // NULL if out of bounds
    bool sa_set(StringArray *sa, usize idx, const char *str); // replaces, frees old

    // --- Utility ---
    usize sa_len(StringArray *sa);
    void sa_clear(StringArray *sa); // empties but keeps capacity

    bool sa_grow(StringArray *sa);

    // String Array fuctions
    // End================================================================================================================

    // File fuctions
    // Start================================================================================================================
    bool fds_file_read_bytes(const char *filepath, void **out_buf, usize *out_size);

    bool fds_file_write_bytes(const char *filepath, const void *buf, usize size);

    bool fds_file_append_bytes(const char *filepath, const void *buf, usize size);

    bool fds_read_entire_file(const char *filepath, char **out_data,
                              usize *out_size);

    FdsFile fds_file_open(const char *path, u32 flags);
    void fds_file_close(FdsFile *file);

    usize fds_file_read(FdsFile file, void *dst, usize size);
    usize fds_file_write(FdsFile file, const void *src, usize size);

    bool fds_file_seek(FdsFile file, s64 offset, FdsSeekOrigin origin);
    s64 fds_file_tell(FdsFile file);
    s64 fds_file_size(FdsFile file);
    void fds_file_flush(FdsFile file);

    char *fds_file_read_str(FdsFile file, void *(*alloc_fn)(usize));
    bool fds_file_write_str(FdsFile file, const char *str);

    bool fds_file_skip(FdsFile file, s64 bytes_to_skip);

    bool fds_file_check_magic(FdsFile *file, const char expected_magic[4],
                              u32 min_version);
    bool fds_file_write_magic(FdsFile *file, const char magic[4], u32 version);

    // File fuctions
    // End================================================================================================================

    // String builder fuctions
    // Start================================================================================================================

    // Create SB from a regular string
    SB sb_from_cstr(const char *str);

    // Create an empty SB
    SB sb_new(void);

    // Attach sv to sb
    void sb_append_sv(SB *sb, SV sv);

    // Release SB
    void sb_free(SB *sb);

    // Append a normal line
    void sb_append(SB *sb, const char *str);

    // Append a string of a specified length
    void sb_append_n(SB *sb, const char *str, usize len);

    // Allocate the specified amount of memory for sb if less than already allocated
    // will cause an error
    void sb_reserve(SB *sb, usize capacity);

    // Allocate additional memory
    void sb_reserve_extra(SB *sb, usize extra);

    // Returns a pointer to an ordinary string with SB
    char *sb_to_cstr(SB *sb);

    // Add '\0' at the end
    void sb_append_null(SB *sb);

    // Appends one character
    void sb_append_char(SB *sb, char c);
    // Creates a full copy of SB
    SB sb_clone(const SB *sb);

    // Appends a string with formatting
    void sb_appendf(SB *sb, const char *fmt, ...) FDS_PRINTF_FMT(2, 3);
    // String builder fuctions End
    // ================================================================================================================

    // Time utils fuctions Start
    // ================================================================================================================

    f64 fds_time_now(void);
    void fds_sleep_ms(s32 milliseconds);

    // Time utils fuctions End
    // ================================================================================================================

    // String view fuctions Start
    // ================================================================================================================

    void sv_remove_prefix(SV *sv, usize count);
    char *sv_to_cstr(SV sv);
    char *sv_to_cstr_arena(SV sv, FixedArena *arena);
    char sv_at(SV sv, usize index);
    SV sv_new(void);
    SV sv_from_cstr(const char *str);
    SV sv_from_sb(const SB *sb);
    SV sv_from_parts(const char *str, usize len);
    s32 sv_eq(SV sv1, SV sv2);
    s32 sv_eq_cstr(SV sv1, const char *str);
    void sv_trim_left(SV *sv);
    void sv_trim_right(SV *sv);
    void sv_trim(SV *sv);
    void sv_slice(SV *sv, usize begin, usize end);
    void sv_remove_suffix(SV *sv, usize count);
    s32 sv_ends_with(SV sv, SV suffix);
    s32 sv_starts_with(SV sv, SV prefix);
    s32 sv_starts_with_char(SV sv, char c);
    s32 sv_ends_with_char(SV sv, char c);
    SV sv_split_left(SV *sv, char c);
    SV sv_split_right(SV *sv, char c);
    usize sv_find_char(SV sv, char c);
    usize sv_rfind_char(SV sv, char c);
    s32 sv_consume_char(SV *sv, char c);
    s32 sv_consume(SV *sv, SV prefix);
    s32 sv_next_line(SV *text, SV *out_line);

    SV sv_chop_by_delim(SV *sv, char delim);
    SV sv_trim_ext(SV sv);
    SV sv_trim_right_ext(SV sv);
    SV sv_trim_left_ext(SV sv);

    SV sv_chop_right(SV *sv, usize n);
    SV sv_chop_left(SV *sv, usize n);

    void fds_copy_sv(SV sv, char *buf, usize buf_size);

    bool is_integer(SV sv);
    s32 sv_to_int(SV sv);
    f32 sv_to_float(SV sv);

    // String view fuctions End
    // ================================================================================================================

    // String conversation fuctions Start
    // ================================================================================================================

    SV sb_to_sv(const SB *sb);

    SB sv_to_sb(SV sv);

    // String conversation fuctions End
    // ================================================================================================================

    // Fixed arena fuctions Start
    // ================================================================================================================

    char *fixed_arena_strdup(FixedArena *arena, const char *str);
    char *fixed_arena_strndup(FixedArena *arena, const char *str, usize len);
    void *fixed_arena_memdup(FixedArena *arena, const void *src, usize size);
    void *fixed_arena_alloc_array(FixedArena *arena, usize count,
                                  usize element_size);
    void *fixed_arena_alloc_zero(FixedArena *arena, usize size);
    void *fixed_arena_alloc(FixedArena *arena, usize size);
    void *fixed_arena_alloc_align(FixedArena *arena, usize size, usize alignment);
    void fixed_arena_restore(FixedArena *arena, FixedArenaMark mark);
    s32 fixed_arena_contains(const FixedArena *arena, const void *ptr);
    s32 fixed_arena_is_empty(const FixedArena *arena);
    FixedArenaMark fixed_arena_mark(const FixedArena *arena);
    usize fixed_arena_available(const FixedArena *arena);
    usize fixed_arena_used(const FixedArena *arena);
    void fixed_arena_reset(FixedArena *arena);
    FixedArena fixed_arena_create(usize capacity);
    FixedArena fixed_arena_create_zero(usize capacity);
    void fixed_arena_free(FixedArena *arena);

    // Fixed arena fuctions End
    // ================================================================================================================

    // Growing arena fuctions Start
    // ==============================================================================================================
    GrowingArena growing_arena_create(size_t initial_capacity);
    void growing_arena_free(GrowingArena *arena);
    void growing_arena_reset(GrowingArena *arena);
    size_t growing_arena_used(const GrowingArena *arena);
    size_t growing_arena_capacity(const GrowingArena *arena);
    size_t growing_arena_available(const GrowingArena *arena);
    int growing_arena_is_empty(const GrowingArena *arena);
    int growing_arena_contains(const GrowingArena *arena, const void *ptr);
    GrowingArenaMark growing_arena_mark(const GrowingArena *arena);
    void growing_arena_restore(GrowingArena *arena, GrowingArenaMark mark);
    void *growing_arena_alloc_align(GrowingArena *arena, size_t size,
                                    size_t alignment);
    void *growing_arena_alloc(GrowingArena *arena, size_t size);
    void *growing_arena_alloc_zero(GrowingArena *arena, size_t size);
    void *growing_arena_alloc_array(GrowingArena *arena, size_t count,
                                    size_t element_size);
    void *growing_arena_memdup(GrowingArena *arena, const void *src, size_t size);
    char *growing_arena_strndup(GrowingArena *arena, const char *str, size_t len);
    char *growing_arena_strdup(GrowingArena *arena, const char *str);
    // Growing arena fuctions End
    // ================================================================================================================

    // Files and folders fuctions Start
    // ================================================================================================================
    usize fds_get_file_size(const char *filepath);

    s32 fds_file_read_to_arena(const char *filepath, FixedArena *arena, SV *out_sv);

    // TODO: Implement this function!
    // s32 fds_file_read_to_growing_arena(const char *filepath, FixedArena *arena,
    // SV *out_sv);

    s32 fds_file_read_to_sb(const char *filepath, SB *out_sb);
    s32 fds_file_write_sv(const char *filepath, SV content);
    s32 fds_file_append_sv(const char *filepath, SV content);
    s32 fds_file_append_sb(const char *filepath, const SB *sb);
    s32 fds_file_write_sb(const char *filepath, const SB *sb);
    s32 fds_path_extension(SV filepath, SV *out_ext);
    s32 fds_rename(const char *oldpath, const char *newpath);
    s32 fds_file_delete(const char *filepath);
    s32 fds_dir_delete(const char *dirpath);
    // Also clears the read-only attribute on Windows.
    s32 fds_file_delete_force(const char *filepath);
    // Deletes a folder and everything inside it.
    s32 fds_dir_delete_force(const char *dirpath);

    time_t fds_get_file_mtime(const char *path);

    s32 fds_dir_create(const char *dirpath);

    s32 fds_file_exists(const char *filepath);
    s32 fds_dir_exists(const char *dirpath);

    s32 fds_dir_iter_open(const char *dirpath, FdsDirIter *iter);

    s32 fds_dir_iter_next(FdsDirIter *iter, SV *out_name, s32 *out_is_dir);

    void fds_dir_iter_close(FdsDirIter *iter);

    // Files and folders fuctions End
    // ================================================================================================================

    // INI fuctions Start
    // ================================================================================================================

    char *ini_get_temp_cstr(const IniConfig *config, const char *section,
                            const char *key, const char *default_val);
    s32 ini_get_bool(const IniConfig *config, const char *section, const char *key,
                     s32 default_val);
    f32 ini_get_float(const IniConfig *config, const char *section, const char *key,
                      f32 default_val);
    s32 ini_get_int(const IniConfig *config, const char *section, const char *key,
                    s32 default_val);
    SV ini_get_sv(const IniConfig *config, const char *section, const char *key,
                  const char *default_val);
    SV ini_get(const IniConfig *config, const char *section, const char *key);

    void ini_free(IniConfig *config);

    void ini_print(const IniConfig *config);

    // Changing values (in memory). section == NULL or "" means GLOBAL.
    // A missing section or key is created. Returns false on invalid input.
    bool ini_set(IniConfig *config, const char *section, const char *key,
                 const char *value);
    bool ini_set_int(IniConfig *config, const char *section, const char *key,
                     s32 value);
    bool ini_set_float(IniConfig *config, const char *section, const char *key,
                       f32 value);
    bool ini_set_bool(IniConfig *config, const char *section, const char *key,
                      s32 value);
    bool ini_remove(IniConfig *config, const char *section, const char *key);
    // Writes changes to the file, keeping its comments, blank lines and order.
    bool ini_save(IniConfig *config, const char *filepath);

    IniConfig ini_parse(const char *filepath);
    IniConfig ini_parse_sv(SV content);
    IniConfig ini_parse_sb(SB *content);

    // INI fuctions End
    // ================================================================================================================

    // Procs fuctions Start
    // ================================================================================================================

    // Run process and gets everything what proccess put into stdout
    s32 fds_cmd_run_Simp(const char *cmd_utf8, char **out_output);

    // Run process and gets pointer to stdout stdin stderr file descryptors
    fds_cmd_result fds_cmd_run_ext(const char *cmd_utf8);

    bool fds_run_cmd(FdsCmd *cmd, fds_cmd_result *out);

    void fds_cmd_result_free(fds_cmd_result *res);

    void fds_append_pipe_data(char **buffer, usize *len, usize *cap,
                              const char *chunk, usize chunk_size);

    char *fds_cmd_render(const StringArray *cmd);

    fds_cmd_result fds_cmd_run_sa(const StringArray *cmd);

    bool fds_cmd_run_detached(const char *cmd_utf8);

    // Async / non-blocking process API (FdsProc)
    FdsProc fds_proc_start_ex(const char *cmd_utf8, FdsProcIOMode io_mode);
    FdsProc fds_proc_start_sa_ex(const StringArray *cmd, FdsProcIOMode io_mode);
    FdsProc fds_proc_start(const char *cmd_utf8);
    FdsProc fds_proc_start_sa(const StringArray *cmd);
    bool fds_proc_is_running(FdsProc *proc);
    isize fds_proc_read_stdout(FdsProc *proc, void *buf, usize size);
    isize fds_proc_read_stderr(FdsProc *proc, void *buf, usize size);
    bool fds_proc_read_available(FdsProc *proc, SB *out_stdout, SB *out_stderr);
    isize fds_proc_write(FdsProc *proc, const void *data, usize size);
    bool fds_proc_write_str(FdsProc *proc, const char *str);
    void fds_proc_close_stdin(FdsProc *proc);
    s32 fds_proc_wait(FdsProc *proc);
    fds_cmd_result fds_proc_wait_result(FdsProc *proc);
    bool fds_proc_kill(FdsProc *proc);
    void fds_proc_close(FdsProc *proc);

    // Batch / parallel processes API (FdsProcs)
    bool fds_procs_start_ex(FdsProcs *procs, const char *cmd_utf8,
                            FdsProcIOMode io_mode);
    bool fds_procs_start_sa_ex(FdsProcs *procs, const StringArray *cmd,
                               FdsProcIOMode io_mode);
    bool fds_procs_start(FdsProcs *procs, const char *cmd_utf8);
    bool fds_procs_start_sa(FdsProcs *procs, const StringArray *cmd);
    void fds_procs_push(FdsProcs *procs, FdsProc proc);
    usize fds_procs_active_count(FdsProcs *procs);
    bool fds_procs_wait(FdsProcs *procs);
    bool fds_procs_wait_results(FdsProcs *procs, fds_cmd_result *out_results);
    isize fds_procs_wait_any(FdsProcs *procs);
    void fds_procs_kill_all(FdsProcs *procs);
    void fds_procs_free(FdsProcs *procs);

#define fds_procs_foreach(it, procs)                                 \
    for (FdsProc *it = ((procs)->count > 0) ? (procs)->items : NULL; \
         it && it < (procs)->items + (procs)->count; ++it)

#define fds_procs_foreach_running(it, procs) \
    fds_procs_foreach(it, procs) if (fds_proc_is_running(it))

    s32 fds_needs_rebuild(const char *output_path, const char *input_path);

    s32 fds_needs_rebuild_many(const char *output_path, const char *const *inputs,
                               usize input_count);

    s32 fds_mkdir_if_not_exists(const char *dirpath);
    // mkdir -p: creates `dirpath` and every missing parent. Returns 0 if the
    // directory exists afterwards. Safe to call concurrently from several threads.
    s32 fds_dir_create_all(const char *dirpath);
    // Creates every missing directory leading TO `filepath` (not the file itself).
    s32 fds_dir_create_parents(const char *filepath);
    // Writes the current working directory into `out`. Returns 0 on success.
    s32 fds_get_cwd(char *out, usize out_size);

    void fds_go_rebuild_urself(s32 argc, char **argv, const char *source_path);

    // Path fuctions Start
    // ================================================================================================================
    // Paths are UTF-8. A path is stored as components, separators are added only
    // when it is formatted for a platform. Free every FdsPath with fds_path_free.

#define FDS_PATH_NAME_MAX 255      // POSIX: bytes, Windows: UTF-16 units
#define FDS_PATH_POSIX_MAX 4096    // bytes, including '\0'
#define FDS_PATH_WINDOWS_MAX 32767 // UTF-16 units, including '\0'

    typedef enum
    {
        FDS_PATH_NATIVE = 0, // the platform the program was compiled for
        FDS_PATH_POSIX,      // only '/' separates
        FDS_PATH_WINDOWS     // '\' and '/' separate, output uses '\'
    } FdsPathStyle;

    typedef enum
    {
        FDS_PATH_RELATIVE = 0,   // a/b
        FDS_PATH_ROOTED,         // /a/b      (Windows: \a\b on the current drive)
        FDS_PATH_DRIVE_RELATIVE, // C:a
        FDS_PATH_DRIVE_ABSOLUTE, // C:\a
        FDS_PATH_UNC             // \\server\share\a
    } FdsPathKind;

    typedef enum
    {
        FDS_PATH_OK = 0,
        FDS_PATH_ERR_EMPTY,
        FDS_PATH_ERR_NOMEM,
        FDS_PATH_ERR_BAD_UNC,     // \\server without a share, and similar
        FDS_PATH_ERR_UNSUPPORTED, // \\?\ and \\.\ prefixes
        FDS_PATH_ERR_BAD_KIND,    // C:\ or UNC checked as a POSIX path
        FDS_PATH_ERR_BAD_CHAR,
        FDS_PATH_ERR_RESERVED_NAME, // CON, NUL, COM1 ...
        FDS_PATH_ERR_TRAILING,      // Windows: name ends with '.' or ' '
        FDS_PATH_ERR_TOO_LONG
    } FdsPathError;

    typedef struct
    {
        StringArray parts; // for UNC: parts[0] = server, parts[1] = share
        FdsPathKind kind;
        char drive; // 'A'..'Z' for drive paths, otherwise 0
    } FdsPath;

    // `out` is overwritten: pass an empty or already freed FdsPath.
    // On error `out` stays empty. Characters are checked by fds_path_validate.
    FdsPathError fds_path_parse(FdsPath *out, const char *str, FdsPathStyle style);
    void fds_path_free(FdsPath *p);

    bool fds_path_copy(FdsPath *dst, const FdsPath *src);

    FdsPathError fds_path_validate(const FdsPath *p, FdsPathStyle style);
    FdsPathError fds_path_check(const char *str, FdsPathStyle style); // parse + validate
    const char *fds_path_error_str(FdsPathError err);

    // Returns a new string (release via fds_free), or NULL if the path cannot be
    // written in this style (e.g. C:\ as POSIX) or on allocation failure.
    char *fds_path_format(const FdsPath *p, FdsPathStyle style);

    bool fds_path_push(FdsPath *p, const char *name);      // one component
    bool fds_path_join(FdsPath *dst, const FdsPath *tail); // tail must be relative
    bool fds_path_pop(FdsPath *p);                         // never removes the root
    void fds_path_normalize(FdsPath *p);                   // lexical "." and ".."
    bool fds_path_is_absolute(const FdsPath *p, FdsPathStyle style);
    const char *fds_path_filename(const FdsPath *p); // NULL if there is none
    // Path fuctions End
    // ================================================================================================================

    //=======================================================
    //                       Hash
    //=======================================================
    // Non-cryptographic hashes for hash tables, caches and checksums of
    // in-memory data. Not for passwords or anything an attacker controls.
    // Results are identical on every platform (little-endian reads).

    typedef enum
    {
        FDS_HASH_XXH3_64 = 0,
        FDS_HASH_XXH64,
        FDS_HASH_FNV1A_64,
        FDS_HASH_WYHASH
    } FdsHashAlgorithm;

    typedef struct
    {
        FdsHashAlgorithm algorithm;
        u64 seed;
    } FdsHash;

    // Initialize hasher with selected algorithm and seed.
    // FNV-1a: seed 0 selects the standard FNV offset basis.
    bool fds_hash_init(FdsHash *hash, FdsHashAlgorithm algorithm, u64 seed);

    // Hash arbitrary memory block.
    u64 fds_hash_data(const FdsHash *hash, const void *data, usize size);

    // Hash StringView.
    u64 fds_hash_sv(const FdsHash *hash, SV sv);

    // Hash null-terminated C string. The terminating '\0' is not included.
    u64 fds_hash_cstr(const FdsHash *hash, const char *str);

    //=======================================================
    //                       Random
    //=======================================================
    // Xorshift32. Small, fast, deterministic for a given seed. Not suitable for
    // cryptography. The state must never be 0.

    typedef struct
    {
        u32 state;
    } FdsRng;

    // "Sloppy" helpers are the same generator with float conveniences for
    // gameplay code (jitter, bell curves, tolerant comparisons).
    typedef FdsRng SloppyRNG;

    FdsRng fds_rng_init(u32 seed); // seed must not be 0
    u32 fds_rng_u32(FdsRng *rng);
    f32 fds_rng_f32(FdsRng *rng);                              // [0.0f, 1.0f)
    s32 fds_rng_rangei(FdsRng *rng, s32 min_val, s32 max_val); // both inclusive
    f32 fds_rng_rangef(FdsRng *rng, f32 min_val, f32 max_val); // [min, max)
    bool fds_rng_bool(FdsRng *rng);
    bool fds_rng_chance(FdsRng *rng, f32 probability); // probability [0.0f, 1.0f]

    SloppyRNG sloppy_rng_init(u32 seed); // seed 0 is replaced by a default
    u32 sloppy_rng_next(SloppyRNG *rng);
    f32 sloppy_rand01(SloppyRNG *rng);
    f32 sloppy_rand_range(SloppyRNG *rng, f32 min, f32 max);
    f32 sloppy_rand_bell(SloppyRNG *rng, f32 min, f32 max);
    f32 sloppy_jitter(SloppyRNG *rng, f32 val, f32 amount);
    bool sloppy_chance(SloppyRNG *rng, f32 probability);

    f32 sloppy_snap(f32 val, f32 step);
    s32 sloppy_sign(f32 val, f32 deadzone);
    bool sloppy_between(f32 val, f32 min, f32 max, f32 margin);
    bool sloppy_eq_rel(f32 a, f32 b, f32 rel_eps);
    bool sloppy_eq(f32 a, f32 b, f32 max_diff);

    //=======================================================
    //                 Environment variables
    //=======================================================
    // All returned strings are allocated with the FDS allocator and must be
    // released with fds_free(). Strings are UTF-8 on every platform.
    // Like getenv/setenv themselves these are not thread-safe against each other.

    char *fds_env_get(const char *name); // NULL if not set
    bool fds_env_set(const char *name, const char *value);
    bool fds_env_unset(const char *name);

    // Expands $VAR, ${VAR} and %VAR% on every platform.
    // Unknown variables remain unchanged.
    char *fds_env_expand(const char *str);

    // .env loader: KEY=value, `export KEY=value`, '#' comments, 'single' and
    // "double" quotes (with \n \r \t \\ \" \$ escapes in double quotes).
    // The file is parsed completely first: on a syntax error nothing is applied.
    // Default: existing process variables are not overwritten.
    bool fds_env_load(const char *filepath);
    bool fds_env_load_ex(const char *filepath, bool overwrite_existing);

    // Standard user directories (no trailing separator, NULL on failure).
    //   Windows: %USERPROFILE%, %APPDATA%, %LOCALAPPDATA%, GetTempPath
    //   macOS:   ~, ~/Library/Application Support, ~/Library/Caches, $TMPDIR
    //   Linux:   ~, $XDG_CONFIG_HOME or ~/.config, $XDG_CACHE_HOME or ~/.cache, $TMPDIR
    char *fds_get_user_home(void);
    char *fds_get_user_config_dir(void);
    char *fds_get_user_cache_dir(void);
    char *fds_get_temp_dir(void);
    char *fds_get_cwd_str(void);
    //=======================================================
    //          FdsPath <-> files, folders, environment
    //=======================================================
    // Thin wrappers: the path is formatted for the current platform and handed to
    // the plain `const char *` function. They return what that function returns
    // (0 = success / "exists"), or 1 / false / 0 if the path cannot be formatted.

    // String helpers for code that does not need an FdsPath object.
    // fds_path_clean: collapses repeated and trailing separators ("a//b/" -> "a/b").
    // fds_path_join_str: tail must be relative. Both return NULL on failure and
    // must be released with fds_free().
    char *fds_path_clean(const char *str, FdsPathStyle style);
    char *fds_path_join_str(const char *base, const char *tail);

    s32 fds_path_cwd(FdsPath *out); // 0 on success
    // Prepends the current directory to a relative path. Does not normalize.
    bool fds_path_make_absolute(FdsPath *p);

    bool fds_path_user_home(FdsPath *out);
    bool fds_path_user_config_dir(FdsPath *out);
    bool fds_path_user_cache_dir(FdsPath *out);
    bool fds_path_temp_dir(FdsPath *out);

    s32 fds_path_file_exists(const FdsPath *p);
    s32 fds_path_dir_exists(const FdsPath *p);
    s32 fds_path_dir_create(const FdsPath *p);
    s32 fds_path_dir_create_all(const FdsPath *p);
    s32 fds_path_dir_create_parents(const FdsPath *p);
    s32 fds_path_file_delete(const FdsPath *p);
    s32 fds_path_dir_delete_force(const FdsPath *p);
    s32 fds_path_rename(const FdsPath *from, const FdsPath *to);
    time_t fds_path_mtime(const FdsPath *p);
    usize fds_path_file_size(const FdsPath *p);
    bool fds_path_read_bytes(const FdsPath *p, void **out_buf, usize *out_size);

    // Procs fuctions End
    // ================================================================================================================

#ifndef FDS_MALLOC
#define FDS_CALLOC(a, p) fds_calloc((a), (p))
#define FDS_MALLOC(sz) fds_alloc(sz)
#define FDS_REALLOC(ptr, sz) fds_realloc(ptr, sz)
#define FDS_FREE(ptr) fds_free((ptr))
#endif

#ifndef FDS_REBUILD_CC
#ifdef _WIN32
#define FDS_REBUILD_CC "gcc"
#else
#define FDS_REBUILD_CC "cc"
#endif
#endif

#ifndef FDS_REBUILD_CFLAGS
#define FDS_REBUILD_CFLAGS "-g"
#endif

#define FDS_REBUILD_YOURSELF(argc, argv) \
    fds_go_rebuild_urself((argc), (argv), __FILE__)

    // typedef StringArray FdsCmd;

#define fds_cmd_append(cmd, str) sa_push((cmd), (str))
#define fds_cmd_append_many(cmd, ...) sa_pushm((cmd), __VA_ARGS__)
#define fds_cmd_free(cmd) sa_free((cmd))

    static inline void _fds_auto_cleanup(void *p)
    {
        void **ptr_to_handle = (void **)p;
        if (ptr_to_handle && *ptr_to_handle)
        {
            fds_free(*ptr_to_handle);
            *ptr_to_handle = NULL;
        }
    }

#if defined(__GNUC__) || defined(__clang__)
#define fds_auto __attribute__((cleanup(_fds_auto_cleanup)))
#define fds_steal(ptr)                \
    ({                                \
        __typeof__(ptr) _tmp = (ptr); \
        (ptr) = NULL;                 \
        _tmp;                         \
    })
#endif

    void temp_arena_destroy(void);
    void temp_arena_restore_mark(FixedArenaMark *mark);
    char *temp_arena_sprintf(FixedArena *arena, const char *fmt, ...) FDS_PRINTF_FMT(2, 3);
    void temp_arena_reset(void);
    FixedArena *temp_arena_get(void);
    void _temp_arena_thread_cleanup(s32 *dummy);

    //=======================================================
    //                       Threads
    //=======================================================
    // Native threads on top of pthreads (POSIX) / Win32 (_beginthreadex, SRWLOCK,
    // CONDITION_VARIABLE). No heap allocation inside primitives, so they are safe
    // to create in one thread and use / destroy in another.
    //
    // IMPORTANT (allocator): the default fds_allocator is THREAD-LOCAL. Memory
    // from FDS_MALLOC / fds_alloc must be freed by the thread that allocated it.
    // Pass data to a worker through the `arg` struct that the creator owns, and
    // let the creator free it after fds_thread_join().

    typedef s32 (*FdsThreadFn)(void *arg);

#ifdef _WIN32
    typedef struct
    {
        uptr handle;
        bool is_valid;
    } FdsThread;
    typedef struct
    {
        void *srw; /* SRWLOCK */
    } FdsMutex;
    typedef struct
    {
        void *cv; /* CONDITION_VARIABLE */
    } FdsCond;
#define FDS_MUTEX_INIT {0}
#define FDS_COND_INIT {0}
#else
typedef struct
{
    pthread_t handle;
    bool is_valid;
} FdsThread;
typedef struct
{
    pthread_mutex_t m;
} FdsMutex;
typedef struct
{
    pthread_cond_t c;
} FdsCond;
#define FDS_MUTEX_INIT {PTHREAD_MUTEX_INITIALIZER}
#define FDS_COND_INIT {PTHREAD_COND_INITIALIZER}
#endif

    typedef struct
    {
        usize stack_size;    // 0 = system default
        bool keep_allocator; // true: do NOT destroy the thread's default allocator
        // on exit (it then lives until process exit).
        fds_allocator *handoff_allocator; // if set: on exit, move everything the
        // thread still holds into this allocator instead of
        // freeing it (see fds_allocator_transfer_all)
        usize temp_arena_size; // 0 = FDS_THREAD_TEMP_ARENA_SIZE
    } FdsThreadOpts;

    typedef struct
    {
        s32 state; // 0 = not started, 1 = running, 2 = done
    } FdsOnce;
#define FDS_ONCE_INIT {0}

    // ---- Thread lifecycle ----
    // Starts fn(arg) in a new thread. Returns false on failure.
    // The thread's temp arena and default allocator are cleaned up automatically
    // when fn returns, so TEMP_THREAD_SCOPE() is not needed inside workers.
    bool fds_thread_create(FdsThread *t, FdsThreadFn fn, void *arg);
    bool fds_thread_create_ex(FdsThread *t, FdsThreadFn fn, void *arg,
                              const FdsThreadOpts *opts);
    // Waits for the thread; out_exit_code may be NULL.
    bool fds_thread_join(FdsThread *t, s32 *out_exit_code);
    // Lets the thread run on its own; it can no longer be joined.
    bool fds_thread_detach(FdsThread *t);
    u64 fds_thread_self_id(void);
    void fds_thread_yield(void);
    s32 fds_cpu_count(void);

    // ---- Mutex ----
    // Non-recursive. Static init: FdsMutex m = FDS_MUTEX_INIT;
    void fds_mutex_init(FdsMutex *m);
    void fds_mutex_destroy(FdsMutex *m);
    void fds_mutex_lock(FdsMutex *m);
    bool fds_mutex_trylock(FdsMutex *m);
    void fds_mutex_unlock(FdsMutex *m);

    // ---- Condition variable ----
    // Spurious wakeups are possible: always wait in a `while (!condition)` loop.
    // Static init: FdsCond c = FDS_COND_INIT;
    void fds_cond_init(FdsCond *c);
    void fds_cond_destroy(FdsCond *c);
    void fds_cond_wait(FdsCond *c, FdsMutex *m);
    // Returns true if signaled, false on timeout.
    bool fds_cond_timedwait(FdsCond *c, FdsMutex *m, u32 timeout_ms);
    void fds_cond_signal(FdsCond *c);
    void fds_cond_broadcast(FdsCond *c);

    // ---- Once ----
    // Runs fn exactly once even if called from many threads; the others wait
    // until it has finished.
    void fds_once(FdsOnce *once, void (*fn)(void));

    // ---- Scoped lock (like TEMP_SCOPE) ----
    // { FDS_LOCK_SCOPE(&m); ... }  // unlocked automatically at end of the scope
    static inline FdsMutex *_fds_lock_guard_acquire(FdsMutex *m)
    {
        fds_mutex_lock(m);
        return m;
    }
    static inline void _fds_lock_guard_release(FdsMutex **m)
    {
        if (m && *m)
            fds_mutex_unlock(*m);
    }
#define FDS_CAT_(a, b) a##b
#define FDS_CAT(a, b) FDS_CAT_(a, b)
#define FDS_LOCK_SCOPE(mtx)                                 \
    FdsMutex *FDS_CAT(_fds_lock_guard_, __LINE__)           \
        __attribute__((cleanup(_fds_lock_guard_release))) = \
            _fds_lock_guard_acquire(mtx)

    // ---- Atomics (sequentially consistent; GCC/Clang __atomic builtins) ----
    static inline s32 fds_atomic_load_s32(const s32 *p)
    {
        return __atomic_load_n(p, __ATOMIC_SEQ_CST);
    }
    static inline void fds_atomic_store_s32(s32 *p, s32 v)
    {
        __atomic_store_n(p, v, __ATOMIC_SEQ_CST);
    }
    // Returns the value BEFORE the addition.
    static inline s32 fds_atomic_add_s32(s32 *p, s32 v)
    {
        return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST);
    }
    // If *p == expected, sets *p = desired and returns true.
    static inline bool fds_atomic_cas_s32(s32 *p, s32 expected, s32 desired)
    {
        return __atomic_compare_exchange_n(p, &expected, desired, false,
                                           __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    }
    static inline s64 fds_atomic_load_s64(const s64 *p)
    {
        return __atomic_load_n(p, __ATOMIC_SEQ_CST);
    }
    static inline void fds_atomic_store_s64(s64 *p, s64 v)
    {
        __atomic_store_n(p, v, __ATOMIC_SEQ_CST);
    }
    static inline s64 fds_atomic_add_s64(s64 *p, s64 v)
    {
        return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST);
    }
    static inline bool fds_atomic_cas_s64(s64 *p, s64 expected, s64 desired)
    {
        return __atomic_compare_exchange_n(p, &expected, desired, false,
                                           __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    }

    // Frees the calling thread's default allocator and resets it. Called
    // automatically at the end of every thread started by fds_thread_create.
    void fds_allocator_thread_cleanup(void);

    s32 fds_user_main(StringArray args);

// Start of implementation!!!
#ifdef FDS_IMPL

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>

#ifdef _WIN32
#define NOGDI
#define WIN32_LEAN_AND_MEAN

#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#define LoadImage Win32LoadImage
#define DrawText Win32DrawText
#define DrawTextEx Win32DrawTextEx

#include <windows.h>
#include <process.h>

#undef CloseWindow
#undef ShowCursor
#undef LoadImage
#undef DrawText
#undef DrawTextEx

#include <io.h>
#include <shellapi.h>
#include <time.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#endif

/////////////////////////////////////////////////////////////
/////////////        GLOBALS                  ///////////////
/////////////////////////////////////////////////////////////
#ifdef _WIN32
    static f64 fds_g_timer_frequency = 0.0;
#endif

    int _argc;
    char **_argv;

    static const char EMPTY_STR[] = "";

    FDS_THREAD_LOCAL FixedArena temp_arena_instance = zero;
    FDS_THREAD_LOCAL s32 temp_arena_initialized = 0;
    FDS_THREAD_LOCAL usize temp_arena_capacity = 0; /* 0 = TEMP_ARENA_SIZE */

    FDS_THREAD_LOCAL __attribute__((unused)) static FdsConsole console = {
        .log = impl_log,
        .info = impl_info,
        .warn = impl_warn,
        .error = impl_error,
        .debug = impl_debug,
        .newline = impl_newline,
        .setLevel = impl_set_level,
        .setFile = impl_set_file};
    typedef struct
    {
        int indent_level;
        fds_log_level min_level;

        FILE *log_file;
    } FdsLoggerState;
    FDS_THREAD_LOCAL FdsLoggerState g_state = {
        .indent_level = 0, .min_level = FINFO, .log_file = NULL};

#ifndef NO_FAKEMAIN

    int main(int argc, char **argv)
    {
        // fds_cli_init(&argc, &argv);
        StringArray args;

        _argc = argc;
        _argv = argv;

        sa_new(&args, argc);

        for (s32 i = 0; i < argc; i++)
        {
            sa_push(&args, argv[i]);
        }

        s32 exit_code = fds_user_main(args);
        if (exit_code == 69)
            fds_log(FWARN, "Good joke!");

        sa_free(&args);

        // fds_free(argv);

        if (temp_arena_initialized)
            temp_arena_destroy();
#ifdef DEBUG_MEM
        fds_allocator_print_stats(fds_allocator_current());
#endif
        fds_allocator_destroy(fds_allocator_current());

        return exit_code;
    }

#define main(args_var) fds_user_main(StringArray args_var)
#endif

    /////////////////////////////////////////////////////////////
    /////////////        GLOBALS END                  ///////////
    /////////////////////////////////////////////////////////////

    s32 safe_add(usize a, usize b, usize *res)
    {
        if (a > SIZE_MAX - b)
            return 0;
        *res = a + b;
        return 1;
    }

    const char *fds_shift_args(s32 *argc, char ***argv)
    {
        if (!argc || !argv || *argc <= 0 || !*argv)
            return NULL;
        const char *result = (*argv)[0];
        (*argc)--;
        (*argv)++;
        return result;
    }

    // Loging functions Start
    // ================================================================================================================

    bool fds_should_use_color(FILE *stream)
    {
        return FDS_ISATTY(FDS_FILENO(stream)) != 0;
    }

    void fds_log_impl(fds_log_level level, const char *file, s32 line,
                      const char *func, const char *fmt, ...)
    {
        const char *prefix = "";
        const char *color = "";
        const char *reset = "";
        const char *meta_color = "";
        FILE *stream = stdout;

        switch (level)
        {
        case FINFO:
            prefix = "[INFO] ";
            color = "\x1b[32m";
            break;
        case FWARN:
            prefix = "[WARN] ";
            color = "\x1b[33m";
            break;
        case FERROR:
            prefix = "[ERROR]";
            color = "\x1b[31m";
            stream = stderr;
            break;
        case FFATAL:
            prefix = "[FATAL]";
            color = "\x1b[35m";
            stream = stderr;
            break;
        case FDEBUG:
            prefix = "[DEBUG]";
            color = "\x1b[38m";
            stream = stderr;
            break;
        }

        if (fds_should_use_color(stream))
        {
            reset = "\x1b[0m";
            meta_color = "\x1b[90m";
        }
        else
        {
            color = "";
            reset = "";
            meta_color = "";
        }
#ifdef SHORT_LOG
        (void)line;
        (void)func;
        (void)file;
        fprintf(stream, "%s%s%s%s:%s", color, prefix, reset, meta_color, reset);
#else
        fprintf(stream, "%s%s%s %s%s:%d:%s:%s ", color, prefix, reset, meta_color,
                file, line, func, reset);
#endif
        va_list args;
        va_start(args, fmt);
        vfprintf(stream, fmt, args);
        va_end(args);

        fprintf(stream, "\n");
        fflush(stream);

        if (level == FFATAL)
        {
            exit(69);
        }
    }

    // Advanced logger functions
    void core_log(fds_log_level level, const char *level_str,
                  const char *base_color, const char *fmt, va_list args)
    {
        if (level < g_state.min_level)
            return;
        const char *color = base_color;
        const char *reset = "";
        const char *meta_color = "";
        FILE *stream = stdout;

        if (fds_should_use_color(stream))
        {
            reset = "\x1b[0m";
            meta_color = "\x1b[90m";
        }
        else
        {
            color = "";
            reset = "";
            meta_color = "";
        }

        va_list args_copy;
        va_copy(args_copy, args);
        int len = vsnprintf(NULL, 0, fmt, args_copy);
        va_end(args_copy);
        FixedArenaMark mark = temp_mark();
        char *msg = (char *)fixed_arena_alloc(temp_arena_get(), len + 1);
        vsnprintf(msg, len + 1, fmt, args);

        while (len > 0 && (msg[len - 1] == '\n' || msg[len - 1] == '\r'))
        {
            msg[--len] = '\0';
        }

        time_t t = time(NULL);
        struct tm tm_info = *localtime(&t);

        print_indent(meta_color, reset);
        printf("%s[%02d:%02d:%02d] [%s]%s ", meta_color, tm_info.tm_hour,
               tm_info.tm_min, tm_info.tm_sec, level_str, reset);
        printf("%s%s%s\n", color, msg, reset);

        if (g_state.log_file)
        {
            fprintf(g_state.log_file, "[%02d:%02d:%02d] [%s] %s\n", tm_info.tm_hour,
                    tm_info.tm_min, tm_info.tm_sec, level_str, msg);
            fflush(g_state.log_file);
        }
        temp_restore(mark);
    }

    void impl_log(const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        core_log(FINFO, "LOG", CLR_CYAN, fmt, args);
        va_end(args);
    }

    void impl_info(const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        core_log(FINFO, "INFO", CLR_BLUE, fmt, args);
        va_end(args);
    }

    void impl_warn(const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        core_log(FWARN, "WARN", CLR_YELLOW, fmt, args);
        va_end(args);
    }

    void impl_error(const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        core_log(FERROR, "ERROR", CLR_RED, fmt, args);
        va_end(args);
    }

    void impl_debug(const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        core_log(FDEBUG, "DEBUG", CLR_GRAY, fmt, args);
        va_end(args);
    }

    void impl_set_level(fds_log_level level) { g_state.min_level = level; }
    void impl_set_file(const char *path)
    {
        if (g_state.log_file)
            fclose(g_state.log_file);
        g_state.log_file = fopen(path, "w");
    }
    void impl_newline(void) { printf("\n"); }

    void print_indent(const char *meta_color, const char *reset)
    {
        for (int i = 0; i < g_state.indent_level; i++)
            printf("%s│%s  ", meta_color, reset);
    }

    // Loging functions End
    // ================================================================================================================

    // Console utils functions Start
    // ================================================================================================================

#ifdef _WIN32
    wchar_t *fds_internal_utf8_to_utf16(const char *utf8_str)
    {
        if (!utf8_str)
            return NULL;

        s32 len = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, NULL, 0);
        if (len <= 0)
            return NULL;

        wchar_t *wstr = (wchar_t *)FDS_MALLOC(len * sizeof(wchar_t));
        if (!wstr)
            return NULL;

        MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, wstr, len);
        return wstr;
    }

    char *fds_internal_utf16_to_utf8(const wchar_t *utf16_str)
    {
        if (!utf16_str)
            return NULL;

        s32 len = WideCharToMultiByte(CP_UTF8, 0, utf16_str, -1, NULL, 0, NULL, NULL);
        if (len <= 0)
            return NULL;

        char *str = (char *)FDS_MALLOC(len);
        if (!str)
            return NULL;

        WideCharToMultiByte(CP_UTF8, 0, utf16_str, -1, str, len, NULL, NULL);
        return str;
    }
#endif

    void fds_cli_init(s32 *argc, char ***argv)
    {
#ifdef _WIN32
        SetConsoleOutputCP(65001);
        SetConsoleCP(65001);

        s32 wargc = 0;
        wchar_t **wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
        if (!wargv)
            return;

        char **utf8_argv = (char **)FDS_MALLOC(sizeof(char *) * (wargc + 1));

        for (s32 i = 0; i < wargc; i++)
        {

            s32 size_needed =
                WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);

            char *utf8_str = (char *)FDS_MALLOC(size_needed);
            WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, utf8_str, size_needed, NULL,
                                NULL);

            utf8_argv[i] = utf8_str;
        }
        utf8_argv[wargc] = NULL;

        LocalFree(wargv);

        *argc = wargc;
        *argv = utf8_argv;
#else
        (void)argc;
        (void)argv;
#endif
    }
    usize utf8_strlen(const char *s)
    {
        usize count = 0;
        while (*s)
        {
            // Skip continuation bytes (0x80 to 0xBF)
            if ((*s & 0xC0) != 0x80)
            {
                count++;
            }
            s++;
        }
        return count;
    }
    // Console utils functions End
    // ================================================================================================================

    // Procs functions Start
    // ================================================================================================================

    void fds_append_pipe_data(char **buffer, usize *len, usize *cap,
                              const char *chunk, usize chunk_size)
    {
        if (*len + chunk_size + 1 > *cap)
        {
            *cap = (*cap == 0) ? 1024 : (*cap * 2) + chunk_size;
            char *new_buf = (char *)FDS_REALLOC(*buffer, *cap);
            if (new_buf)
            {
                *buffer = new_buf;
            }
            else
            {
                fds_log(FFATAL, "Out of memory! By more memory!!!");
            }
        }
        memcpy(*buffer + *len, chunk, chunk_size);
        *len += chunk_size;
        (*buffer)[*len] = '\0';
    }

    void fds_cmd_result_free(fds_cmd_result *res)
    {
        if (res->stdout_data)
            FDS_FREE(res->stdout_data);
        if (res->stderr_data)
            FDS_FREE(res->stderr_data);
        res->stdout_data = NULL;
        res->stderr_data = NULL;
        res->stderr_len = 0;
        res->stdout_len = 0;
        res->exit_code = -1;
    }

    fds_cmd_result fds_cmd_run_ext(const char *cmd_utf8)
    {
        fds_cmd_result res = zero;
        // Initialize the buffers with empty strings so printf calls are always safe.
        res.stdout_data = (char *)FDS_CALLOC(1, 1);
        res.stderr_data = (char *)FDS_CALLOC(1, 1);

        usize out_cap = 1, err_cap = 1;

#ifdef _WIN32
        SECURITY_ATTRIBUTES sa = zero;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;

        HANDLE out_rd, out_wr, err_rd, err_wr;
        // Create pipes for stdout and stderr
        if (!CreatePipe(&out_rd, &out_wr, &sa, 0))
            return res;
        SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT,
                             0); // read end of the pipe should not be inherited by the child process

        if (!CreatePipe(&err_rd, &err_wr, &sa, 0))
        {
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            return res;
        }
        SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdOutput = out_wr;
        si.hStdError = err_wr;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi = zero;

        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
        {
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return res;
        }

        if (!CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        {
            FDS_FREE(wcmd);
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return res;
        }
        FDS_FREE(wcmd);

        CloseHandle(out_wr);
        CloseHandle(err_wr);

        res.success = true;
        bool out_open = true, err_open = true;

        //(Deadlock Prevention)
        while (out_open || err_open)
        {
            bool data_read = false;
            DWORD avail = 0, bytes_read = 0;
            char chunk[4096];

            if (out_open && PeekNamedPipe(out_rd, NULL, 0, NULL, &avail, NULL) &&
                avail > 0)
            {
                if (ReadFile(out_rd, chunk, sizeof(chunk), &bytes_read, NULL) &&
                    bytes_read > 0)
                {
                    fds_append_pipe_data(&res.stdout_data, &res.stdout_len, &out_cap, chunk,
                                         bytes_read);
                    data_read = true;
                }
                else
                {
                    out_open = false;
                }
            }
            else if (out_open && !avail)
            {
                // Check if the pipe is still open; if not, mark it as closed
                if (!PeekNamedPipe(out_rd, NULL, 0, NULL, &avail, NULL))
                    out_open = false;
            }

            if (err_open && PeekNamedPipe(err_rd, NULL, 0, NULL, &avail, NULL) &&
                avail > 0)
            {
                if (ReadFile(err_rd, chunk, sizeof(chunk), &bytes_read, NULL) &&
                    bytes_read > 0)
                {
                    fds_append_pipe_data(&res.stderr_data, &res.stderr_len, &err_cap, chunk,
                                         bytes_read);
                    data_read = true;
                }
                else
                {
                    err_open = false;
                }
            }
            else if (err_open && !avail)
            {
                if (!PeekNamedPipe(err_rd, NULL, 0, NULL, &avail, NULL))
                    err_open = false;
            }

            // Avoid burning 100% CPU in the loop when the process writes nothing
            if (!data_read && (out_open || err_open))
                Sleep(1);
        }

        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exit_code;
        GetExitCodeProcess(pi.hProcess, &exit_code);
        res.exit_code = exit_code;

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(out_rd);
        CloseHandle(err_rd);

#else
        // POSIX
        s32 out_pipe[2], err_pipe[2];
        if (pipe(out_pipe) == -1 || pipe(err_pipe) == -1)
            return res;

        pid_t pid = fork();
        if (pid < 0)
            return res;

        if (pid == 0)
        { // Child
            dup2(out_pipe[1], STDOUT_FILENO);
            dup2(err_pipe[1], STDERR_FILENO);
            close(out_pipe[0]);
            close(out_pipe[1]);
            close(err_pipe[0]);
            close(err_pipe[1]);

            execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
            _exit(127);
        }

        // Parent
        close(out_pipe[1]);
        close(err_pipe[1]);
        res.success = true;

        struct pollfd pfd[2];
        pfd[0].fd = out_pipe[0];
        pfd[0].events = POLLIN;
        pfd[1].fd = err_pipe[0];
        pfd[1].events = POLLIN;

        while (pfd[0].fd != -1 || pfd[1].fd != -1)
        {
            if (poll(pfd, 2, -1) < 0)
                break;

            char chunk[4096];

            for (s32 i = 0; i < 2; i++)
            {
                if (pfd[i].fd != -1 && (pfd[i].revents & POLLIN))
                {
                    ssize_t bytes = read(pfd[i].fd, chunk, sizeof(chunk));
                    if (bytes > 0)
                    {
                        if (i == 0)
                            fds_append_pipe_data(&res.stdout_data, &res.stdout_len, &out_cap,
                                                 chunk, bytes);
                        else
                            fds_append_pipe_data(&res.stderr_data, &res.stderr_len, &err_cap,
                                                 chunk, bytes);
                    }
                    else
                    {
                        close(pfd[i].fd);
                        pfd[i].fd = -1; // EOF
                    }
                }
                else if (pfd[i].fd != -1 && (pfd[i].revents & (POLLHUP | POLLERR)))
                {
                    close(pfd[i].fd);
                    pfd[i].fd = -1;
                }
            }
        }

        s32 status;
        waitpid(pid, &status, 0);
        if (WIFEXITED(status))
        {
            res.exit_code = WEXITSTATUS(status);
        }
        else
        {
            res.exit_code = -1;
        }
#endif

        return res;
    }
    bool fds_run_cmd(FdsCmd *cmd, fds_cmd_result *out)
    {
        char *line = fds_cmd_render(cmd);
        sa_free(cmd);
        if (!line)
            return false;
        *out = fds_cmd_run_ext(line);
        FDS_FREE(line);
        return true;
    }
    s32 fds_cmd_run_Simp(const char *cmd_utf8, char **out_output)
    {
        FILE *pipe = NULL;

#ifdef _WIN32
        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
            return -1;

        // "rt" - read text mode ( \r\n у \n)
        pipe = _wpopen(wcmd, L"rt");
#else
        // Works native on POSIX systems, but does not support UTF-8 commands on Windows.
        pipe = popen(cmd_utf8, "r");
#endif

        if (!pipe)
        {
#ifdef _WIN32
            FDS_FREE(wcmd);
#endif
            if (out_output)
                *out_output = NULL;
            return -1;
        }

        // If user wants to capture the output, we read it into a dynamically allocated buffer.
        if (out_output)
        {
            usize capacity = 1024;
            usize size = 0;
            char *buffer = (char *)FDS_MALLOC(capacity);

            if (buffer)
            {
                buffer[0] = '\0';
                char chunk[256];

                // Read by chunks to avoid buffer overflow and to handle large outputs.
                while (fgets(chunk, sizeof(chunk), pipe) != NULL)
                {
                    usize chunk_len = strlen(chunk);

                    // Extend buffer if needed
                    if (size + chunk_len + 1 > capacity)
                    {
                        capacity = capacity * 2 + chunk_len;
                        char *new_buf = (char *)FDS_REALLOC(buffer, capacity);
                        if (!new_buf)
                            break; // Handle memory allocation failure gracefully
                        buffer = new_buf;
                    }

                    strcpy(buffer + size, chunk);
                    size += chunk_len;
                }
            }
            *out_output = buffer;
        }
        else
        {
            char dump[256];
            while (fgets(dump, sizeof(dump), pipe) != NULL)
            {
            }
        }
#ifdef _WIN32
        FDS_FREE(wcmd);
#endif
// Close pipe and return the exit code of the command. On Windows, _pclose returns the exit code directly. On POSIX, pclose returns a status that needs to be unpacked using WEXITSTATUS.
#ifdef _WIN32
        return _pclose(pipe);
#else
        // pclose на POSIX
        s32 status = pclose(pipe);
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    }

    // ============================================================================
    // Async / Non-blocking FdsProc implementation
    // ============================================================================

#ifndef _WIN32
    static void fds_proc_set_nonblock_posix(s32 fd)
    {
        s32 flags = fcntl(fd, F_GETFL, 0);
        if (flags != -1)
        {
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }
    }

    static isize fds_proc_read_pipe_posix(uptr *fd_ptr, bool *is_open, void *buf,
                                          usize size)
    {
        if (!*is_open)
            return -1;
        if (!buf || size == 0)
            return 0;

        s32 fd = (s32)(*fd_ptr);
        ssize_t n;
        do
        {
            n = read(fd, buf, size);
        } while (n == -1 && errno == EINTR);

        if (n > 0)
            return (isize)n;

        if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return 0;

        close(fd);
        *fd_ptr = 0;
        *is_open = false;
        return -1;
    }
#else
    static isize fds_proc_read_pipe_win(uptr *pipe_ptr, bool *is_open, void *buf,
                                        usize size)
    {
        if (!*is_open)
            return -1;
        if (!buf || size == 0)
            return 0;

        HANDLE h = (HANDLE)(*pipe_ptr);
        DWORD avail = 0;
        if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL))
        {
            CloseHandle(h);
            *pipe_ptr = 0;
            *is_open = false;
            return -1;
        }

        if (avail == 0)
            return 0;

        usize max_chunk = size < (usize)avail ? size : (usize)avail;
        if (max_chunk > 0x7FFFFFFFU)
            max_chunk = 0x7FFFFFFFU;

        DWORD bytes_read = 0;
        if (!ReadFile(h, buf, (DWORD)max_chunk, &bytes_read, NULL) ||
            bytes_read == 0)
        {
            CloseHandle(h);
            *pipe_ptr = 0;
            *is_open = false;
            return -1;
        }

        return (isize)bytes_read;
    }
#endif

    FdsProc fds_proc_start_ex(const char *cmd_utf8, FdsProcIOMode io_mode)
    {
        FdsProc proc = zero;
        proc.exit_code = -1;
        if (!cmd_utf8 || !cmd_utf8[0])
            return proc;

#ifdef _WIN32
        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
            return proc;

        if (io_mode == FDS_PROC_INHERIT)
        {
            STARTUPINFOW si = zero;
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi = zero;
            BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL,
                                     &si, &pi);
            FDS_FREE(wcmd);
            if (!ok)
                return proc;

            proc.process_handle = (uptr)pi.hProcess;
            proc.thread_handle = (uptr)pi.hThread;
            proc.is_valid = true;
            return proc;
        }

        SECURITY_ATTRIBUTES sa = zero;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;

        HANDLE in_rd = NULL, in_wr = NULL;
        HANDLE out_rd = NULL, out_wr = NULL;
        HANDLE err_rd = NULL, err_wr = NULL;

        if (!CreatePipe(&in_rd, &in_wr, &sa, 0))
        {
            FDS_FREE(wcmd);
            return proc;
        }
        SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0);

        if (!CreatePipe(&out_rd, &out_wr, &sa, 0))
        {
            FDS_FREE(wcmd);
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            return proc;
        }
        SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0);

        if (!CreatePipe(&err_rd, &err_wr, &sa, 0))
        {
            FDS_FREE(wcmd);
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            return proc;
        }
        SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdInput = in_rd;
        si.hStdOutput = out_wr;
        si.hStdError = err_wr;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = zero;
        BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, 0, NULL, NULL, &si,
                                 &pi);
        FDS_FREE(wcmd);

        CloseHandle(in_rd);
        CloseHandle(out_wr);
        CloseHandle(err_wr);

        if (!ok)
        {
            CloseHandle(in_wr);
            CloseHandle(out_rd);
            CloseHandle(err_rd);
            return proc;
        }

        proc.process_handle = (uptr)pi.hProcess;
        proc.thread_handle = (uptr)pi.hThread;
        proc.stdin_wr = (uptr)in_wr;
        proc.stdout_rd = (uptr)out_rd;
        proc.stderr_rd = (uptr)err_rd;
        proc.stdin_open = true;
        proc.stdout_open = true;
        proc.stderr_open = true;
        proc.is_valid = true;
#else
        if (io_mode == FDS_PROC_INHERIT)
        {
            pid_t pid = fork();
            if (pid < 0)
                return proc;
            if (pid == 0)
            {
                execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
                _exit(127);
            }
            proc.process_handle = (uptr)pid;
            proc.is_valid = true;
            return proc;
        }

        s32 in_pipe[2], out_pipe[2], err_pipe[2];
        if (pipe(in_pipe) == -1)
            return proc;

        if (pipe(out_pipe) == -1)
        {
            close(in_pipe[0]);
            close(in_pipe[1]);
            return proc;
        }

        if (pipe(err_pipe) == -1)
        {
            close(in_pipe[0]);
            close(in_pipe[1]);
            close(out_pipe[0]);
            close(out_pipe[1]);
            return proc;
        }

        pid_t pid = fork();
        if (pid < 0)
        {
            close(in_pipe[0]);
            close(in_pipe[1]);
            close(out_pipe[0]);
            close(out_pipe[1]);
            close(err_pipe[0]);
            close(err_pipe[1]);
            return proc;
        }

        if (pid == 0)
        {
            dup2(in_pipe[0], STDIN_FILENO);
            dup2(out_pipe[1], STDOUT_FILENO);
            dup2(err_pipe[1], STDERR_FILENO);

            close(in_pipe[0]);
            close(in_pipe[1]);
            close(out_pipe[0]);
            close(out_pipe[1]);
            close(err_pipe[0]);
            close(err_pipe[1]);

            execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
            _exit(127);
        }

        close(in_pipe[0]);
        close(out_pipe[1]);
        close(err_pipe[1]);

        fds_proc_set_nonblock_posix(in_pipe[1]);
        fds_proc_set_nonblock_posix(out_pipe[0]);
        fds_proc_set_nonblock_posix(err_pipe[0]);

        proc.process_handle = (uptr)pid;
        proc.thread_handle = 0;
        proc.stdin_wr = (uptr)in_pipe[1];
        proc.stdout_rd = (uptr)out_pipe[0];
        proc.stderr_rd = (uptr)err_pipe[0];
        proc.stdin_open = true;
        proc.stdout_open = true;
        proc.stderr_open = true;
        proc.is_valid = true;
#endif

        return proc;
    }

    FdsProc fds_proc_start_sa_ex(const StringArray *cmd, FdsProcIOMode io_mode)
    {
        FdsProc proc = zero;
        proc.exit_code = -1;
        char *line = fds_cmd_render(cmd);
        if (!line)
            return proc;
        proc = fds_proc_start_ex(line, io_mode);
        FDS_FREE(line);
        return proc;
    }

    FdsProc fds_proc_start(const char *cmd_utf8)
    {
        return fds_proc_start_ex(cmd_utf8, FDS_PROC_PIPE);
    }

    FdsProc fds_proc_start_sa(const StringArray *cmd)
    {
        return fds_proc_start_sa_ex(cmd, FDS_PROC_PIPE);
    }

    bool fds_proc_is_running(FdsProc *proc)
    {
        if (!proc || !proc->is_valid || proc->exited)
            return false;

#ifdef _WIN32
        DWORD wait_res = WaitForSingleObject((HANDLE)proc->process_handle, 0);
        if (wait_res == WAIT_TIMEOUT)
            return true;

        DWORD code = 0;
        if (GetExitCodeProcess((HANDLE)proc->process_handle, &code))
            proc->exit_code = (s32)code;
        else
            proc->exit_code = -1;
        proc->exited = true;
        return false;
#else
        s32 status = 0;
        pid_t res;
        do
        {
            res = waitpid((pid_t)proc->process_handle, &status, WNOHANG);
        } while (res == -1 && errno == EINTR);

        if (res == 0)
            return true;

        proc->exited = true;
        if (res == (pid_t)proc->process_handle)
        {
            if (WIFEXITED(status))
                proc->exit_code = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                proc->exit_code = -WTERMSIG(status);
            else
                proc->exit_code = -1;
        }
        else
        {
            proc->exit_code = -1;
        }
        return false;
#endif
    }

    isize fds_proc_read_stdout(FdsProc *proc, void *buf, usize size)
    {
        if (!proc || !proc->is_valid)
            return -1;
#ifdef _WIN32
        return fds_proc_read_pipe_win(&proc->stdout_rd, &proc->stdout_open, buf,
                                      size);
#else
        return fds_proc_read_pipe_posix(&proc->stdout_rd, &proc->stdout_open, buf,
                                        size);
#endif
    }

    isize fds_proc_read_stderr(FdsProc *proc, void *buf, usize size)
    {
        if (!proc || !proc->is_valid)
            return -1;
#ifdef _WIN32
        return fds_proc_read_pipe_win(&proc->stderr_rd, &proc->stderr_open, buf,
                                      size);
#else
        return fds_proc_read_pipe_posix(&proc->stderr_rd, &proc->stderr_open, buf,
                                        size);
#endif
    }

    bool fds_proc_read_available(FdsProc *proc, SB *out_stdout, SB *out_stderr)
    {
        if (!proc || !proc->is_valid)
            return false;

        char chunk[4096];
        if (proc->stdout_open)
        {
            for (;;)
            {
                isize n = fds_proc_read_stdout(proc, chunk, sizeof(chunk));
                if (n > 0)
                {
                    if (out_stdout)
                        sb_append_n(out_stdout, chunk, (usize)n);
                }
                else
                {
                    break;
                }
            }
        }

        if (proc->stderr_open)
        {
            for (;;)
            {
                isize n = fds_proc_read_stderr(proc, chunk, sizeof(chunk));
                if (n > 0)
                {
                    if (out_stderr)
                        sb_append_n(out_stderr, chunk, (usize)n);
                }
                else
                {
                    break;
                }
            }
        }

        return proc->stdout_open || proc->stderr_open;
    }

    void fds_proc_close_stdin(FdsProc *proc)
    {
        if (!proc || !proc->is_valid || !proc->stdin_open)
            return;
#ifdef _WIN32
        CloseHandle((HANDLE)proc->stdin_wr);
#else
        close((s32)proc->stdin_wr);
#endif
        proc->stdin_wr = 0;
        proc->stdin_open = false;
    }

    isize fds_proc_write(FdsProc *proc, const void *data, usize size)
    {
        if (!proc || !proc->is_valid || !proc->stdin_open)
            return -1;
        if (!data || size == 0)
            return 0;

#ifdef _WIN32
        usize max_chunk = size > 0x7FFFFFFFU ? 0x7FFFFFFFU : size;
        DWORD written = 0;
        if (!WriteFile((HANDLE)proc->stdin_wr, data, (DWORD)max_chunk, &written,
                       NULL))
        {
            fds_proc_close_stdin(proc);
            return -1;
        }
        return (isize)written;
#else
        s32 fd = (s32)proc->stdin_wr;
        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = POLLOUT;
        pfd.revents = 0;

        s32 pr = poll(&pfd, 1, 0);
        if (pr > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)))
        {
            fds_proc_close_stdin(proc);
            return -1;
        }

        ssize_t n;
        do
        {
            n = write(fd, data, size);
        } while (n == -1 && errno == EINTR);

        if (n >= 0)
            return (isize)n;

        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return 0;

        fds_proc_close_stdin(proc);
        return -1;
#endif
    }

    bool fds_proc_write_str(FdsProc *proc, const char *str)
    {
        if (!proc || !proc->is_valid || !proc->stdin_open || !str)
            return false;

        usize len = strlen(str);
        usize sent = 0;
        while (sent < len)
        {
            isize n = fds_proc_write(proc, str + sent, len - sent);
            if (n < 0)
                return false;
            if (n == 0)
            {
#ifdef _WIN32
                fds_sleep_ms(1);
#else
                struct pollfd pfd;
                pfd.fd = (s32)proc->stdin_wr;
                pfd.events = POLLOUT;
                pfd.revents = 0;
                if (poll(&pfd, 1, 50) < 0 && errno != EINTR)
                    return false;
#endif
                continue;
            }
            sent += (usize)n;
        }
        return true;
    }

    s32 fds_proc_wait(FdsProc *proc)
    {
        if (!proc || !proc->is_valid)
            return -1;
        if (proc->exited)
            return proc->exit_code;

#ifdef _WIN32
        WaitForSingleObject((HANDLE)proc->process_handle, INFINITE);
        DWORD code = 0;
        if (GetExitCodeProcess((HANDLE)proc->process_handle, &code))
            proc->exit_code = (s32)code;
        else
            proc->exit_code = -1;
        proc->exited = true;
        return proc->exit_code;
#else
        s32 status = 0;
        pid_t res;
        do
        {
            res = waitpid((pid_t)proc->process_handle, &status, 0);
        } while (res == -1 && errno == EINTR);

        proc->exited = true;
        if (res == (pid_t)proc->process_handle)
        {
            if (WIFEXITED(status))
                proc->exit_code = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                proc->exit_code = -WTERMSIG(status);
            else
                proc->exit_code = -1;
        }
        else
        {
            proc->exit_code = -1;
        }
        return proc->exit_code;
#endif
    }

    bool fds_proc_kill(FdsProc *proc)
    {
        if (!proc || !proc->is_valid || proc->exited)
            return false;
#ifdef _WIN32
        return TerminateProcess((HANDLE)proc->process_handle, 1) != 0;
#else
        return kill((pid_t)proc->process_handle, SIGKILL) == 0;
#endif
    }

    void fds_proc_close(FdsProc *proc)
    {
        if (!proc || !proc->is_valid)
            return;

        if (proc->stdin_open)
            fds_proc_close_stdin(proc);

#ifdef _WIN32
        if (proc->stdout_open)
        {
            CloseHandle((HANDLE)proc->stdout_rd);
            proc->stdout_rd = 0;
            proc->stdout_open = false;
        }
        if (proc->stderr_open)
        {
            CloseHandle((HANDLE)proc->stderr_rd);
            proc->stderr_rd = 0;
            proc->stderr_open = false;
        }
        if (proc->thread_handle)
        {
            CloseHandle((HANDLE)proc->thread_handle);
            proc->thread_handle = 0;
        }
        if (proc->process_handle)
        {
            CloseHandle((HANDLE)proc->process_handle);
            proc->process_handle = 0;
        }
#else
        if (proc->stdout_open)
        {
            close((s32)proc->stdout_rd);
            proc->stdout_rd = 0;
            proc->stdout_open = false;
        }
        if (proc->stderr_open)
        {
            close((s32)proc->stderr_rd);
            proc->stderr_rd = 0;
            proc->stderr_open = false;
        }
        if (!proc->exited && proc->process_handle)
        {
            s32 st = 0;
            if (waitpid((pid_t)proc->process_handle, &st, WNOHANG) ==
                (pid_t)proc->process_handle)
            {
                proc->exited = true;
            }
        }
        proc->process_handle = 0;
        proc->thread_handle = 0;
#endif
        proc->is_valid = false;
    }

    // ============================================================================
    // Batch / Parallel FdsProcs implementation
    // ============================================================================

    void fds_procs_push(FdsProcs *procs, FdsProc proc)
    {
        if (!procs)
            return;
        if (procs->count >= procs->capacity)
        {
            usize new_cap = procs->capacity ? procs->capacity * 2 : 4;
            FdsProc *new_items =
                (FdsProc *)FDS_REALLOC(procs->items, new_cap * sizeof(FdsProc));
            if (!new_items)
                fds_log(FFATAL, "Out of memory");
            procs->items = new_items;
            procs->capacity = new_cap;
        }
        procs->items[procs->count++] = proc;
    }

    bool fds_procs_start_ex(FdsProcs *procs, const char *cmd_utf8,
                            FdsProcIOMode io_mode)
    {
        if (!procs)
            return false;
        FdsProc proc = fds_proc_start_ex(cmd_utf8, io_mode);
        if (!proc.is_valid)
            return false;
        fds_procs_push(procs, proc);
        return true;
    }

    bool fds_procs_start_sa_ex(FdsProcs *procs, const StringArray *cmd,
                               FdsProcIOMode io_mode)
    {
        if (!procs)
            return false;
        FdsProc proc = fds_proc_start_sa_ex(cmd, io_mode);
        if (!proc.is_valid)
            return false;
        fds_procs_push(procs, proc);
        return true;
    }

    bool fds_procs_start(FdsProcs *procs, const char *cmd_utf8)
    {
        return fds_procs_start_ex(procs, cmd_utf8, FDS_PROC_PIPE);
    }

    bool fds_procs_start_sa(FdsProcs *procs, const StringArray *cmd)
    {
        return fds_procs_start_sa_ex(procs, cmd, FDS_PROC_PIPE);
    }

    usize fds_procs_active_count(FdsProcs *procs)
    {
        if (!procs)
            return 0;
        usize active = 0;
        for (usize i = 0; i < procs->count; i++)
        {
            if (fds_proc_is_running(&procs->items[i]))
                active++;
        }
        return active;
    }

    bool fds_procs_wait(FdsProcs *procs)
    {
        if (!procs)
            return false;
        bool all_ok = true;
        for (usize i = 0; i < procs->count; i++)
        {
            s32 code = fds_proc_wait(&procs->items[i]);
            if (!procs->items[i].is_valid || code != 0)
                all_ok = false;
        }
        return all_ok;
    }

    isize fds_procs_wait_any(FdsProcs *procs)
    {
        if (!procs || procs->count == 0)
            return -1;

        for (;;)
        {
            bool has_active = false;
            for (usize i = 0; i < procs->count; i++)
            {
                FdsProc *p = &procs->items[i];
                if (!p->is_valid || p->exited)
                    continue;
                has_active = true;
                if (!fds_proc_is_running(p))
                    return (isize)i;
            }
            if (!has_active)
                return -1;
            fds_sleep_ms(1);
        }
    }

    void fds_procs_kill_all(FdsProcs *procs)
    {
        if (!procs)
            return;
        for (usize i = 0; i < procs->count; i++)
        {
            fds_proc_kill(&procs->items[i]);
        }
    }

    void fds_procs_free(FdsProcs *procs)
    {
        if (!procs)
            return;
        for (usize i = 0; i < procs->count; i++)
        {
            fds_proc_close(&procs->items[i]);
        }
        FDS_FREE(procs->items);
        procs->items = NULL;
        procs->count = 0;
        procs->capacity = 0;
    }

    fds_cmd_result fds_proc_wait_result(FdsProc *proc)
    {
        fds_cmd_result res = zero;
        res.exit_code = -1;
        res.stdout_data = (char *)FDS_CALLOC(1, 1);
        res.stderr_data = (char *)FDS_CALLOC(1, 1);
        if (!proc || !proc->is_valid)
            return res;

        res.success = true;
        usize out_cap = 1, err_cap = 1;
        char chunk[4096];

        while (fds_proc_is_running(proc) || proc->stdout_open || proc->stderr_open)
        {
            bool got_data = false;
            if (proc->stdout_open)
            {
                for (;;)
                {
                    isize n = fds_proc_read_stdout(proc, chunk, sizeof(chunk));
                    if (n > 0)
                    {
                        fds_append_pipe_data(&res.stdout_data, &res.stdout_len, &out_cap,
                                             chunk, (usize)n);
                        got_data = true;
                    }
                    else
                    {
                        break;
                    }
                }
            }
            if (proc->stderr_open)
            {
                for (;;)
                {
                    isize n = fds_proc_read_stderr(proc, chunk, sizeof(chunk));
                    if (n > 0)
                    {
                        fds_append_pipe_data(&res.stderr_data, &res.stderr_len, &err_cap,
                                             chunk, (usize)n);
                        got_data = true;
                    }
                    else
                    {
                        break;
                    }
                }
            }
            if (!got_data &&
                (fds_proc_is_running(proc) || proc->stdout_open || proc->stderr_open))
            {
                fds_sleep_ms(1);
            }
        }

        res.exit_code = fds_proc_wait(proc);
        return res;
    }

    bool fds_procs_wait_results(FdsProcs *procs, fds_cmd_result *out_results)
    {
        if (!procs)
            return false;
        if (procs->count == 0)
            return true;
        if (!out_results)
            return fds_procs_wait(procs);

        usize *out_caps = (usize *)FDS_MALLOC(procs->count * sizeof(usize));
        usize *err_caps = (usize *)FDS_MALLOC(procs->count * sizeof(usize));
        if (!out_caps || !err_caps)
        {
            FDS_FREE(out_caps);
            FDS_FREE(err_caps);
            fds_log(FFATAL, "Out of memory");
            return false;
        }

        for (usize i = 0; i < procs->count; i++)
        {
            out_results[i] = (fds_cmd_result)zero;
            out_results[i].exit_code = -1;
            out_results[i].stdout_data = (char *)FDS_CALLOC(1, 1);
            out_results[i].stderr_data = (char *)FDS_CALLOC(1, 1);
            out_results[i].success = procs->items[i].is_valid;
            out_caps[i] = 1;
            err_caps[i] = 1;
        }

        char chunk[4096];
        for (;;)
        {
            bool any_active = false;
            bool any_data = false;

            for (usize i = 0; i < procs->count; i++)
            {
                FdsProc *p = &procs->items[i];
                if (!p->is_valid)
                    continue;

                if (p->stdout_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stdout(p, chunk, sizeof(chunk));
                        if (n > 0)
                        {
                            fds_append_pipe_data(&out_results[i].stdout_data,
                                                 &out_results[i].stdout_len, &out_caps[i],
                                                 chunk, (usize)n);
                            any_data = true;
                        }
                        else
                        {
                            break;
                        }
                    }
                }

                if (p->stderr_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stderr(p, chunk, sizeof(chunk));
                        if (n > 0)
                        {
                            fds_append_pipe_data(&out_results[i].stderr_data,
                                                 &out_results[i].stderr_len, &err_caps[i],
                                                 chunk, (usize)n);
                            any_data = true;
                        }
                        else
                        {
                            break;
                        }
                    }
                }

                if (fds_proc_is_running(p) || p->stdout_open || p->stderr_open)
                    any_active = true;
            }

            if (!any_active)
                break;
            if (!any_data)
                fds_sleep_ms(1);
        }

        bool all_ok = true;
        for (usize i = 0; i < procs->count; i++)
        {
            if (!procs->items[i].is_valid)
            {
                all_ok = false;
                continue;
            }
            out_results[i].exit_code = fds_proc_wait(&procs->items[i]);
            if (out_results[i].exit_code != 0)
                all_ok = false;
        }

        FDS_FREE(out_caps);
        FDS_FREE(err_caps);
        return all_ok;
    }

    // Procs functions End
    // ================================================================================================================

    // FIleIO functions Start
    // ================================================================================================================
    SV sv_chop_by_delim(SV *sv, char delim)
    {
        usize i = 0;
        while (i < sv->count && sv->data[i] != delim)
        {
            i += 1;
        }

        SV result = sv_from_parts(sv->data, i);

        if (i < sv->count)
        {
            sv->count -= i + 1;
            sv->data += i + 1;
        }
        else
        {
            sv->count -= i;
            sv->data += i;
        }

        return result;
    }

    void fds_copy_sv(SV sv, char *buf, usize buf_size)
    {

        usize n = sv.count < buf_size - 1 ? sv.count : buf_size - 1;
        if (n > 0)
        {
            memcpy(buf, sv.data, n);
        }
        buf[n] = '\0';
    }

    SV sv_chop_left(SV *sv, usize n)
    {
        if (n > sv->count)
        {
            n = sv->count;
        }

        SV result = sv_from_parts(sv->data, n);

        sv->data += n;
        sv->count -= n;

        return result;
    }

    SV sv_chop_right(SV *sv, usize n)
    {
        if (n > sv->count)
        {
            n = sv->count;
        }

        SV result = sv_from_parts(sv->data + sv->count - n, n);

        sv->count -= n;

        return result;
    }

    SV sv_trim_left_ext(SV sv)
    {
        usize i = 0;
        while (i < sv.count && isspace(sv.data[i]))
        {
            i += 1;
        }

        return sv_from_parts(sv.data + i, sv.count - i);
    }

    SV sv_trim_right_ext(SV sv)
    {
        usize i = 0;
        while (i < sv.count && isspace(sv.data[sv.count - 1 - i]))
        {
            i += 1;
        }

        return sv_from_parts(sv.data, sv.count - i);
    }

    SV sv_trim_ext(SV sv) { return sv_trim_right_ext(sv_trim_left_ext(sv)); }

    bool fds_file_read_bytes(const char *filepath, void **out_buf,
                             usize *out_size)
    {
        if (!filepath || !out_buf || !out_size)
            return false;

        *out_buf = NULL;
        *out_size = 0;

        FILE *f = fopen(filepath, "rb");
        if (!f)
            return false;

        // Get the file size by seeking to the end and using ftell/ftello
        if (fseek(f, 0, SEEK_END) != 0)
        {
            fclose(f);
            return false;
        }

#if defined(_WIN32)
        long long size = _ftelli64(f);
#else
        long long size = ftello(f);
#endif
        if (size < 0)
        {
            fclose(f);
            return false;
        }

        if (fseek(f, 0, SEEK_SET) != 0)
        {
            fclose(f);
            return false;
        }

        if (size == 0)
        {
            fclose(f);
            return true;
        }

        void *buffer = FDS_MALLOC((usize)size);
        if (!buffer)
        {
            fclose(f);
            return false;
        }

        usize bytes_read = fread(buffer, 1, (usize)size, f);
        fclose(f);

        if (bytes_read != (usize)size)
        {
            FDS_FREE(buffer);
            return false;
        }

        *out_buf = buffer;
        *out_size = (usize)size;
        return true;
    }

    bool fds_file_write_bytes(const char *filepath, const void *buf, usize size)
    {
        if (!filepath)
            return false;
        if (size > 0 && !buf)
            return false;

        FILE *f = fopen(filepath, "wb");
        if (!f)
            return false;

        if (size > 0)
        {
            usize bytes_written = fwrite(buf, 1, size, f);
            if (bytes_written != size)
            {
                fclose(f);
                return false;
            }
        }

        fclose(f);
        return true;
    }

    bool fds_file_append_bytes(const char *filepath, const void *buf, usize size)
    {
        if (!filepath)
            return false;
        if (size == 0)
            return true;
        if (!buf)
            return false;

        FILE *f = fopen(filepath, "ab");
        if (!f)
            return false;

        usize bytes_written = fwrite(buf, 1, size, f);
        fclose(f);

        return bytes_written == size;
    }

    bool fds_read_entire_file(const char *filepath, char **out_data,
                              usize *out_size)
    {
        FILE *file = NULL;
        char *buffer = NULL;
        long long size = 0;

        FDS_ASSERT(filepath != NULL, "filepath must not be NULL");
        FDS_ASSERT(out_data != NULL, "out_data must not be NULL");

        if (out_size)
            *out_size = 0;
        *out_data = NULL;

#ifdef _WIN32
        wchar_t wpath[1024];
        if (MultiByteToWideChar(CP_UTF8, 0, filepath, -1, wpath, 1024) > 0)
        {
            file = _wfopen(wpath, L"rb");
        }
        else
        {
            file = fopen(filepath, "rb");
        }
#else
        file = fopen(filepath, "rb");
#endif

        if (!file)
            return false;

        if (fseek(file, 0, SEEK_END) != 0)
            goto fail;
#if defined(_WIN32)
        size = _ftelli64(file);
#else
        size = ftello(file);
#endif
        if (size < 0)
            goto fail;
        if (fseek(file, 0, SEEK_SET) != 0)
            goto fail;

        buffer = (char *)FDS_MALLOC((usize)size + 1);
        if (!buffer)
            goto fail;

        if (fread(buffer, 1, (usize)size, file) != (usize)size)
        {
            FDS_FREE(buffer);
            goto fail;
        }

        buffer[size] = '\0';
        fclose(file);

        *out_data = buffer;
        if (out_size)
            *out_size = (usize)size;
        return true;

    fail:
        fclose(file);
        return false;
    }

    FdsFile fds_file_open(const char *path, u32 flags)
    {
        FdsFile file zeroe;
        file.handle = 0;
        file.is_valid = false;
        if (!path)
            return file;

        const char *mode = "rb";

        if ((flags & FDS_FILE_READ) && (flags & FDS_FILE_WRITE))
        {
            if (flags & FDS_FILE_CREATE)
                mode = "w+b";
            else if (flags & FDS_FILE_APPEND)
                mode = "a+b";
            else
                mode = "r+b";
        }
        else if (flags & FDS_FILE_WRITE)
        {
            if (flags & FDS_FILE_APPEND)
                mode = "ab";
            else
                mode = "wb";
        }
        else if (flags & FDS_FILE_APPEND)
        {
            mode = "ab";
        }

        FILE *f = fopen(path, mode);
        if (f)
        {
            file.handle = (uptr)f;
            file.is_valid = true;
        }

        return file;
    }

    void fds_file_close(FdsFile *file)
    {
        if (!file || !file->is_valid)
            return;

        FILE *f = FDS_FILE_PTR(*file);
        if (f)
            fclose(f);

        file->handle = 0;
        file->is_valid = false;
    }

    usize fds_file_read(FdsFile file, void *dst, usize size)
    {
        if (!file.is_valid || !dst || size == 0)
            return 0;
        return fread(dst, 1, size, FDS_FILE_PTR(file));
    }

    usize fds_file_write(FdsFile file, const void *src, usize size)
    {
        if (!file.is_valid || !src || size == 0)
            return 0;
        return fwrite(src, 1, size, FDS_FILE_PTR(file));
    }

    bool fds_file_seek(FdsFile file, s64 offset, FdsSeekOrigin origin)
    {
        if (!file.is_valid)
            return false;

        s32 std_origin = SEEK_SET;
        if (origin == FDS_SEEK_CUR)
            std_origin = SEEK_CUR;
        if (origin == FDS_SEEK_END)
            std_origin = SEEK_END;

#if defined(_WIN32)
        return _fseeki64(FDS_FILE_PTR(file), offset, std_origin) == 0;
#else
        return fseeko(FDS_FILE_PTR(file), (off_t)offset, std_origin) == 0;
#endif
    }

    s64 fds_file_tell(FdsFile file)
    {
        if (!file.is_valid)
            return -1;
#if defined(_WIN32)
        return _ftelli64(FDS_FILE_PTR(file));
#else
        return (s64)ftello(FDS_FILE_PTR(file));
#endif
    }

    s64 fds_file_size(FdsFile file)
    {
        if (!file.is_valid)
            return -1;

        s64 current = fds_file_tell(file);
        if (current < 0)
            return -1;

        if (!fds_file_seek(file, 0, FDS_SEEK_END))
            return -1;

        s64 size = fds_file_tell(file);
        fds_file_seek(file, current, FDS_SEEK_SET);

        return size;
    }

    void fds_file_flush(FdsFile file)
    {
        if (!file.is_valid)
            return;
        fflush(FDS_FILE_PTR(file));
    }

    bool fds_file_write_magic(FdsFile *file, const char magic[4], u32 version)
    {
        if (!file || !file->is_valid)
            return false;

        FdsFileHeader header;
        memcpy(header.magic, magic, 4);
        header.version = version;

        usize written = fds_file_write(*file, &header, sizeof(FdsFileHeader));
        return written == sizeof(FdsFileHeader);
    }

    bool fds_file_skip(FdsFile file, s64 bytes_to_skip)
    {
        // if bytes_to_skip is zero, we don't need to do anything
        if (bytes_to_skip == 0)
            return true;

        // disallow negative values for bytes_to_skip, as it would require seeking backwards
        if (bytes_to_skip < 0)
            return false;

        return fds_file_seek(file, bytes_to_skip, FDS_SEEK_CUR);
    }

    bool fds_file_check_magic(FdsFile *file, const char expected_magic[4],
                              u32 min_version)
    {
        if (!file || !file->is_valid)
            return false;

        FdsFileHeader header zeroe;
        usize read_bytes = fds_file_read(*file, &header, sizeof(FdsFileHeader));

        if (read_bytes != sizeof(FdsFileHeader))
        {
            return false;
        }

        if (memcmp(header.magic, expected_magic, 4) != 0)
        {
            return false;
        }

        if (header.version < min_version)
        {
            return false;
        }

        return true;
    }

    bool fds_file_write_str(FdsFile file, const char *str)
    {
        if (!str)
            return false;
        u32 len = (u32)strlen(str);
        if (fds_file_write(file, &len, sizeof(len)) != sizeof(len))
            return false;
        return fds_file_write(file, str, len) == len;
    }

    // returns a null-terminated string allocated with the provided allocator, or NULL on failure
    char *fds_file_read_str(FdsFile file, void *(*alloc_fn)(usize))
    {
        u32 len = 0;
        if (fds_file_read(file, &len, sizeof(len)) != sizeof(len))
            return NULL;
        char *buf = (char *)alloc_fn(len + 1);
        if (!buf)
            return NULL;
        if (fds_file_read(file, buf, len) != len)
            return NULL;
        buf[len] = '\0';
        return buf;
    }

    // FIleIO functions End
    // ================================================================================================================

    // String Array functions Start
    // ================================================================================================================

    bool sa_pushf(StringArray *sa, const char *fmt, ...)
    {
        va_list args, args_copy;
        va_start(args, fmt);
        va_copy(args_copy, args);

        s32 len = vsnprintf(NULL, 0, fmt, args);
        va_end(args);
        if (len < 0)
        {
            va_end(args_copy);
            return false;
        }

        char *buf = (char *)FDS_MALLOC(len + 1);
        if (!buf)
        {
            va_end(args_copy);
            return false;
        }

        vsnprintf(buf, len + 1, fmt, args_copy);
        va_end(args_copy);

        // We add buf directly (without repeated strdup)
        if (sa->size == sa->capacity && !sa_grow(sa))
        {
            FDS_FREE(buf);
            return false;
        }
        sa->data[sa->size++] = buf;
        return true;
    }
    bool sa_push_sv(StringArray *sa, SV sv)
    {
        if (sa->size == sa->capacity && !sa_grow(sa))
            return false;
        char *copy = (char *)FDS_MALLOC(sv.count + 1);
        if (!copy)
            return false;
        if (sv.count)
            memcpy(copy, sv.data, sv.count);
        copy[sv.count] = '\0';
        sa->data[sa->size++] = copy;
        return true;
    }
    // Reverse array of pointers in place
    void sa_reverse(StringArray *sa)
    {
        if (!sa || sa->size < 2)
            return;
        for (usize i = 0; i < sa->size / 2; i++)
        {
            char *tmp = sa->data[i];
            sa->data[i] = sa->data[sa->size - 1 - i];
            sa->data[sa->size - 1 - i] = tmp;
        }
    }

    // Transfer to registers
    void sa_to_upper(StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            for (char *p = sa->data[i]; *p; ++p)
                *p = (char)toupper((unsigned char)*p);
        }
    }

    void sa_to_lower(StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            for (char *p = sa->data[i]; *p; ++p)
                *p = (char)tolower((unsigned char)*p);
        }
    }

    // Search with a custom comparator
    usize sa_find_custom(const StringArray *sa, const char *needle,
                         s32 (*cmp)(const char *, const char *))
    {
        if (!cmp)
            cmp = strcmp;
        for (usize i = 0; i < sa->size; i++)
        {
            if (cmp(sa->data[i], needle) == 0)
                return i;
        }
        return (usize)-1; // or SIZE_MAX
    }

    bool sa_copy(StringArray *dst, const StringArray *src)
    {
        // The initial capacity is the same as that of the source, but at least 1
        usize cap = src->size > 0 ? src->size : 1;
        if (!sa_new(dst, cap))
            return false;

        for (usize i = 0; i < src->size; i++)
        {
            if (!sa_push(dst, src->data[i]))
            {
                // If it was not possible to add, we release everything and return an
                // error
                sa_free(dst);
                return false;
            }
        }
        return true;
    }

    // ------------------------------------------------------------
    // Add all lines from src to dst (dst is already initialized)
    // ------------------------------------------------------------
    bool sa_append_array(StringArray *dst, const StringArray *src)
    {
        for (usize i = 0; i < src->size; i++)
        {
            if (!sa_push(dst, src->data[i]))
                return false;
        }
        return true;
    }

    // ------------------------------------------------------------
    // Internal function: Creates a new string without trailing spaces
    // ------------------------------------------------------------
    static char *trim_whitespace(const char *s)
    {
        if (!s)
            return NULL;

        // We skip spaces at the beginning
        const char *start = s;
        while (*start && isspace((unsigned char)*start))
            start++;

        // We find the end without spaces
        const char *end = start + strlen(start);
        while (end > start && isspace((unsigned char)*(end - 1)))
            end--;

        usize len = (usize)(end - start);
        char *trimmed = (char *)FDS_MALLOC(len + 1);
        if (!trimmed)
            return NULL;

        memcpy(trimmed, start, len);
        trimmed[len] = '\0';
        return trimmed;
    }

    // ------------------------------------------------------------
    // Trim spaces on a specific line (replaces the line in place)
    // ------------------------------------------------------------
    bool sa_trim_at(StringArray *sa, usize idx)
    {
        if (idx >= sa->size)
            return false;

        char *trimmed = trim_whitespace(sa->data[idx]);
        if (!trimmed)
            return false; // it was not possible to allocate memory, we leave the old
        // line

        FDS_FREE(sa->data[idx]);
        sa->data[idx] = trimmed;
        return true;
    }

    // ------------------------------------------------------------
    // Trim spaces in all rows of the array
    // ------------------------------------------------------------
    void sa_trim(StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            // Ignore possible errors - it is better to leave the original
            sa_trim_at(sa, i);
        }
    }

    // ------------------------------------------------------------
    // Checking for the presence of a line
    // ------------------------------------------------------------
    bool sa_contains(const StringArray *sa, const char *str)
    {
        return sa_find(sa, str) != (usize)-1;
    }
    bool sa_init_from_strings(StringArray *sa, const char *first, ...)
    {
        sa_new(sa, 4); // the initial capacity is common sense

        if (!first)
            return true; // empty list

        va_list args;
        va_start(args, first);

        const char *s = first;
        while (s != NULL)
        {
            if (!sa_push(sa, s))
            {
                va_end(args);
                sa_free(sa);
                return false;
            }
            // FIXED: Read pointer to char, not char itself
            s = va_arg(args, const char *);
        }

        va_end(args);
        return true;
    }
    bool sa_push_many_impl(StringArray *sa, const char *first, ...)
    {
        if (!first)
            return true; // empty list

        va_list args;
        va_start(args, first);

        const char *s = first;
        while (s != NULL)
        {
            if (!sa_push(sa, s))
            {
                va_end(args);
                sa_free(sa);
                return false;
            }
            // FIXED: Read pointer to char, not char itself
            s = va_arg(args, const char *);
        }

        va_end(args);
        return true;
    }
    char *sa_join(const StringArray *sa, const char *delim)
    {
        if (sa->size == 0)
            return fds_strdup("");
        usize delim_len = delim ? strlen(delim) : 0;
        usize total = 1; // for '\0'
        for (usize i = 0; i < sa->size; i++)
        {
            total += strlen(sa->data[i]);
            if (i < sa->size - 1)
                total += delim_len;
        }
        char *result = (char *)FDS_MALLOC(total);
        if (!result)
            return NULL;
        char *ptr = result;
        for (usize i = 0; i < sa->size; i++)
        {
            usize len = strlen(sa->data[i]);
            memcpy(ptr, sa->data[i], len);
            ptr += len;
            if (delim_len && i < sa->size - 1)
            {
                memcpy(ptr, delim, delim_len);
                ptr += delim_len;
            }
        }
        *ptr = '\0';
        return result;
    }

    bool sa_split(StringArray *sa, const char *str, const char *delim,
                  bool skip_empty)
    {
        // strategy: we look for occurrences of delim and select substrings
        char *copy = fds_strdup(str);
        if (!copy)
            return false;
        char *token = strtok(copy, delim);
        while (token)
        {
            if (!skip_empty || *token != '\0')
            {
                if (!sa_push(sa, token))
                {
                    FDS_FREE(copy);
                    return false;
                }
            }
            token = strtok(NULL, delim);
        }
        FDS_FREE(copy);
        return true;
    }

    // comparator by default
    static inline s32 default_cmp(const void *a, const void *b)
    {
        const char *str_a = *(const char **)a;
        const char *str_b = *(const char **)b;
        return strcmp(str_a, str_b);
    }

    void sa_sort(StringArray *sa, s32 (*cmp)(const void *, const void *))
    {
        if (!cmp)
        {
            // We use a safe comparator
            qsort(sa->data, sa->size, sizeof(char *), default_cmp);
        }
        else
        {
            // For a custom comparator, we still wrap
            // (can be done similarly if needed)
            qsort(sa->data, sa->size, sizeof(char *), cmp);
        }
    }

    usize sa_find(const StringArray *sa, const char *str)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            if (strcmp(sa->data[i], str) == 0)
                return i;
        }
        return (usize)-1;
    }
    // Just print each line on a new line
    void sa_print(const StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            printf("%s\n", sa->data[i]);
        }
    }

    // Print each line with the index in square brackets
    void sa_print_lines(const StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            printf("  [%zu] %s\n", i, sa->data[i]);
        }
    }

    // If output to a file is required
    void sa_fprint(FILE *stream, const StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
        {
            fprintf(stream, "%s\n", sa->data[i]);
        }
    }
    // --- Internal: duplicate a string safely ---
    char *fds_strdup(const char *s)
    {
        if (!s)
            return NULL;
        usize len = strlen(s);
        char *copy = (char *)FDS_MALLOC(len + 1);
        if (copy)
            memcpy(copy, s, len + 1);
        return copy;
    }

    // --- Internal: grow the data array ---
    bool sa_grow(StringArray *sa)
    {
        usize new_cap = sa->capacity == 0 ? 4 : sa->capacity * 2;
        char **tmp = (char **)FDS_REALLOC(sa->data, new_cap * sizeof(char *));
        if (!tmp)
            return false;
        sa->data = tmp;
        sa->capacity = new_cap;
        return true;
    }

    bool sa_new(StringArray *sa, usize initial_cap)
    {
        sa->data = NULL;
        sa->size = 0;
        sa->capacity = 0;
        if (initial_cap > 0)
        {
            sa->data = (char **)FDS_MALLOC(initial_cap * sizeof(char *));
            if (!sa->data)
                return false;
            sa->capacity = initial_cap;
        }
        return true;
    }

    void sa_free(StringArray *sa)
    {
        sa_clear(sa);
        FDS_FREE(sa->data);
        sa->data = NULL;
        sa->capacity = 0;
    }

    bool sa_push(StringArray *sa, const char *str)
    {
        char *copy = fds_strdup(str);
        if (!copy)
            return false;
        if (sa->size == sa->capacity && !sa_grow(sa))
        {
            FDS_FREE(copy);
            return false;
        }
        sa->data[sa->size++] = copy;
        return true;
    }

    char *sa_pop(StringArray *sa)
    {
        if (sa->size == 0)
            return NULL;
        return sa->data[--sa->size];
    }

    bool sa_insert(StringArray *sa, usize idx, const char *str)
    {
        if (idx > sa->size)
            return false;
        if (sa->size == sa->capacity && !sa_grow(sa))
            return false;
        char *copy = fds_strdup(str);
        if (!copy)
            return false;
        // shift elements to the right
        memmove(&sa->data[idx + 1], &sa->data[idx],
                (sa->size - idx) * sizeof(char *));
        sa->data[idx] = copy;
        sa->size++;
        return true;
    }

    bool sa_remove(StringArray *sa, usize idx)
    {
        if (idx >= sa->size)
            return false;
        FDS_FREE(sa->data[idx]);
        // shift remaining elements left
        memmove(&sa->data[idx], &sa->data[idx + 1],
                (sa->size - idx - 1) * sizeof(char *));
        sa->size--;
        return true;
    }

    char *sa_get(StringArray *sa, usize idx)
    {
        return (idx < sa->size) ? sa->data[idx] : NULL;
    }

    bool sa_set(StringArray *sa, usize idx, const char *str)
    {
        if (idx >= sa->size)
            return false;
        char *copy = fds_strdup(str);
        if (!copy)
            return false;
        FDS_FREE(sa->data[idx]);
        sa->data[idx] = copy;
        return true;
    }

    usize sa_len(StringArray *sa) { return sa->size; }

    void sa_clear(StringArray *sa)
    {
        for (usize i = 0; i < sa->size; i++)
            FDS_FREE(sa->data[i]);
        sa->size = 0;
    }

    // String Array functions End
    // ================================================================================================================

    // String view functions Start
    // ================================================================================================================

    s32 sv_next_line(SV *text, SV *out_line)
    {
        if (!text || !out_line || text->count == 0)
        {
            return 1; /* No more strings or false arguments */
        }

        usize i = 0;
        while (i < text->count && text->data[i] != '\n')
        {
            i++;
        }

        /* We form SV for the current line */
        *out_line = sv_from_parts(text->data, i);

        /* Windows format processing: if the line ends with \r, we discard it */
        if (out_line->count > 0 && out_line->data[out_line->count - 1] == '\r')
        {
            out_line->count--;
        }

        /* We move the original text forward, skipping the \n itself */
        usize advance = (i < text->count) ? i + 1 : i;
        sv_remove_prefix(text, advance);

        return 0;
    }
    void sv_remove_prefix(SV *sv, usize count)
    {
        if (count > sv->count)
            count = sv->count;
        sv->data += count;
        sv->count -= count;
    }

    char *sv_to_cstr(SV sv)
    {
        char *cstr = (char *)FDS_MALLOC(sv.count + 1);
        if (cstr == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        if (sv.count > 0)
        {
            memcpy(cstr, sv.data, sv.count);
        }
        cstr[sv.count] = '\0';
        return cstr;
    }

    char *sv_to_cstr_arena(SV sv, FixedArena *arena)
    {
        char *cstr = (char *)fixed_arena_alloc(arena, sv.count + 1);
        if (cstr == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        if (sv.count > 0)
        {
            memcpy(cstr, sv.data, sv.count);
        }
        cstr[sv.count] = '\0';
        return cstr;
    }

    char sv_at(SV sv, usize index)
    {
        FDS_ASSERT(index < sv.count, "index < sv.count");
        return sv.data[index];
    }

    SV sv_new(void)
    {
        SV sv;
        sv.count = 0;
        sv.data = EMPTY_STR; /* safe empty string */
        return sv;
    }

    SV sv_from_cstr(const char *str)
    {
        FDS_ASSERT(str != NULL, "str != NULL");
        SV sv;
        sv.count = strlen(str);
        sv.data = sv.count ? str : EMPTY_STR;
        return sv;
    }

    SV sv_from_sb(const SB *sb)
    {
        SV sv;
        sv.count = sb->count;
        sv.data = sb->count ? sb->items : EMPTY_STR;
        return sv;
    }

    SV sv_from_parts(const char *str, usize len)
    {
        FDS_ASSERT(str != NULL || len == 0, "str != NULL || len == 0");
        SV sv;
        sv.count = len;
        sv.data = (len > 0) ? str : EMPTY_STR;
        return sv;
    }

    s32 sv_eq(SV sv1, SV sv2)
    {
        if (sv1.count != sv2.count)
            return 0;
        if (sv1.count == 0)
            return 1; /* both are empty - equal */
        return memcmp(sv1.data, sv2.data, sv1.count) == 0;
    }

    s32 sv_eq_cstr(SV sv1, const char *str)
    {
        FDS_ASSERT(str != NULL, "str != NULL");
        usize len = strlen(str);
        if (sv1.count != len)
            return 0;
        if (sv1.count == 0)
            return 1;
        return memcmp(sv1.data, str, sv1.count) == 0;
    }

    void sv_trim_left(SV *sv)
    {
        while (sv->count && isspace((unsigned char)*sv->data))
        {
            sv->data++;
            sv->count--;
        }
    }

    void sv_trim_right(SV *sv)
    {
        while (sv->count && isspace((unsigned char)sv->data[sv->count - 1]))
        {
            sv->count--;
        }
    }

    void sv_trim(SV *sv)
    {
        sv_trim_left(sv);
        sv_trim_right(sv);
    }

    void sv_slice(SV *sv, usize begin, usize end)
    {
        if (begin > end)
            begin = end;
        if (end > sv->count)
            end = sv->count;
        sv->data += begin;
        sv->count = end - begin;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    void sv_remove_suffix(SV *sv, usize count)
    {
        if (count > sv->count)
            count = sv->count;
        sv->count -= count;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    s32 sv_ends_with(SV sv, SV suffix)
    {
        if (suffix.count == 0)
            return 1;
        if (suffix.count > sv.count)
            return 0;
        return memcmp(sv.data + sv.count - suffix.count, suffix.data, suffix.count) ==
               0;
    }

    s32 sv_starts_with(SV sv, SV prefix)
    {
        if (prefix.count == 0)
            return 1;
        if (prefix.count > sv.count)
            return 0;
        return memcmp(sv.data, prefix.data, prefix.count) == 0;
    }

    s32 sv_starts_with_char(SV sv, char c)
    {
        return sv.count > 0 && sv.data[0] == c;
    }

    s32 sv_ends_with_char(SV sv, char c)
    {
        return sv.count > 0 && sv.data[sv.count - 1] == c;
    }

    SV sv_split_left(SV *sv, char c)
    {
        usize pos = sv_find_char(*sv, c);
        if (pos == SIZE_MAX)
        {
            SV out = *sv;
            sv->count = 0;
            sv->data = EMPTY_STR; /* the right remainder is empty */
            return out;
        }
        SV out = sv_from_parts(sv->data, pos);
        sv_remove_prefix(sv, pos + 1);
        return out;
    }

    SV sv_split_right(SV *sv, char c)
    {
        usize pos = sv_rfind_char(*sv, c);
        if (pos == SIZE_MAX)
        {
            /* no separator: left part = entire *sv, right = empty */
            SV out = sv_new();
            return out;
        }
        SV out = sv_from_parts(sv->data + pos + 1, sv->count - pos - 1);
        sv->count = pos;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
        return out;
    }

    usize sv_find_char(SV sv, char c)
    {
        for (usize i = 0; i < sv.count; i++)
            if (sv.data[i] == c)
                return i;
        return SIZE_MAX;
    }

    usize sv_rfind_char(SV sv, char c)
    {
        for (usize i = sv.count; i > 0; i--)
            if (sv.data[i - 1] == c)
                return i - 1;
        return SIZE_MAX;
    }

    s32 sv_consume_char(SV *sv, char c)
    {
        if (sv->count == 0 || sv->data[0] != c)
            return 0;
        sv_remove_prefix(sv, 1);
        return 1;
    }

    s32 sv_consume(SV *sv, SV prefix)
    {
        if (!sv_starts_with(*sv, prefix))
            return 0;
        sv_remove_prefix(sv, prefix.count);
        return 1;
    }

    // String view functions End
    // ================================================================================================================

    // String builder functions Start
    // ================================================================================================================

    SV sb_to_sv(const SB *sb)
    {
        if (sb == NULL)
            return sv_new();
        SV sv;
        sv.count = sb->count;
        sv.data = (sb->count && sb->items) ? sb->items : EMPTY_STR;
        return sv;
    }

    /* SV -> SB deep copy (memory allocation) */
    SB sv_to_sb(SV sv)
    {
        SB sb zeroe;
        /* We choose the capacity: either by default SB_INITIAL_CAPACITY, or under the
         * size of SV + NUL */
        usize needed = sv.count + 1;
        sb.capacity = (needed > SB_INITIAL_CAPACITY) ? needed : SB_INITIAL_CAPACITY;

        sb.items = (char *)FDS_MALLOC(sb.capacity);
        if (sb.items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }

        sb.count = sv.count;
        if (sv.count > 0 && sv.data != NULL)
        {
            memcpy(sb.items, sv.data, sv.count);
        }
        sb.items[sb.count] = '\0';
        return sb;
    }
    static void sb_grow(SB *sb, usize size)
    {
        /* Checking for overflow when calculating the required volume */
        usize needed;
        if (!safe_add(sb->count, size, &needed) || !safe_add(needed, 1, &needed))
        {
            fds_log(FERROR, "Requested size too large");
        }

        /* If the current capacity is sufficient, we do nothing */
        if (needed <= sb->capacity)
            return;

        /* We calculate the new capacity */
        usize new_cap = sb->capacity;
        if (new_cap == 0)
        {
            new_cap = SB_INITIAL_CAPACITY;
        }
        while (new_cap < needed)
        {
            /* Multiplication overflow check */
            if (new_cap > SIZE_MAX / 2)
            {
                new_cap =
                    needed; /* have reached the maximum, we just take the right one */
                break;
            }
            new_cap *= 2;
        }

        /* Allocation of memory */
        char *new_items = (char *)FDS_REALLOC(sb->items, new_cap);
        if (new_items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        sb->items = new_items;
        sb->capacity = new_cap;
    }

    void sb_append_sv(SB *sb, SV sv)
    {
        sb_grow(sb, sv.count);
        memcpy(sb->items + sb->count, sv.data, sv.count);
        sb->count += sv.count;
        sb->items[sb->count] = '\0';
    }

    SB sb_from_cstr(const char *str)
    {
        FDS_ASSERT(str != NULL, "std != NULL");
        SB sb zeroe;
        usize len = strlen(str);
        sb.count = len;
        sb.capacity = len + 1;
        sb.items = (char *)FDS_MALLOC(sb.capacity);
        if (sb.items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        memcpy(sb.items, str, len + 1);
        return sb;
    }

    SB sb_new(void)
    {
        SB sb = zero;
        sb.capacity = SB_INITIAL_CAPACITY;
        sb.items = (char *)FDS_MALLOC(sb.capacity);
        if (sb.items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        sb.items[0] = '\0';
        return sb;
    }

    void sb_free(SB *sb)
    {
        FDS_FREE(sb->items);
        sb->items = NULL;
        sb->count = 0;
        sb->capacity = 0;
    }

    void sb_append(SB *sb, const char *str)
    {
        FDS_ASSERT(str != NULL, "str != NULL");
        usize len = strlen(str);
        sb_grow(sb, len);
        memcpy(sb->items + sb->count, str, len);
        sb->count += len;
        sb->items[sb->count] = '\0';
    }

    void sb_append_n(SB *sb, const char *str, usize len)
    {
        FDS_ASSERT(str != NULL || len == 0, "str != NULL || len == 0");
        if (len == 0)
            return;
        sb_grow(sb, len);
        memcpy(sb->items + sb->count, str, len);
        sb->count += len;
        sb->items[sb->count] = '\0';
    }

    void sb_reserve(SB *sb, usize capacity)
    {
        if (capacity <= sb->capacity)
            return;
        char *new_items = (char *)FDS_REALLOC(sb->items, capacity);
        if (new_items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        sb->items = new_items;
        sb->capacity = capacity;
    }

    void sb_reserve_extra(SB *sb, usize extra)
    {
        if (extra == 0)
            return;
        usize new_cap;
        if (!safe_add(sb->capacity, extra, &new_cap))
        {
            fds_log(FFATAL, "Capacity overflow");
        }
        char *new_items = (char *)FDS_REALLOC(sb->items, new_cap);
        if (new_items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        sb->items = new_items;
        sb->capacity = new_cap;
    }

    char *sb_to_cstr(SB *sb)
    {
        sb->items[sb->count] = '\0';
        return sb->items;
    }

    void sb_append_null(SB *sb)
    {
        sb_grow(sb, 0);
        sb->items[sb->count] = '\0';
    }

    void sb_append_char(SB *sb, char c)
    {
        sb_grow(sb, 1);
        sb->items[sb->count++] = c;
        sb->items[sb->count] = '\0';
    }

    SB sb_clone(const SB *sb)
    {
        SB copy = zero;
        copy.count = sb->count;
        copy.capacity = sb->count + 1;
        copy.items = (char *)FDS_MALLOC(copy.capacity);
        if (copy.items == NULL)
        {
            fds_log(FFATAL, "Out of memory");
        }
        memcpy(copy.items, sb->items, sb->count + 1);
        return copy;
    }

    void sb_appendf(SB *sb, const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        va_list copy;
        va_copy(copy, args);
        s32 len = vsnprintf(NULL, 0, fmt, copy);
        va_end(copy);
        if (len <= 0)
        {
            va_end(args);
            return;
        }
        sb_grow(sb, (usize)len);
        vsnprintf(sb->items + sb->count, (usize)len + 1, fmt, args);
        sb->count += (usize)len;
        va_end(args);
    }

    // String builder functions End
    // ================================================================================================================

    // Dynamic arrays macros Start
    // ================================================================================================================

#define da_realloc(da, new_cap)                                                \
    do                                                                         \
    {                                                                          \
        void *_p = FDS_REALLOC((da)->items, (new_cap) * sizeof(*(da)->items)); \
        if (!_p)                                                               \
        {                                                                      \
            fds_log(FFATAL, "Out of memory");                                  \
        }                                                                      \
        (da)->items = (typeof((da)->items))_p;                                 \
        (da)->capacity = (new_cap);                                            \
    } while (0)

// ============================================================
// Iterative macros
// ============================================================

// Direct pass: safe even for an empty array (the loop will not execute)
#define da_foreach(Type, it, da) \
    for (Type *it = (da)->items; it < (da)->items + (da)->count; ++it)

// Reverse pass: to avoid an invalid pointer when count == 0,
// wrapped in if ((da)->count > 0). The initial iterator is then computed
// only if there are elements.
#define da_foreach_reverse(Type, it, da) \
    if ((da)->count > 0)                 \
        for (Type *it = (da)->items + (da)->count - 1; it >= (da)->items; --it)

// ============================================================
// Basic array operations
// ============================================================

// Free all memory and reset fields
#define da_free(da)            \
    do                         \
    {                          \
        FDS_FREE((da)->items); \
        (da)->items = NULL;    \
        (da)->count = 0;       \
        (da)->capacity = 0;    \
    } while (0)

// Clear the array without reducing capacity
#define da_clear(da)     \
    do                   \
    {                    \
        (da)->count = 0; \
    } while (0)

#define da_empty(da) ((da)->count == 0)

// Get the last item; there must be at least one element
#define da_back(da) (assert((da)->count > 0), (da)->items[(da)->count - 1])

// Get the first element; there must be at least one element
#define da_front(da) (assert((da)->count > 0), (da)->items[0])

// Reserve a capacity of at least cap; does not reduce capacity if cap <
// capacity
#define da_reserve(da, cap)          \
    do                               \
    {                                \
        if ((cap) > (da)->capacity)  \
        {                            \
            da_realloc((da), (cap)); \
        }                            \
    } while (0)

// Delete the last element and return it; there must be at least one element
#define da_pop(da) (assert((da)->count > 0), (da)->items[--(da)->count])

// Insert value at index position (0 <= index <= count)
#define da_insert(da, index, value)                                  \
    do                                                               \
    {                                                                \
        assert((index) <= (da)->count);                              \
        da_push((da), (value));                                      \
        memmove(&(da)->items[(index) + 1], &(da)->items[(index)],    \
                ((da)->count - (index) - 1) * sizeof(*(da)->items)); \
        (da)->items[(index)] = (value);                              \
    } while (0)

// Delete element at position index (0 <= index < count)
#define da_remove(da, index)                                         \
    do                                                               \
    {                                                                \
        assert((index) < (da)->count);                               \
        memmove(&(da)->items[(index)], &(da)->items[(index) + 1],    \
                ((da)->count - (index) - 1) * sizeof(*(da)->items)); \
        --(da)->count;                                               \
    } while (0)

// Quick delete: replace the index element with the last one and decrement count
#define da_swap_remove(da, index)                          \
    do                                                     \
    {                                                      \
        assert((index) < (da)->count);                     \
        (da)->items[index] = (da)->items[(da)->count - 1]; \
        --(da)->count;                                     \
    } while (0)

// Deep copy: dst gets a copy of src's data
#define da_clone(dst, src)                                                        \
    do                                                                            \
    {                                                                             \
        da_reserve((dst), (src)->count);                                          \
        memcpy((dst)->items, (src)->items, (src)->count * sizeof(*(src)->items)); \
        (dst)->count = (src)->count;                                              \
    } while (0)

// Add cnt elements from the ptr array
#define da_append(da, ptr, cnt)                                                 \
    do                                                                          \
    {                                                                           \
        da_reserve((da), (da)->count + (cnt));                                  \
        memcpy((da)->items + (da)->count, (ptr), (cnt) * sizeof(*(da)->items)); \
        (da)->count += (cnt);                                                   \
    } while (0)

// Add one element to the end (with auto-expansion)
#define da_push(da, value)                                           \
    do                                                               \
    {                                                                \
        if ((da)->count >= (da)->capacity)                           \
        {                                                            \
            usize new_cap = (da)->capacity ? (da)->capacity * 2 : 4; \
            da_realloc((da), new_cap);                               \
        }                                                            \
        (da)->items[(da)->count++] = (value);                        \
    } while (0)

// Guarantee that you can add extra elements without redistribution
#define da_grow(da, extra)                                       \
    do                                                           \
    {                                                            \
        usize need = (da)->count + (extra);                      \
        if (need > (da)->capacity)                               \
        {                                                        \
            usize cap = (da)->capacity ? (da)->capacity * 2 : 4; \
            while (cap < need)                                   \
                cap *= 2;                                        \
            da_realloc((da), cap);                               \
        }                                                        \
    } while (0)

// Change the size of the array. New elements (if the size is increased) are
// filled with zeros. This fixes a previous bug with uninitialized data.
#define da_resize(da, size)                                     \
    do                                                          \
    {                                                           \
        usize _old_cnt = (da)->count;                           \
        da_reserve((da), (size));                               \
        (da)->count = (size);                                   \
        if ((size) > _old_cnt)                                  \
        {                                                       \
            memset((da)->items + _old_cnt, 0,                   \
                   ((size) - _old_cnt) * sizeof(*(da)->items)); \
        }                                                       \
    } while (0)

    // Dynamic arrays macros End
    // ================================================================================================================

    // Flag parser fuctions Start
    // ================================================================================================================

    bool is_integer(SV sv)
    {
        if (sv.count == 0)
            return false;
        usize i = 0;
        if (sv.data[0] == '-' || sv.data[0] == '+')
            i++;
        if (i == sv.count)
            return false;
        for (; i < sv.count; i++)
            if (!isdigit((unsigned char)sv.data[i]))
                return false;
        return true;
    }

    s32 sv_to_int(SV sv)
    {
        char *cstr = sv_to_cstr(sv);
        long val = strtol(cstr, NULL, 10);
        FDS_FREE(cstr);
        return (s32)val;
    }

    f32 sv_to_float(SV sv)
    {
        char *cstr = sv_to_cstr(sv);
        char *end;
        f32 val = strtof(cstr, &end);

        bool is_invalid = (end == cstr || *end != '\0');
        FDS_FREE(cstr);

        if (is_invalid)
        {
            fds_log(FERROR, "invalid f32 value: " SV_FMT, SV_ARGS(sv));
        }
        return val;
    }

    Flag *find_flag(FlagSet *fs, SV name)
    {
        for (usize i = 0; i < fs->count; i++)
            if (sv_eq_cstr(name, fs->items[i].name))
                return &fs->items[i];
        return NULL;
    }

    /* -------------------------------------------------------------------
     *  Set a single flag value
     * ------------------------------------------------------------------- */

    void set_flag_value(Flag *f, SV val)
    {
        switch (f->type)
        {
        case FLAG_BOOL:
            if (val.count == 0 || sv_eq_cstr(val, "true"))
                *(bool *)f->ptr = true;
            else if (sv_eq_cstr(val, "false"))
                *(bool *)f->ptr = false;
            else
            {
                fds_log(FERROR, "invalid boolean value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
            }
            break;
        case FLAG_STRING:
        {
            char **str = (char **)f->ptr;
            // We always release the old value, because it is either selected as the
            // default (strdup), or as a previous argument (sv_to_cstr). Both live in a
            // heap.
            FDS_FREE(*str);
            *str = sv_to_cstr(val);
            break;
        }
        case FLAG_INT:
            if (!is_integer(val))
            {
                fds_log(FERROR, "invalid integer value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
            }
            *(s32 *)f->ptr = sv_to_int(val);
            break;
        case FLAG_FLOAT:
            *(f32 *)f->ptr = sv_to_float(val);
            break;
        case FLAG_STRING_LIST:
            da_push((da_SV *)f->ptr, val);
            break;
        case FLAG_INT_LIST:
            if (!is_integer(val))
            {
                fds_log(FERROR, "invalid integer value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
            }
            da_push((da_int *)f->ptr, sv_to_int(val));
            break;
        case FLAG_FLOAT_LIST:
            da_push((da_float *)f->ptr, sv_to_float(val));
            break;
        }
        f->set = true;
    }

    /* -------------------------------------------------------------------
     *  Public API
     * ------------------------------------------------------------------- */
    FlagSet *flagset_new(void)
    {
        FlagSet *fs = (FlagSet *)FDS_CALLOC(1, sizeof(*fs));
        if (!fs)
        {
            fds_log(FFATAL, "Out of memory");
        }
        return fs;
    }

    void flagset_free(FlagSet *fs)
    {
        if (!fs)
            return;

        for (usize i = 0; i < fs->count; i++)
        {
            // We free memory for C-strings, because they are guaranteed to lie in the
            // heap
            if (fs->items[i].type == FLAG_STRING)
            {
                FDS_FREE(*(char **)fs->items[i].ptr);
            }

            // We release list buffers (dynamic arrays)
            switch (fs->items[i].type)
            {
            case FLAG_STRING_LIST:
            {
                da_SV *list = (da_SV *)fs->items[i].ptr;
                FDS_FREE(list->items);
                list->items = NULL;
                list->count = list->capacity = 0;
                break;
            }
            case FLAG_INT_LIST:
            {
                da_int *list = (da_int *)fs->items[i].ptr;
                FDS_FREE(list->items);
                list->items = NULL;
                list->count = list->capacity = 0;
                break;
            }
            case FLAG_FLOAT_LIST:
            {
                da_float *list = (da_float *)fs->items[i].ptr;
                FDS_FREE(list->items);
                list->items = NULL;
                list->count = list->capacity = 0;
                break;
            }
            case FLAG_STRING:
            case FLAG_INT:
            case FLAG_FLOAT:
            case FLAG_BOOL:
            default:
                break;
            }

            FDS_FREE(fs->items[i].name);
            FDS_FREE(fs->items[i].defval);
            FDS_FREE(fs->items[i].usage);
        }

        // We release the flag array itself
        if (fs->items)
        {
            FDS_FREE(fs->items);
        }

        // If args was allocated dynamically
        if (fs->args)
        {
            FDS_FREE(fs->args);
        }

        // We release the structure
        FDS_FREE(fs);
    }

    void flagset_var(FlagSet *fs, FlagType type, void *ptr, const char *name,
                     const char *defval, const char *usage)
    {
        Flag f;
        usize name_len = strlen(name) + 1;
        f.name = (char *)FDS_MALLOC(name_len);
        f.defval = fds_strdup(defval);
        f.usage = fds_strdup(usage);
        if (!f.name || !f.defval || !f.usage)
        {
            FDS_FREE(f.name);
            FDS_FREE(f.defval);
            FDS_FREE(f.usage);
            fds_log(FFATAL, "Out of memory");
        }
        memcpy((void *)f.name, name, name_len);
        f.type = type;
        f.ptr = ptr;
        f.set = false;
        f.required = false;

        // For non-list types, set the default value
        if (type == FLAG_STRING)
        {
            // We explicitly allocate the default value in the heap so that set remains
            // false
            char **str = (char **)f.ptr;
            *str = fds_strdup(f.defval);
        }
        else if (type != FLAG_STRING_LIST && type != FLAG_INT_LIST &&
                 type != FLAG_FLOAT_LIST)
        {
            SV def_sv = sv_from_cstr(f.defval);
            set_flag_value(&f, def_sv);
            // For bool, s32, f32, after setting the default, reset set,
            // so that it can be determined whether the flag was explicitly passed.
            f.set = false;
        }

        da_push(fs, f);
    }

    void flagset_required(FlagSet *fs)
    {
        if (fs->count > 0)
        {
            fs->items[fs->count - 1].required = true;
        }
    }

    void flagset_parse(FlagSet *fs, s32 argc, char **argv)
    {
        fs->name = argv[0];

        usize args_max = argc;
        fs->args = (SV *)FDS_MALLOC(args_max * sizeof(SV));
        if (!fs->args)
        {
            fds_log(FFATAL, "Out of memory");
        }
        fs->args_cap = args_max;
        fs->args_count = 0;

        s32 i = 1;
        bool end_of_flags = false;

        while (i < argc)
        {
            SV arg = sv_from_cstr(argv[i]);

            if (!end_of_flags && sv_eq_cstr(arg, "--"))
            {
                end_of_flags = true;
                i++;
                continue;
            }

            if (!end_of_flags && sv_starts_with_char(arg, '-') && arg.count > 1)
            {
                SV rest = arg;

                while (sv_starts_with_char(rest, '-'))
                {
                    sv_consume_char(&rest, '-');
                }

                if (sv_eq_cstr(rest, "help") || sv_eq_cstr(rest, "h"))
                {
                    flagset_usage(fs);
                    exit(0);
                }

                SV name_sv, value_sv = sv_new();
                usize eq_pos = sv_find_char(rest, '=');
                if (eq_pos != SV_NPOS)
                {
                    name_sv = sv_from_parts(rest.data, eq_pos);
                    value_sv =
                        sv_from_parts(rest.data + eq_pos + 1, rest.count - eq_pos - 1);
                }
                else
                {
                    name_sv = rest;
                    value_sv = sv_new();
                }

                Flag *f = find_flag(fs, name_sv);
                if (!f)
                {
                    flagset_usage(fs);
                    fds_log(FERROR, "flag provided but not defined: -%.*s",
                            (s32)name_sv.count, name_sv.data);
                    exit(2);
                }

                if (f->type == FLAG_BOOL && eq_pos == SV_NPOS)
                {
                    set_flag_value(f, sv_new()); // true
                }
                else
                {
                    if (eq_pos == SV_NPOS)
                    {
                        i++;
                        if (i >= argc)
                        {
                            fds_log(FERROR, "flag needs an argument: -%s", f->name);
                            exit(2);
                        }
                        value_sv = sv_from_cstr(argv[i]);
                    }
                    set_flag_value(f, value_sv);
                }
            }
            else
            {
                if (fs->args_count >= fs->args_cap)
                {
                    usize new_cap = fs->args_cap * 2;
                    SV *new_args = (SV *)FDS_REALLOC(fs->args, new_cap * sizeof(SV));
                    if (!new_args)
                    {
                        fds_log(FFATAL, "Out of memory");
                    }
                    fs->args = new_args;
                    fs->args_cap = new_cap;
                }
                fs->args[fs->args_count++] = arg;
            }
            i++;
        }

        // Checking mandatory flags
        for (usize j = 0; j < fs->count; j++)
        {
            Flag *f = &fs->items[j];
            if (f->required && !f->set)
            {
                flagset_usage(fs);
                fds_log(FERROR, "Error: required flag -%s not provided", f->name);
                exit(2);
            }
        }
    }

    usize flagset_narg(FlagSet *fs) { return fs->args_count; }

    SV flagset_arg(FlagSet *fs, usize i)
    {
        if (i >= fs->args_count)
            return sv_new();
        return fs->args[i];
    }

    void flagset_usage(FlagSet *fs)
    {
        if (fs->usage_func)
        {
            fs->usage_func();
            return;
        }

        printf("Usage: %s [options] ...\n", fs->name ? fs->name : "program");
        printf("Options:\n");
        for (usize i = 0; i < fs->count; i++)
        {
            Flag *f = &fs->items[i];
            printf("  -%s", f->name);
            if (f->type == FLAG_STRING || f->type == FLAG_INT || f->type == FLAG_FLOAT)
                printf(" <value>");
            else if (f->type == FLAG_STRING_LIST || f->type == FLAG_INT_LIST ||
                     f->type == FLAG_FLOAT_LIST)
                printf(" <value> (repeatable)");
            if (f->required)
                printf(" [required]");
            printf("\n\t%s (default: %s)\n", f->usage, f->defval);
        }
        printf("  -h, --help\n\tshow this help message\n");
    }

    // Flag parser fuctions End
    // ================================================================================================================

    // Fixed arena fuctions Start
    // ================================================================================================================

    FixedArena fixed_arena_create(usize capacity)
    {
        FixedArena arena = zero;
        arena.data = (unsigned char *)FDS_MALLOC(capacity);
        FDS_ASSERT(
            arena.data,
            "arena.data"); // malloc returned NULL – programmer error (out of memory)
        arena.capacity = capacity;
        return arena;
    }

    FixedArena fixed_arena_create_zero(usize capacity)
    {
        FixedArena arena = zero;
        arena.data = (unsigned char *)FDS_CALLOC(1, capacity);
        FDS_ASSERT(
            arena.data,
            "arena.data"); // malloc returned NULL – programmer error (out of memory)
        arena.capacity = capacity;
        return arena;
    }

    void fixed_arena_free(FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        FDS_FREE(arena->data);
        arena->data = NULL;
        arena->offset = 0;
        arena->capacity = 0;
    }

    void fixed_arena_reset(FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        arena->offset = 0;
    }

    // status information
    usize fixed_arena_used(const FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        return arena->offset;
    }

    usize fixed_arena_available(const FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        return arena->capacity - arena->offset;
    }

    s32 fixed_arena_is_empty(const FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        return arena->offset == 0;
    }

    s32 fixed_arena_contains(const FixedArena *arena, const void *ptr)
    {
        FDS_ASSERT(arena, "arena");
        const unsigned char *p = (const unsigned char *)ptr;
        return (p >= arena->data) && (p < arena->data + arena->offset);
    }

    FixedArenaMark fixed_arena_mark(const FixedArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        return arena->offset;
    }

    void fixed_arena_restore(FixedArena *arena, FixedArenaMark mark)
    {
        FDS_ASSERT(arena, "arena");
        FDS_ASSERT(mark <= arena->offset, "mark <= arena->offset");
        arena->offset = mark;
    }

    // Main allocators
    void *fixed_arena_alloc_align(FixedArena *arena, usize size, usize alignment)
    {
        FDS_ASSERT(arena, "arena");
        FDS_ASSERT(size > 0, "size > 0");
        FDS_ASSERT(alignment > 0, "alignment > 0");
        FDS_ASSERT((alignment & (alignment - 1)) == 0,
                   "(alignment & (alignment - 1)) == 0"); // power of two

        uptr ptr = (uptr)(arena->data + arena->offset);
        uptr aligned = (ptr + alignment - 1) & ~(uptr)(alignment - 1);
        usize padding = aligned - ptr;

        // Protection against overflow
        if (padding > arena->capacity - arena->offset ||
            size > arena->capacity - arena->offset - padding)
        {
            fds_log(FFATAL, "FixedArena out of memory (capacity %zu, needed %zu)",
                    arena->capacity, arena->offset + padding + size);
        }

        arena->offset += padding;
        void *result = arena->data + arena->offset;
        arena->offset += size;
        return result;
    }

    void *fixed_arena_alloc(FixedArena *arena, usize size)
    {
        return fixed_arena_alloc_align(arena, size, sizeof(void *));
    }

    void *fixed_arena_alloc_zero(FixedArena *arena, usize size)
    {
        void *ptr = fixed_arena_alloc(arena, size);
        memset(ptr, 0, size);
        return ptr;
    }

    void *fixed_arena_alloc_array(FixedArena *arena, usize count,
                                  usize element_size)
    {
        // Multiplication overflow check
        usize total;
        if (count > 0 && element_size > SIZE_MAX / count)
        {
            fds_log(FFATAL, "Array size overflow");
        }
        total = count * element_size;
        return fixed_arena_alloc(arena, total);
    }

    // data copying
    void *fixed_arena_memdup(FixedArena *arena, const void *src, usize size)
    {
        void *dst = fixed_arena_alloc(arena, size);
        memcpy(dst, src, size);
        return dst;
    }

    char *fixed_arena_strndup(FixedArena *arena, const char *str, usize len)
    {
        char *dst = (char *)fixed_arena_alloc(arena, len + 1);
        memcpy(dst, str, len);
        dst[len] = '\0';
        return dst;
    }

    char *fixed_arena_strdup(FixedArena *arena, const char *str)
    {
        return fixed_arena_strndup(arena, str, strlen(str));
    }

    // Fixed arena fuctions End
    // ================================================================================================================

    // Growing arena fuctions Start
    // ==============================================================================================================

    static GrowingArenaBlock *growing_arena_block_create(size_t capacity)
    {
        GrowingArenaBlock *block = (GrowingArenaBlock *)FDS_MALLOC(sizeof(*block));
        FDS_ASSERT(block, "block");

        block->data = (unsigned char *)FDS_MALLOC(capacity);
        if (!block->data)
        {
            FDS_FREE(block);
            fds_log(FFATAL, "GrowingArena: failed to allocate block data (%zu bytes)",
                    capacity);
            return NULL;
        }

        block->offset = 0;
        block->capacity = capacity;
        block->next = NULL;
        return block;
    }

    static GrowingArenaBlock *growing_arena_find_block(const GrowingArena *arena,
                                                       const void *ptr)
    {
        if (!arena || !ptr)
            return NULL;

        uintptr_t address = (uintptr_t)ptr;
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
        {
            uintptr_t begin = (uintptr_t)block->data;
            uintptr_t end = begin + block->offset;
            if (address >= begin && address < end)
                return block;
        }

        return NULL;
    }

    GrowingArena growing_arena_create(size_t initial_capacity)
    {
        FDS_ASSERT(initial_capacity > 0, "initial_capacity > 0");

        GrowingArena arena = zero;
        GrowingArenaBlock *block = growing_arena_block_create(initial_capacity);
        arena.first = block;
        arena.current = block;
        arena.initial_capacity = initial_capacity;
        return arena;
    }

    void growing_arena_free(GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");

        GrowingArenaBlock *block = arena->first;
        while (block)
        {
            GrowingArenaBlock *next = block->next;
            FDS_FREE(block->data);
            FDS_FREE(block);
            block = next;
        }

        arena->first = NULL;
        arena->current = NULL;
        arena->initial_capacity = 0;
    }

    void growing_arena_reset(GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");

        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
            block->offset = 0;

        arena->current = arena->first;
    }

    size_t growing_arena_used(const GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");

        size_t total = 0;
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
        {
            if (total > SIZE_MAX - block->offset)
                fds_log(FFATAL, "GrowingArena used size overflow");
            total += block->offset;
        }
        return total;
    }

    size_t growing_arena_capacity(const GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");

        size_t total = 0;
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
        {
            if (total > SIZE_MAX - block->capacity)
                fds_log(FFATAL, "GrowingArena capacity overflow");
            total += block->capacity;
        }
        return total;
    }

    size_t growing_arena_available(const GrowingArena *arena)
    {
        size_t capacity = growing_arena_capacity(arena);
        size_t used = growing_arena_used(arena);
        return capacity - used;
    }

    int growing_arena_is_empty(const GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        return !arena->first || arena->first->offset == 0;
    }

    int growing_arena_contains(const GrowingArena *arena, const void *ptr)
    {
        return growing_arena_find_block(arena, ptr) != NULL;
    }

    GrowingArenaMark growing_arena_mark(const GrowingArena *arena)
    {
        FDS_ASSERT(arena, "arena");
        FDS_ASSERT(arena->current, "arena->current");

        GrowingArenaMark mark = zero;
        mark.block = arena->current;
        mark.offset = arena->current->offset;
        return mark;
    }

    void growing_arena_restore(GrowingArena *arena, GrowingArenaMark mark)
    {
        FDS_ASSERT(arena, "arena");
        FDS_ASSERT(mark.block, "mark.block");

        GrowingArenaBlock *block = arena->first;
        int found = 0;
        while (block)
        {
            if (block == mark.block)
            {
                found = 1;
                break;
            }
            block = block->next;
        }

        FDS_ASSERT(found, "mark belongs to this arena");
        FDS_ASSERT(mark.offset <= mark.block->offset,
                   "mark.offset <= mark.block->offset");

        mark.block->offset = mark.offset;
        for (block = mark.block->next; block; block = block->next)
            block->offset = 0;

        arena->current = mark.block;
    }

    void *growing_arena_alloc_align(GrowingArena *arena, size_t size,
                                    size_t alignment)
    {
        FDS_ASSERT(arena, "arena");
        FDS_ASSERT(arena->current, "arena->current");
        FDS_ASSERT(size > 0, "size > 0");
        FDS_ASSERT(alignment > 0, "alignment > 0");
        FDS_ASSERT((alignment & (alignment - 1)) == 0,
                   "alignment must be a power of two");

        GrowingArenaBlock *block = arena->current;

        uintptr_t ptr = (uintptr_t)(block->data + block->offset);
        uintptr_t aligned = (ptr + alignment - 1) & ~(uintptr_t)(alignment - 1);
        size_t padding = (size_t)(aligned - ptr);

        if (padding <= block->capacity - block->offset &&
            size <= block->capacity - block->offset - padding)
        {
            block->offset += padding;
            void *result = block->data + block->offset;
            block->offset += size;
            return result;
        }

        if (size > SIZE_MAX - (alignment - 1))
            fds_log(FFATAL, "GrowingArena allocation size overflow");

        size_t required = size + alignment - 1;
        size_t new_capacity;

        if (block->capacity > SIZE_MAX / 2)
            new_capacity = required;
        else
            new_capacity = block->capacity * 2;

        if (new_capacity < arena->initial_capacity)
            new_capacity = arena->initial_capacity;
        if (new_capacity < required)
            new_capacity = required;

        GrowingArenaBlock *new_block = growing_arena_block_create(new_capacity);
        block->next = new_block;
        arena->current = new_block;

        uintptr_t new_ptr = (uintptr_t)new_block->data;
        uintptr_t new_aligned =
            (new_ptr + alignment - 1) & ~(uintptr_t)(alignment - 1);
        size_t new_padding = (size_t)(new_aligned - new_ptr);

        FDS_ASSERT(new_padding <= new_block->capacity,
                   "new block alignment padding fits");
        FDS_ASSERT(size <= new_block->capacity - new_padding,
                   "new block allocation fits");

        new_block->offset = new_padding;
        void *result = new_block->data + new_block->offset;
        new_block->offset += size;
        return result;
    }

    void *growing_arena_alloc(GrowingArena *arena, size_t size)
    {
        return growing_arena_alloc_align(arena, size, sizeof(void *));
    }

    void *growing_arena_alloc_zero(GrowingArena *arena, size_t size)
    {
        void *ptr = growing_arena_alloc(arena, size);
        memset(ptr, 0, size);
        return ptr;
    }

    void *growing_arena_alloc_array(GrowingArena *arena, size_t count,
                                    size_t element_size)
    {
        if (count > 0 && element_size > SIZE_MAX / count)
            fds_log(FFATAL, "Array size overflow");

        return growing_arena_alloc(arena, count * element_size);
    }

    void *growing_arena_memdup(GrowingArena *arena, const void *src, size_t size)
    {
        void *dst = growing_arena_alloc(arena, size);
        memcpy(dst, src, size);
        return dst;
    }

    char *growing_arena_strndup(GrowingArena *arena, const char *str, size_t len)
    {
        if (len == SIZE_MAX)
            fds_log(FFATAL, "String size overflow");

        char *dst = (char *)growing_arena_alloc(arena, len + 1);
        memcpy(dst, str, len);
        dst[len] = '\0';
        return dst;
    }

    char *growing_arena_strdup(GrowingArena *arena, const char *str)
    {
        return growing_arena_strndup(arena, str, strlen(str));
    }

    // Growing arena fuctions End
    // ================================================================================================================

    // Temp arena fuctions Start
    // ================================================================================================================

    FixedArena *temp_arena_get(void)
    {
        if (!temp_arena_initialized)
        {
            temp_arena_instance = fixed_arena_create(
                temp_arena_capacity ? temp_arena_capacity : TEMP_ARENA_SIZE);
            temp_arena_initialized = 1;
        }
        return &temp_arena_instance;
    }
    void _temp_arena_thread_cleanup(s32 *dummy)
    {
        (void)dummy; // Avoid the unused variable warning
        temp_arena_destroy();
    }

    void temp_arena_reset(void)
    {
        if (temp_arena_initialized)
        {
            fixed_arena_reset(&temp_arena_instance);
        }
    }

    void temp_arena_destroy(void)
    {
        if (temp_arena_initialized)
        {
            fixed_arena_free(&temp_arena_instance);
            temp_arena_initialized = 0;
        }
    }

    char *temp_arena_sprintf(FixedArena *arena, const char *fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        // We find out the length
        va_list args_copy;
        va_copy(args_copy, args);
        s32 needed = vsnprintf(NULL, 0, fmt, args_copy);
        va_end(args_copy);
        if (needed < 0)
            return NULL;

        usize size = (usize)needed + 1; // +1 for '\0'
        char *buf = (char *)fixed_arena_alloc(arena, size);
        if (!buf)
            return NULL; // If the arena cannot return NULL, then abort

        vsnprintf(buf, size, fmt, args);
        va_end(args);
        return buf;
    }
    void temp_arena_restore_mark(FixedArenaMark *mark)
    {
        if (mark)
            fixed_arena_restore(temp_arena_get(), *mark);
    }

    // Temp arena fuctions End
    // ================================================================================================================

    // INI parse fuctions Start
    // ================================================================================================================

    IniConfig ini_parse_sv(SV content)
    {
        IniConfig config = zero;

        if (content.data == NULL && content.count != 0)
        {
            return config;
        }

        // Copy the source data into the config arena so all SVs remain valid after
        // the caller releases the original buffer or temporary string.
        config.arena = fixed_arena_create(content.count + 2 * MB);
        char *copy =
            (char *)fixed_arena_memdup(&config.arena, content.data, content.count);
        SV local_content = sv_from_parts(copy, content.count);

        // We create a global section (for keys that go to the first [Section])
        IniSection global_sec = zero;
        global_sec.name = sv_from_cstr("GLOBAL");
        da_push(&config, global_sec);

        SV line;
        // sv_next_line independently splits text by '\n' and discards '\r'
        while (sv_next_line(&local_content, &line) == 0)
        {
            sv_trim(&line); // We remove spaces from both sides

            // We skip empty lines and comments (; or #)
            if (line.count == 0 || line.data[0] == ';' || line.data[0] == '#')
            {
                continue;
            }

            // Check if this is the section title: [SectionName]
            if (line.data[0] == '[' && line.data[line.count - 1] == ']')
            {
                SV sec_name = line;
                sv_remove_prefix(&sec_name, 1);
                sv_remove_suffix(&sec_name, 1);
                sv_trim(&sec_name);

                IniSection new_sec = zero;
                new_sec.name = sec_name;
                da_push(&config, new_sec);
            }
            // Otherwise, it is a key-value of the type: key = value
            else
            {
                if (sv_find_char(line, '=') != SIZE_MAX)
                {
                    // sv_split_left cuts off the left part to '=', and in line leaves the
                    // right part
                    SV key = sv_split_left(&line, '=');
                    SV value = line;

                    sv_trim(&key);
                    sv_trim(&value);

                    IniKV kv = {key, value};

                    // We add KV to the current (last added) section
                    IniSection *current_sec = &config.items[config.count - 1];
                    da_push(current_sec, kv);
                }
            }
        }

        return config;
    }

    // The main INI parsing function
    IniConfig ini_parse(const char *filepath)
    {
        IniConfig config = zero;
        usize file_size = fds_get_file_size(filepath);
        // We allocate an arena for reading the file. 2 MB for INI is enough with a
        // margin
        config.arena = fixed_arena_create(file_size + 2 * MB);

        SV content;
        if (fds_file_read_to_arena(filepath, &config.arena, &content) != 0)
        {
            fds_log(FERROR, "Cannot read a file %s", filepath);
            return config;
        }

        // We create a global section (for keys that go to the first [Section])
        IniSection global_sec = zero;
        global_sec.name = sv_from_cstr("GLOBAL");
        da_push(&config, global_sec);

        SV line;
        // sv_next_line independently splits text by '\n' and discards '\r'
        while (sv_next_line(&content, &line) == 0)
        {
            sv_trim(&line); // We remove spaces from both sides

            // We skip empty lines and comments (; or #)
            if (line.count == 0 || line.data[0] == ';' || line.data[0] == '#')
            {
                continue;
            }

            // Check if this is the section title: [SectionName]
            if (line.data[0] == '[' && line.data[line.count - 1] == ']')
            {
                SV sec_name = line;
                sv_remove_prefix(&sec_name, 1);
                sv_remove_suffix(&sec_name, 1);
                sv_trim(&sec_name);

                IniSection new_sec = zero;
                new_sec.name = sec_name;
                da_push(&config, new_sec);
            }
            // Otherwise, it is a key-value of the type: key = value
            else
            {
                if (sv_find_char(line, '=') != SIZE_MAX)
                {
                    // sv_split_left cuts off the left part to '=', and in line leaves the
                    // right part
                    SV key = sv_split_left(&line, '=');
                    SV value = line;

                    sv_trim(&key);
                    sv_trim(&value);

                    IniKV kv = {key, value};

                    // We add KV to the current (last added) section
                    IniSection *current_sec = &config.items[config.count - 1];
                    da_push(current_sec, kv);
                }
            }
        }

        return config;
    }

    // Memory release function (we use a direct loop) INI
    void ini_free(IniConfig *config)
    {
        // We release key arrays inside each section
        for (usize i = 0; i < config->count; i++)
        {
            da_free(&config->items[i]);
        }
        // We release the array of the sections themselves
        da_free(config);
        // We release the arena with the original text
        fixed_arena_free(&config->arena);
    }

    // Helper function for debugging INI output
    void ini_print(const IniConfig *config)
    {
        // We use your da_foreach iterator
        da_foreach(IniSection, sec, config)
        {
            // We skip the output of the global section if it is empty
            if (sv_eq_cstr(sec->name, "GLOBAL") && sec->count == 0)
                continue;

            printf("[" SV_FMT "]\n", SV_ARGS(sec->name));

            da_foreach(IniKV, kv, sec)
            {
                printf("  " SV_FMT " = " SV_FMT "\n", SV_ARGS(kv->key),
                       SV_ARGS(kv->value));
            }
        }
    }

    // Get value from config return  SV
    SV ini_get(const IniConfig *config, const char *section, const char *key)
    {
        SV target_sec = sv_from_cstr(section);
        SV target_key = sv_from_cstr(key);

        da_foreach(IniSection, sec, config)
        {
            if (sv_eq(sec->name, target_sec))
            {
                da_foreach(IniKV, kv, sec)
                {
                    if (sv_eq(kv->key, target_key))
                    {
                        return kv->value;
                    }
                }
            }
        }

        // If not found, we return an empty SV
        return sv_new();
    }
    // Return value by sv but if not found value in config return default  INI
    SV ini_get_sv(const IniConfig *config, const char *section, const char *key,
                  const char *default_val)
    {
        SV target_sec = sv_from_cstr(section);
        SV target_key = sv_from_cstr(key);

        da_foreach(IniSection, sec, config)
        {
            if (sv_eq(sec->name, target_sec))
            {
                da_foreach(IniKV, kv, sec)
                {
                    if (sv_eq(kv->key, target_key))
                    {
                        return kv->value;
                    }
                }
            }
        }

        // If not found - return the default value (or an empty SV)
        return default_val ? sv_from_cstr(default_val) : sv_new();
    }

    // 2. Obtaining an integer (s32) INI
    s32 ini_get_int(const IniConfig *config, const char *section, const char *key,
                    s32 default_val)
    {
        SV val = ini_get_sv(config, section, key, NULL);
        if (val.count == 0)
            return default_val;

        // SV does not have a null terminator, so we copy it to a safe local buffer
        char buf[128] = zero;
        usize len = val.count < sizeof(buf) - 1 ? val.count : sizeof(buf) - 1;
        memcpy(buf, val.data, len);

        return atoi(buf);
    }

    // 3. Obtaining a number with a floating point (f32) INI
    f32 ini_get_float(const IniConfig *config, const char *section, const char *key,
                      f32 default_val)
    {
        SV val = ini_get_sv(config, section, key, NULL);
        if (val.count == 0)
            return default_val;

        char buf[128] = zero;
        usize len = val.count < sizeof(buf) - 1 ? val.count : sizeof(buf) - 1;
        memcpy(buf, val.data, len);

        return strtof(buf, NULL);
    }

    // 4. Getting the boolean value (true/1/yes) of the INI
    s32 ini_get_bool(const IniConfig *config, const char *section, const char *key,
                     s32 default_val)
    {
        SV val = ini_get_sv(config, section, key, NULL);
        if (val.count == 0)
            return default_val;

        // Support for various recording options
        if (sv_eq_cstr(val, "1") || sv_eq_cstr(val, "true") || sv_eq_cstr(val, "yes"))
            return 1;
        if (sv_eq_cstr(val, "0") || sv_eq_cstr(val, "false") || sv_eq_cstr(val, "no"))
            return 0;

        return default_val;
    }

    // 5. Obtaining the C-line (allocated in the temporary arena) of the INI
    // Memory will be freed automatically when temp_arena is reset or thread is
    // terminated!
    char *ini_get_temp_cstr(const IniConfig *config, const char *section,
                            const char *key, const char *default_val)
    {
        SV val = ini_get_sv(config, section, key, default_val);
        if (val.count == 0)
            return NULL;

        // We use your temp_arena for zero-friction allocation
        return fixed_arena_strndup(temp_arena_get(), val.data, val.count);
    }

    static IniKV *ini_find(IniConfig *config, SV section, SV key)
    {
        da_foreach(IniSection, sec, config)
        {
            if (!sv_eq(sec->name, section))
                continue;
            da_foreach(IniKV, kv, sec)
            {
                if (sv_eq(kv->key, key))
                    return kv;
            }
        }
        return NULL;
    }

    static const char *ini_section_name(const char *section)
    {
        return (section && section[0]) ? section : "GLOBAL";
    }

    // Copies a string into the config arena. Fails instead of overflowing it.
    static bool ini_copy(IniConfig *config, const char *str, SV *out)
    {
        usize len = strlen(str);
        if (fixed_arena_available(&config->arena) < len + 64)
            return false;
        *out = sv_from_parts(fixed_arena_strndup(&config->arena, str, len), len);
        return true;
    }

    bool ini_set(IniConfig *config, const char *section, const char *key,
                 const char *value)
    {
        if (!config || !key || !value)
            return false;
        section = ini_section_name(section);

        // Reject input that would break the file structure
        if (!key[0] || strchr("[;#", key[0]) || strpbrk(key, "=\r\n") ||
            strpbrk(value, "\r\n") || strpbrk(section, "\r\n"))
            return false;

        if (!config->arena.data)
            config->arena = fixed_arena_create(2 * MB);

        if (config->count == 0)
        {
            IniSection global_sec = zero;
            global_sec.name = sv_from_cstr("GLOBAL");
            da_push(config, global_sec);
        }

        SV new_value;
        IniKV *kv = ini_find(config, sv_from_cstr(section), sv_from_cstr(key));
        if (kv)
        {
            if (sv_eq_cstr(kv->value, value))
                return true; // nothing changed, do not waste arena memory
            if (!ini_copy(config, value, &new_value))
                return false;
            kv->value = new_value;
            return true;
        }

        IniSection *target = NULL;
        da_foreach(IniSection, sec, config)
        {
            if (sv_eq(sec->name, sv_from_cstr(section)))
            {
                target = sec;
                break;
            }
        }

        IniKV new_kv = zero;
        if (!ini_copy(config, key, &new_kv.key) ||
            !ini_copy(config, value, &new_kv.value))
            return false;

        if (!target)
        {
            IniSection new_sec = zero;
            if (!ini_copy(config, section, &new_sec.name))
                return false;
            da_push(config, new_sec);
            target = &config->items[config->count - 1];
        }

        da_push(target, new_kv);
        return true;
    }

    bool ini_set_int(IniConfig *config, const char *section, const char *key,
                     s32 value)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d", (int)value);
        return ini_set(config, section, key, buf);
    }

    bool ini_set_float(IniConfig *config, const char *section, const char *key,
                       f32 value)
    {
        char buf[64];
        // Shortest text that reads back as the same number (0.8, not 0.800000012)
        for (int digits = 6; digits <= 9; digits++)
        {
            snprintf(buf, sizeof(buf), "%.*g", digits, (double)value);
            if (strtof(buf, NULL) == value)
                break;
        }
        return ini_set(config, section, key, buf);
    }

    bool ini_set_bool(IniConfig *config, const char *section, const char *key,
                      s32 value)
    {
        return ini_set(config, section, key, value ? "true" : "false");
    }

    bool ini_remove(IniConfig *config, const char *section, const char *key)
    {
        if (!config || !key)
            return false;
        SV sec_name = sv_from_cstr(ini_section_name(section));
        SV key_name = sv_from_cstr(key);
        bool removed = false;

        da_foreach(IniSection, sec, config)
        {
            if (!sv_eq(sec->name, sec_name))
                continue;
            for (usize i = 0; i < sec->count;)
            {
                if (sv_eq(sec->items[i].key, key_name))
                {
                    da_remove(sec, i);
                    removed = true;
                }
                else
                    ++i;
            }
        }
        return removed;
    }

    // Appends keys that exist in memory but not yet in the file
    static void ini_emit_new(SB *out, IniConfig *config, SV section,
                             const char *eol)
    {
        da_foreach(IniSection, sec, config)
        {
            if (!sv_eq(sec->name, section))
                continue;
            da_foreach(IniKV, kv, sec)
            {
                if (kv->save_state != 0)
                    continue;
                if (out->count > 0 && out->items[out->count - 1] != '\n')
                    sb_append(out, eol);
                sb_append_sv(out, kv->key);
                sb_append(out, " = ");
                sb_append_sv(out, kv->value);
                sb_append(out, eol);
                kv->save_state = 2;
            }
        }
    }

    // Takes the next line. `full` keeps the line ending, `trimmed` does not.
    static bool ini_next_raw(SV *text, SV *full, SV *trimmed)
    {
        if (text->count == 0)
            return false;
        usize i = 0;
        while (i < text->count && text->data[i] != '\n')
            i++;
        if (i < text->count)
            i++;
        *full = sv_from_parts(text->data, i);
        *trimmed = *full;
        sv_trim(trimmed);
        sv_remove_prefix(text, i);
        return true;
    }

    static bool ini_is_header(SV line)
    {
        return line.count > 0 && line.data[0] == '[' &&
               line.data[line.count - 1] == ']';
    }

    static bool ini_is_kv(SV line)
    {
        return line.count > 0 && line.data[0] != ';' && line.data[0] != '#' &&
               !ini_is_header(line) && sv_find_char(line, '=') != SIZE_MAX;
    }

    static SV ini_header_name(SV line)
    {
        sv_remove_prefix(&line, 1);
        sv_remove_suffix(&line, 1);
        sv_trim(&line);
        return line;
    }

    bool ini_save(IniConfig *config, const char *filepath)
    {
        if (!config || !filepath)
            return false;

        SB src = zero;
        // Never overwrite an existing file that we could not read
        if (fds_file_exists(filepath) == 0 &&
            fds_file_read_to_sb(filepath, &src) != 0)
        {
            sb_free(&src);
            return false;
        }
        SV original = sb_to_sv(&src);
        const char *eol = "\n";
        for (usize i = 1; i < original.count; i++)
        {
            if (original.data[i] == '\n')
            {
                eol = original.data[i - 1] == '\r' ? "\r\n" : "\n";
                break;
            }
        }

        da_foreach(IniSection, sec, config)
        {
            da_foreach(IniKV, kv, sec) { kv->save_state = 0; }
        }

        // Pass 1: mark the keys that are already in the file
        SV text = original, full, line;
        SV current = sv_from_cstr("GLOBAL");
        while (ini_next_raw(&text, &full, &line))
        {
            if (ini_is_header(line))
                current = ini_header_name(line);
            else if (ini_is_kv(line))
            {
                SV key = sv_split_left(&line, '=');
                sv_trim(&key);
                da_foreach(IniSection, sec, config)
                {
                    if (!sv_eq(sec->name, current))
                        continue;
                    da_foreach(IniKV, kv, sec)
                    {
                        if (sv_eq(kv->key, key))
                            kv->save_state = 1;
                    }
                }
            }
        }

        // Pass 2: rebuild the file. Blank lines and comments are held back, so
        // new keys land right after the last key of their section.
        SB out = zero;
        SB held = zero;
        text = original;
        current = sv_from_cstr("GLOBAL");
        while (ini_next_raw(&text, &full, &line))
        {
            if (line.count == 0 || line.data[0] == ';' || line.data[0] == '#')
            {
                sb_append_sv(&held, full);
                continue;
            }

            if (ini_is_header(line))
            {
                ini_emit_new(&out, config, current, eol);
                current = ini_header_name(line);
            }
            sb_append_sv(&out, sb_to_sv(&held));
            held.count = 0;

            if (!ini_is_kv(line))
            {
                sb_append_sv(&out, full);
                continue;
            }

            SV rest = line;
            SV key = sv_split_left(&rest, '=');
            sv_trim(&key);
            sv_trim(&rest);

            IniKV *kv = ini_find(config, current, key);
            if (!kv)
                continue; // removed with ini_remove

            bool first = kv->save_state == 1;
            kv->save_state = 2;
            if (!first || sv_eq(kv->value, rest))
            {
                sb_append_sv(&out, full); // unchanged: copy byte for byte
                continue;
            }

            // Keep "key = " as it was written, replace only the value
            usize pos = 0;
            while (full.data[pos] != '=')
                pos++;
            pos++;
            while (pos < full.count && (full.data[pos] == ' ' || full.data[pos] == '\t'))
                pos++;
            sb_append_sv(&out, sv_from_parts(full.data, pos));
            sb_append_sv(&out, kv->value);
            if (full.data[full.count - 1] == '\n')
                sb_append(&out, eol);
        }
        ini_emit_new(&out, config, current, eol);
        sb_append_sv(&out, sb_to_sv(&held));

        // Sections that are not in the file at all
        da_foreach(IniSection, sec, config)
        {
            bool has_new = false;
            da_foreach(IniKV, kv, sec)
            {
                if (kv->save_state == 0)
                    has_new = true;
            }
            if (!has_new)
                continue;

            if (!sv_eq_cstr(sec->name, "GLOBAL"))
            {
                if (out.count > 0)
                {
                    if (out.items[out.count - 1] != '\n')
                        sb_append(&out, eol);
                    sb_append(&out, eol);
                }
                sb_append(&out, "[");
                sb_append_sv(&out, sec->name);
                sb_append(&out, "]");
                sb_append(&out, eol);
            }
            ini_emit_new(&out, config, sec->name, eol);
        }

        // Write to a temporary file first, then replace the original
        SB tmp = zero;
        sb_append(&tmp, filepath);
        sb_append(&tmp, ".tmp");
        sb_append_null(&tmp);

        bool ok = fds_file_write_sb(tmp.items, &out) == 0;
        if (ok)
        {
#ifdef _WIN32
            // fds_rename cannot replace an existing file on Windows
            ok = MoveFileExA(tmp.items, filepath, MOVEFILE_REPLACE_EXISTING) != 0;
#else
            ok = fds_rename(tmp.items, filepath) == 0;
#endif
            if (!ok)
                fds_file_delete(tmp.items);
        }

        sb_free(&tmp);
        sb_free(&held);
        sb_free(&out);
        sb_free(&src);
        return ok;
    }

    // INI parse fuctions End
    // ================================================================================================================

    // Time utils fuctions Start
    // ================================================================================================================
    // returns the current time in seconds as a floating-point number
    f64 fds_time_now(void)
    {
#ifdef _WIN32
        if (fds_g_timer_frequency == 0.0)
        {
            LARGE_INTEGER freq;
            QueryPerformanceFrequency(&freq);
            fds_g_timer_frequency = (f64)freq.QuadPart;
        }
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return (f64)counter.QuadPart / fds_g_timer_frequency;
#else
        struct timespec ts;
        // CLOCK_MONOTONIC
        clock_gettime(CLOCK_MONOTONIC, &ts);
        return (f64)ts.tv_sec + (f64)ts.tv_nsec / 1000000000.0;
#endif
    }

    void fds_sleep_ms(s32 milliseconds)
    {
#ifdef _WIN32
        Sleep(milliseconds);
#else
        struct timespec ts;
        ts.tv_sec = milliseconds / 1000;
        ts.tv_nsec = (milliseconds % 1000) * 1000000;
        nanosleep(&ts, NULL);
#endif
    }
    // Time utils fuctions End
    // ================================================================================================================

    // FDS files and folders fuctions Start
    // ================================================================================================================

    usize fds_get_file_size(const char *filepath)
    {
#if defined(_WIN32) || defined(_WIN64)
        struct _stat64 st;
        if (_stat64(filepath, &st) != 0)
        {
            return (usize)-1; // Error (file not found or not accessible)
        }
#else
        struct stat st;
        if (stat(filepath, &st) != 0)
        {
            return (usize)-1; // Error
        }
#endif
        return (usize)st.st_size;
    }

    s32 fds_file_read_to_arena(const char *filepath, FixedArena *arena,
                               SV *out_sv)
    {
        if (!filepath || !arena || !out_sv)
            return 1;

        FILE *f = fopen(filepath, "rb");
        if (!f)
            return 1;

        fseek(f, 0, SEEK_END);
        long fsize = ftell(f);
        fseek(f, 0, SEEK_SET);

        if (fsize < 0)
        {
            fclose(f);
            return 1;
        }

        /* We allocate memory in the arena (+1 for the null terminator, if you
         * suddenly need it) */
        char *buffer = (char *)fixed_arena_alloc(arena, (usize)fsize + 1);

        usize read_bytes = fread(buffer, 1, (usize)fsize, f);
        if (read_bytes != (usize)fsize && ferror(f))
        {
            fclose(f);
            return 1;
        }

        buffer[read_bytes] = '\0';

        out_sv->data = buffer;
        out_sv->count = read_bytes;

        fclose(f);
        return 0;
    }

    s32 fds_file_read_to_sb(const char *filepath, SB *out_sb)
    {
        if (!filepath || !out_sb)
            return 1;

        FILE *f = fopen(filepath, "rb");
        if (!f)
            return 1;

        fseek(f, 0, SEEK_END);
        long fsize = ftell(f);
        fseek(f, 0, SEEK_SET);

        if (fsize < 0)
        {
            fclose(f);
            return 1;
        }

        /* We guarantee that SB will have enough space for the file */
        sb_grow(out_sb, (usize)fsize + 1);

        usize read_bytes = fread(out_sb->items + out_sb->count, 1, (usize)fsize, f);
        if (read_bytes != (usize)fsize && ferror(f))
        {
            fclose(f);
            return 1;
        }

        out_sb->count += read_bytes;
        out_sb->items[out_sb->count] = '\0';

        fclose(f);
        return 0;
    }

    s32 fds_file_write_sv(const char *filepath, SV content)
    {
        if (!filepath)
            return 1;

        FILE *f = fopen(filepath, "wb");
        if (!f)
            return 1;

        if (content.count > 0 && content.data)
        {
            usize written = fwrite(content.data, 1, content.count, f);
            if (written != content.count)
            {
                fclose(f);
                return 1;
            }
        }

        fclose(f);
        return 0;
    }

    s32 fds_file_append_sv(const char *filepath, SV content)
    {
        if (!filepath)
            return 1;

        FILE *f = fopen(filepath, "ab");
        if (!f)
            return 1;

        if (content.count > 0 && content.data)
        {
            usize written = fwrite(content.data, 1, content.count, f);
            if (written != content.count)
            {
                fclose(f);
                return 1;
            }
        }

        fclose(f);
        return 0;
    }

    /* Returns 0 and writes the extension (no dot) to out_ext, or 1 if there is no
     * extension */
    s32 fds_path_extension(SV filepath, SV *out_ext)
    {
        if (!out_ext)
            return 1;

        usize dot_idx = sv_rfind_char(filepath, '.');
        usize slash_idx = sv_rfind_char(filepath, '/');   /* For Linux/compiler paths */
        usize bslash_idx = sv_rfind_char(filepath, '\\'); /* For Windows/Win32 API */

        /* If there is no dot, or it is BEFORE the slash (for example, folder.a/file)
         */
        if (dot_idx == SIZE_MAX || (slash_idx != SIZE_MAX && dot_idx < slash_idx) ||
            (bslash_idx != SIZE_MAX && dot_idx < bslash_idx))
        {
            *out_ext = sv_new();
            return 1;
        }

        *out_ext =
            sv_from_parts(filepath.data + dot_idx + 1, filepath.count - dot_idx - 1);
        return 0;
    }
    s32 fds_file_write_sb(const char *filepath, const SB *sb)
    {
        if (!filepath || !sb)
            return 1;
        /* We use the existing logic through zero-copy conversion */
        return fds_file_write_sv(filepath, sb_to_sv(sb));
    }

    s32 fds_file_append_sb(const char *filepath, const SB *sb)
    {
        if (!filepath || !sb)
            return 1;
        return fds_file_append_sv(filepath, sb_to_sv(sb));
    }
#ifdef _WIN32

#else
#include <sys/stat.h>
#endif

    // Returns the time the file was last modified. Returns (time_t)-1 on error.
    time_t fds_get_file_mtime(const char *path)
    {
        if (path == NULL)
        {
            return (time_t)-1;
        }

#ifdef _WIN32
        WIN32_FILE_ATTRIBUTE_DATA file_info;

        if (!GetFileAttributesExA(path, GetFileExInfoStandard, &file_info))
        {
            return (time_t)-1;
        }

        ULARGE_INTEGER ull;
        ull.LowPart = file_info.ftLastWriteTime.dwLowDateTime;
        ull.HighPart = file_info.ftLastWriteTime.dwHighDateTime;

        /* FILETIME counts in 100-nanosecond intervals
        dated January 1, 1601 (UTC).
        time_t is usually counted in seconds since January 1, 1970 (UTC). */
        const unsigned long long FILE_TIME_OFFSET = 116444736000000000ULL;

        return (time_t)((ull.QuadPart - FILE_TIME_OFFSET) / 10000000ULL);
#else
        struct stat file_stat;

        if (stat(path, &file_stat) != 0)
        {
            return (time_t)-1;
        }

        return file_stat.st_mtime;
#endif
    }
#ifdef _WIN32
    wchar_t *fds_win32_utf8_to_utf16(const char *utf8_str)
    {
        if (!utf8_str)
            return NULL;

        /* We find out the required size of the buffer */
        s32 req_len = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, NULL, 0);
        if (req_len == 0)
            return NULL;

        /* We allocate memory */
        wchar_t *wstr = (wchar_t *)FDS_MALLOC(req_len * sizeof(wchar_t));
        if (!wstr)
            return NULL;

        /* We carry out the conversion */
        MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, wstr, req_len);
        return wstr;
    }
    s32 fds_file_delete(const char *filepath)
    {
        if (!filepath)
            return 1;
        if (DeleteFileA(filepath) != 0)
        {
            return 0;
        }
        return 1;
    }

    s32 fds_dir_delete(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        if (RemoveDirectoryA(dirpath) != 0)
        {
            return 0;
        }
        return 1;
    }
    s32 fds_dir_create(const char *dirpath)
    {
        if (!dirpath)
            return 1;

        /* CreateDirectoryA returns a non-zero value on success */
        if (CreateDirectoryA(dirpath, NULL) != 0)
        {
            return 0;
        }

        /* If necessary, here you can check GetLastError() == ERROR_ALREADY_EXISTS,
         * but in a strict paradigm, if it failed to create - it's an error. */
        return 1;
    }

    s32 fds_rename(const char *oldpath, const char *newpath)
    {
        if (!oldpath || !newpath)
            return 1;

        /* MoveFileA works for both files and folders.
         * Returns a non-zero value on success. */
        if (MoveFileA(oldpath, newpath) != 0)
        {
            return 0;
        }

        return 1;
    }
    s32 fds_file_exists(const char *filepath)
    {
        if (!filepath)
            return 1;
        DWORD attr = GetFileAttributesA(filepath);
        if (attr == INVALID_FILE_ATTRIBUTES)
            return 1;
        /* If it's a directory, it's not a file */
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
    }

    s32 fds_dir_exists(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        DWORD attr = GetFileAttributesA(dirpath);
        if (attr == INVALID_FILE_ATTRIBUTES)
            return 1;
        /* We check the flag of the directory */
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? 0 : 1;
    }

    s32 fds_dir_iter_open(const char *dirpath, FdsDirIter *iter)
    {
        if (!dirpath || !iter)
            return 1;

        char search_path[MAX_PATH];
        /* Windows FindFirstFile requires the format "C:\Folder\*" */
        snprintf(search_path, sizeof(search_path), "%s\\*", dirpath);

        WIN32_FIND_DATAA *fd =
            (WIN32_FIND_DATAA *)FDS_MALLOC(sizeof(WIN32_FIND_DATAA));
        if (!fd)
            return 1;

        HANDLE hFind = FindFirstFileA(search_path, fd);
        if (hFind == INVALID_HANDLE_VALUE)
        {
            FDS_FREE(fd);
            return 1;
        }

        iter->internal_handle = hFind;
        iter->internal_find_data = fd;
        iter->is_first = 1;
        return 0;
    }

    s32 fds_dir_iter_next(FdsDirIter *iter, SV *out_name, s32 *out_is_dir)
    {
        if (!iter || !out_name)
            return 1;

        HANDLE hFind = (HANDLE)iter->internal_handle;
        WIN32_FIND_DATAA *fd = (WIN32_FIND_DATAA *)iter->internal_find_data;

        if (!iter->is_first)
        {
            if (!FindNextFileA(hFind, fd))
                return 1;
        }
        iter->is_first = 0;

        /* Skip system navigation directories "." and ".." */
        while (strcmp(fd->cFileName, ".") == 0 || strcmp(fd->cFileName, "..") == 0)
        {
            if (!FindNextFileA(hFind, fd))
                return 1;
        }

        *out_name = sv_from_cstr(fd->cFileName);

        if (out_is_dir)
        {
            *out_is_dir = (fd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
        }
        return 0;
    }

    void fds_dir_iter_close(FdsDirIter *iter)
    {
        if (!iter)
            return;
        if (iter->internal_handle && iter->internal_handle != INVALID_HANDLE_VALUE)
        {
            FindClose((HANDLE)iter->internal_handle);
        }
        if (iter->internal_find_data)
        {
            FDS_FREE(iter->internal_find_data);
        }
        iter->internal_handle = NULL;
        iter->internal_find_data = NULL;
    }

#else // UNIX
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

    s32 fds_file_delete(const char *filepath)
    {
        if (!filepath)
            return 1;
        /* unlink() returns 0 on success */
        if (unlink(filepath) == 0)
        {
            return 0;
        }
        return 1;
    }

    s32 fds_dir_delete(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        /* rmdir() returns 0 on success */
        if (rmdir(dirpath) == 0)
        {
            return 0;
        }
        return 1;
    }

    s32 fds_dir_create(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        if (mkdir(dirpath, 0755) == 0)
            return 0;
        return 1;
    }

    s32 fds_rename(const char *oldpath, const char *newpath)
    {
        if (!oldpath || !newpath)
            return 1;
        return rename(oldpath, newpath) == 0 ? 0 : 1;
    }

    s32 fds_file_exists(const char *filepath)
    {
        if (!filepath)
            return 1;
        struct stat st;
        if (stat(filepath, &st) != 0)
            return 1;
        return S_ISREG(st.st_mode) ? 0 : 1;
    }

    s32 fds_dir_exists(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        struct stat st;
        if (stat(dirpath, &st) != 0)
            return 1;
        return S_ISDIR(st.st_mode) ? 0 : 1;
    }

    s32 fds_dir_iter_open(const char *dirpath, FdsDirIter *iter)
    {
        if (!dirpath || !iter)
            return 1;

        DIR *d = opendir(dirpath);
        if (!d)
            return 1;

        memset(iter, 0, sizeof(*iter));
        iter->internal_handle = d;
        iter->internal_find_data = fds_strdup(dirpath);
        return 0;
    }

    s32 fds_dir_iter_next(FdsDirIter *iter, SV *out_name, s32 *out_is_dir)
    {
        if (!iter || !out_name)
            return 1;

        DIR *d = (DIR *)iter->internal_handle;
        struct dirent *dir;

        while ((dir = readdir(d)) != NULL)
        {
            if (strcmp(dir->d_name, ".") == 0 || strcmp(dir->d_name, "..") == 0)
            {
                continue; /* We skip it */
            }

            *out_name = sv_from_cstr(dir->d_name);

            if (out_is_dir)
            {
                s32 is_dir = (dir->d_type == DT_DIR);
                if (dir->d_type == DT_UNKNOWN || dir->d_type == DT_LNK)
                {
                    const char *base = (const char *)iter->internal_find_data;
                    char full[2048];
                    snprintf(full, sizeof(full), "%s/%s", base ? base : ".", dir->d_name);
                    struct stat st;
                    is_dir = (stat(full, &st) == 0 && S_ISDIR(st.st_mode)) ? 1 : 0;
                }
                *out_is_dir = is_dir;
            }
            return 0;
        }
        return 1; /* Items have run out */
    }

    void fds_dir_iter_close(FdsDirIter *iter)
    {
        if (!iter)
            return;
        if (iter->internal_handle)
        {
            closedir((DIR *)iter->internal_handle);
        }
        if (iter->internal_find_data)
        {
            FDS_FREE(iter->internal_find_data);
        }
        iter->internal_handle = NULL;
        iter->internal_find_data = NULL;
    }
#endif

    // Work on both platforms: they only call the per-platform functions above.
    s32 fds_file_delete_force(const char *filepath)
    {
        if (!filepath)
            return 1;

#ifdef _WIN32
        /* We convert the path to UTF-16 so that the Cyrillic alphabet works */
        wchar_t *wpath = fds_win32_utf8_to_utf16(filepath);
        if (!wpath)
            return 1;

        /* Remove the "Read-Only" attribute.
         * This is often needed to remove files from folders like .git/ */
        SetFileAttributesW(wpath, FILE_ATTRIBUTE_NORMAL);

        s32 result = (DeleteFileW(wpath) != 0) ? 0 : 1;
        FDS_FREE(wpath);
        return result;
#else
        /* In Linux/POSIX, everything is much easier, because the system natively
         * works with UTF-8 */
        return fds_file_delete(filepath);
#endif
    }
    s32 fds_dir_delete_force(const char *dirpath)
    {
        if (!dirpath)
            return 1;

        FdsDirIter iter;
        /* Open the folder iterator */
        if (fds_dir_iter_open(dirpath, &iter) != 0)
        {
            return 1; /* The folder does not exist or cannot be accessed */
        }

        SV item_name;
        s32 is_dir;
        s32 has_errors = 0;

        /* We go through all the content */
        while (fds_dir_iter_next(&iter, &item_name, &is_dir) == 0)
        {
            /* Form the full path to the file/folder: dirpath + "/" + item_name */
            SB full_path = sb_from_cstr(dirpath);

            /* Add a separator if there is none */
            if (full_path.count > 0 && full_path.items[full_path.count - 1] != '/' &&
                full_path.items[full_path.count - 1] != '\\')
            {
                sb_append_char(&full_path, '/');
            }
            sb_append_sv(&full_path, item_name);

            /* We convert SB into a classic C-string for further transmission */
            char *path_cstr = sb_to_cstr(&full_path);

            if (is_dir)
            {
                /* We recursively dive into the subfolder */
                if (fds_dir_delete_force(path_cstr) != 0)
                {
                    has_errors = 1;
                }
            }
            else
            {
                /* We delete the file */
                if (fds_file_delete_force(path_cstr) != 0)
                {
                    has_errors = 1;
                }
            }

            /* Be sure to free the builder's memory at each iteration */
            sb_free(&full_path);
        }
        fds_dir_iter_close(&iter);

/* Now that the folder is empty, delete it itself.
 * Let's apply the Wide-API for Windows so that the Cyrillic alphabet in the
 * name of the folder itself also works. */
#ifdef _WIN32
        wchar_t *wdir = fds_win32_utf8_to_utf16(dirpath);
        if (!wdir)
            return 1;

        SetFileAttributesW(wdir, FILE_ATTRIBUTE_NORMAL);
        s32 dir_result = (RemoveDirectoryW(wdir) != 0) ? 0 : 1;
        FDS_FREE(wdir);

        return (has_errors == 0 && dir_result == 0) ? 0 : 1;
#else
        s32 dir_result = fds_dir_delete(dirpath);
        return (has_errors == 0 && dir_result == 0) ? 0 : 1;
#endif
    }

    static inline block_header *header_from_ptr(void *ptr)
    {
        if (!ptr)
            return NULL;
        block_header *h = (block_header *)((char *)ptr - HEADER_SIZE);
        if (h->magic != FDS_MAGIC)
        {
            fds_log(FERROR, "Invalid or corrupted block header at %p!\n", ptr);
            return NULL;
        }
        return h;
    }

    static void *ptr_from_header(block_header *h)
    {
        return (void *)((char *)h + HEADER_SIZE);
    }

    static block_header *raw_alloc_block(fds_allocator *owner, usize size)
    {
        if (size > SIZE_MAX - HEADER_SIZE)
            return NULL;

        block_header *h = (block_header *)malloc(HEADER_SIZE + size);
        if (!h)
            return NULL;

        h->magic = FDS_MAGIC;
        h->owner = owner;
        h->size = size;
        h->next = NULL;
        h->prev = NULL;
        h->inbox_next = NULL;
        h->is_tmp = 0;
        h->is_permanent = 0;
        h->is_remote_free = 0;
#ifdef DEBUG_MEM
        h->file = NULL;
        h->line = 0;
#endif
        return h;
    }

    static void raw_free_block(block_header *h)
    {
        if (!h)
            return;
        h->magic = 0;
        h->owner = NULL;
        free(h);
    }
    static void list_remove(block_header **head, block_header *target)
    {
        if (target->prev)
        {
            target->prev->next = target->next;
        }
        else if (*head == target)
        {
            *head = target->next;
        }
        if (target->next)
        {
            target->next->prev = target->prev;
        }
        target->prev = NULL;
        target->next = NULL;
    }

    static void list_push(block_header **head, block_header *h)
    {
        h->next = *head;
        h->prev = NULL;
        if (*head)
        {
            (*head)->prev = h;
        }
        *head = h;
    }

    // ---------------------------------------------------------------------------
    // Ownership / cross-thread plumbing
    // ---------------------------------------------------------------------------
    static inline bool alloc_owned(const fds_allocator *a)
    {
        return a->owner_tid == fds_thread_self_id();
    }

    // Block bookkeeping that only the owner thread may do.
    static void acct_add(fds_allocator *a, const block_header *h)
    {
        a->live_blocks_count++;
#ifdef DEBUG_MEM
        a->stats_current_allocated += h->size;
        if (a->stats_current_allocated > a->stats_peak_allocated)
            a->stats_peak_allocated = a->stats_current_allocated;
#else
        (void)h;
#endif
    }

    static void acct_remove(fds_allocator *a, const block_header *h)
    {
        if (a->live_blocks_count > 0)
            a->live_blocks_count--;
#ifdef DEBUG_MEM
        a->stats_current_allocated = a->stats_current_allocated >= h->size
                                         ? a->stats_current_allocated - h->size
                                         : 0;
#else
        (void)h;
#endif
    }

    // Unlinks and releases a block that is in `owner`'s own lists. Owner thread
    // only (or the destroying thread once no one else uses the allocator).
    static void free_block_local(fds_allocator *owner, block_header *h)
    {
        if (h->is_tmp)
        {
            list_remove((block_header **)&owner->tmp_active, h);
        }
        else
        {
            list_remove((block_header **)&owner->all_blocks, h);
            if (owner->live_blocks_count > 0)
                owner->live_blocks_count--;
#ifdef DEBUG_MEM
            owner->stats_free_count++;
            if (owner->stats_current_allocated >= h->size)
            {
                owner->stats_current_allocated -= h->size;
            }
            else
            {
                owner->stats_current_allocated = 0;
            }
            owner->stats_total_freed += h->size;
#endif
        }
        raw_free_block(h);
    }

    // Lock-free push of the chain first..last (linked via inbox_next) onto
    // dst->inbox. Safe from any thread. The owner only ever takes the WHOLE stack
    // with one exchange, so there is no ABA problem.
    static void inbox_push(fds_allocator *dst, block_header *first,
                           block_header *last)
    {
        void *old = __atomic_load_n(&dst->inbox, __ATOMIC_RELAXED);
        do
        {
            last->inbox_next = (block_header *)old;
        } while (!__atomic_compare_exchange_n(&dst->inbox, &old, (void *)first, false,
                                              __ATOMIC_RELEASE, __ATOMIC_RELAXED));
    }

    // Applies everything other threads left in the inbox: adopts transferred
    // blocks, executes forwarded frees.
    static void alloc_drain_inbox(fds_allocator *a)
    {
        if (!a || __atomic_load_n(&a->inbox, __ATOMIC_RELAXED) == NULL)
            return;
        block_header *h =
            (block_header *)__atomic_exchange_n(&a->inbox, NULL, __ATOMIC_ACQUIRE);
        while (h)
        {
            block_header *next = h->inbox_next;
            h->inbox_next = NULL;
            if (h->is_remote_free)
            {
                h->is_remote_free = 0;
                free_block_local(a, h);
            }
            else
            {
                list_push((block_header **)&a->all_blocks, h);
                acct_add(a, h);
            }
            h = next;
        }
    }

    void fds_allocator_clear_tmp(fds_allocator *a)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a || !alloc_owned(a) || !a->tmp_active)
            return;

        block_header *active = (block_header *)a->tmp_active;
        block_header *last = active;
        while (last->next)
            last = last->next;

        last->next = (block_header *)a->tmp_free;
        if (a->tmp_free)
        {
            ((block_header *)a->tmp_free)->prev = last;
        }

        a->tmp_free = active;
        active->prev = NULL;
        a->tmp_active = NULL;
    }

#ifdef DEBUG_MEM
    static void update_peak(fds_allocator *a)
    {
        if (a->stats_current_allocated > a->stats_peak_allocated)
        {
            a->stats_peak_allocated = a->stats_current_allocated;
        }
    }
#endif

    static void *alloc_internal(fds_allocator *a, usize size, const char *file,
                                s32 line, s32 is_permanent)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a)
            return NULL;

        if (!alloc_owned(a))
        {
            fds_log(FERROR,
                    "allocator %p used by a thread that does not own it "
                    "(use fds_allocator_adopt)",
                    (void *)a);
            return NULL;
        }
        alloc_drain_inbox(a);

        block_header *h = raw_alloc_block(a, size);
        if (!h)
            return NULL;

        h->is_tmp = 0;
        h->is_permanent = is_permanent ? 1 : 0;
        list_push((block_header **)&a->all_blocks, h);
        a->live_blocks_count++;

#ifdef DEBUG_MEM
        h->file = file;
        h->line = line;
        if (is_permanent)
            a->stats_permanent_count++;
        a->stats_alloc_count++;
        a->stats_current_allocated += size;
        a->stats_total_allocated += size;
        update_peak(a);
#else
        (void)file;
        (void)line;
#endif

        return ptr_from_header(h);
    }
    void *fds_alloc_impl(fds_allocator *a, usize size)
    {
        return alloc_internal(a, size, NULL, 0, 0);
    }

    void *fds_calloc_impl(fds_allocator *a, usize num, usize size)
    {
        if (!a)
            a = fds_allocator_current();
        if (size != 0 && num > SIZE_MAX / size)
            return NULL;
        usize total = num * size;
        void *ptr = alloc_internal(a, total, NULL, 0, 0);
        if (ptr)
            memset(ptr, 0, total);
        return ptr;
    }

    static void *realloc_core(fds_allocator *a, void *ptr, usize new_size,
                              const char *file, s32 line)
    {
        if (ptr == NULL)
            return alloc_internal(a, new_size, file, line, 0);
        if (new_size == 0)
        {
            fds_free_impl(a, ptr);
            return NULL;
        }
        if (new_size > SIZE_MAX - HEADER_SIZE)
            return NULL;

        block_header *h = header_from_ptr(ptr);
        if (!h)
            return NULL;

        // Use the REAL owner, the one that created the block.
        fds_allocator *owner =
            h->owner ? h->owner : (a ? a : fds_allocator_current());
        if (!owner)
            return NULL;

        if (!alloc_owned(owner))
        {
            // The block lives in another thread's lists, which we must not touch.
            // Allocate the replacement here, copy, and forward the old block to its
            // owner to be freed.
            if (h->is_tmp)
            {
                fds_log(FERROR, "cannot realloc a temporary block from another thread");
                return NULL;
            }
            void *np = alloc_internal(a, new_size, file, line, 0);
            if (!np)
                return NULL;
            memcpy(np, ptr, h->size < new_size ? h->size : new_size);
            fds_free_impl(a, ptr);
            return np;
        }
        alloc_drain_inbox(owner);

#ifdef DEBUG_MEM
        usize old_size = h->size;
#endif
        if (h->is_tmp)
        {
            list_remove((block_header **)&owner->tmp_active, h);
        }
        else
        {
            list_remove((block_header **)&owner->all_blocks, h);
        }

        block_header *new_h = (block_header *)realloc(h, HEADER_SIZE + new_size);
        if (!new_h)
        {
            if (h->is_tmp)
            {
                list_push((block_header **)&owner->tmp_active, h);
            }
            else
            {
                list_push((block_header **)&owner->all_blocks, h);
            }
            return NULL;
        }

        new_h->size = new_size;
        new_h->owner = owner;
#ifdef DEBUG_MEM
        if (file)
        {
            new_h->file = file;
            new_h->line = line;
        }
#else
        (void)file;
        (void)line;
#endif

        if (new_h->is_tmp)
        {
            list_push((block_header **)&owner->tmp_active, new_h);
        }
        else
        {
            list_push((block_header **)&owner->all_blocks, new_h);
#ifdef DEBUG_MEM
            owner->stats_realloc_count++;
            if (new_size > old_size)
            {
                owner->stats_current_allocated += (new_size - old_size);
                owner->stats_total_allocated += (new_size - old_size);
            }
            else
            {
                if (owner->stats_current_allocated >= (old_size - new_size))
                {
                    owner->stats_current_allocated -= (old_size - new_size);
                }
                else
                {
                    owner->stats_current_allocated = 0;
                }
                owner->stats_total_freed += (old_size - new_size);
            }
            update_peak(owner);
#endif
        }
        return ptr_from_header(new_h);
    }

    void *fds_realloc_impl(fds_allocator *a, void *ptr, usize new_size)
    {
        return realloc_core(a, ptr, new_size, NULL, 0);
    }

    void fds_free_impl(fds_allocator *a, void *ptr)
    {
        if (!ptr)
            return;

        block_header *h = header_from_ptr(ptr);
        if (!h)
            return;

        // The block's own allocator decides, not the one passed in.
        fds_allocator *owner =
            h->owner ? h->owner : (a ? a : fds_allocator_current());
        if (!owner)
            return;

        if (!alloc_owned(owner))
        {
            // Another thread's allocator: do not touch its lists. Hand the block back
            // through the inbox, the owner frees it on its next allocator call.
            if (h->is_tmp)
            {
                fds_log(FERROR, "cannot free a temporary block from another thread");
                return;
            }
            h->is_remote_free = 1;
            inbox_push(owner, h, h);
            return;
        }

        alloc_drain_inbox(owner);
        free_block_local(owner, h);
    }

    void *fds_alloc_tmp_impl(fds_allocator *a, usize size)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a || !alloc_owned(a))
            return NULL;

        block_header *h = NULL;
        block_header **indirect = (block_header **)&a->tmp_free;

        while (*indirect)
        {
            if ((*indirect)->size >= size)
            {
                h = *indirect;
                *indirect = h->next;
                if (*indirect)
                    (*indirect)->prev = NULL;
                break;
            }
            indirect = &(*indirect)->next;
        }

        if (!h)
        {
            h = raw_alloc_block(a, size);
            if (!h)
                return NULL;
        }
        else
        {
            h->size = size;
            h->owner = a;
        }

        h->is_tmp = 1;
        list_push((block_header **)&a->tmp_active, h);
        return ptr_from_header(h);
    }
    void *fds_alloc_permanent_impl(fds_allocator *a, usize size)
    {
        return alloc_internal(a, size, NULL, 0, 1);
    }
#ifdef DEBUG_MEM
    void *fds_alloc_impl_tracked(fds_allocator *a, usize size, const char *file,
                                 s32 line)
    {
        return alloc_internal(a, size, file, line, 0);
    }

    void *fds_calloc_impl_tracked(fds_allocator *a, usize num, usize size,
                                  const char *file, s32 line)
    {
        if (!a)
            a = fds_allocator_current();
        if (size != 0 && num > SIZE_MAX / size)
            return NULL;
        usize total = num * size;
        void *ptr = alloc_internal(a, total, file, line, 0);
        if (ptr)
            memset(ptr, 0, total);
        return ptr;
    }

    void *fds_realloc_impl_tracked(fds_allocator *a, void *ptr, usize new_size,
                                   const char *file, s32 line)
    {
        return realloc_core(a, ptr, new_size, file, line);
    }

    void *fds_alloc_tmp_impl_tracked(fds_allocator *a, usize size, const char *file,
                                     s32 line)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a || !alloc_owned(a))
            return NULL;

        block_header *h = NULL;
        block_header **indirect = (block_header **)&a->tmp_free;

        while (*indirect)
        {
            if ((*indirect)->size >= size)
            {
                h = *indirect;
                *indirect = h->next;
                if (*indirect)
                    (*indirect)->prev = NULL;
                break;
            }
            indirect = &(*indirect)->next;
        }

        s32 new_block_created = 0;
        if (!h)
        {
            h = raw_alloc_block(a, size);
            if (!h)
                return NULL;
            new_block_created = 1;
        }
        else
        {
            h->size = size;
            h->owner = a;
        }

        h->is_tmp = 1;
        h->file = file;
        h->line = line;
        h->is_permanent = 0;
        list_push((block_header **)&a->tmp_active, h);

        a->stats_tmp_alloc_calls++;
        if (new_block_created)
        {
            a->stats_tmp_new_blocks++;
            a->stats_current_allocated += size;
            a->stats_total_allocated += size;
            update_peak(a);
        }

        return ptr_from_header(h);
    }

    void *fds_alloc_permanent_impl_tracked(fds_allocator *a, usize size,
                                           const char *file, s32 line)
    {
        return alloc_internal(a, size, file, line, 1);
    }
#endif

    fds_allocator *fds_allocator_create(void)
    {
        fds_allocator *a = (fds_allocator *)calloc(1, sizeof(fds_allocator));
        if (!a)
            return NULL;

        a->alloc_fn = fds_alloc_impl;
        a->calloc_fn = fds_calloc_impl;
        a->realloc_fn = fds_realloc_impl;
        a->free_fn = fds_free_impl;
        a->alloc_tmp_fn = fds_alloc_tmp_impl;
        a->alloc_permanent_fn = fds_alloc_permanent_impl;
        a->owner_tid = fds_thread_self_id();

        return a;
    }

    void fds_allocator_destroy(fds_allocator *a)
    {
        if (!a)
            return;

        // Apply pending transfers / forwarded frees first so they are accounted
        // (and freed) like everything else. Destroying from a thread other than the
        // owner is fine as long as nobody uses the allocator any more.
        alloc_drain_inbox(a);

#ifdef DEBUG_MEM
        block_header *h_leak = (block_header *)a->all_blocks;
        s32 leak_count = 0;
        fprintf(stderr, "=== Leak report for allocator %p ===\n", (void *)a);
        while (h_leak)
        {
            if (!h_leak->is_permanent)
            {
                fprintf(stderr, "LEAK: block of %zu bytes allocated at %s:%d\n",
                        h_leak->size, h_leak->file ? h_leak->file : "unknown",
                        h_leak->line);
                leak_count++;
            }
            h_leak = h_leak->next;
        }
        if (leak_count == 0)
        {
            fprintf(stderr, "No non-permanent leaks detected.\n");
        }
        else
        {
            fprintf(stderr, "Total non-permanent leaks: %d\n", leak_count);
        }
        fprintf(stderr, "===================================\n");
#endif

        void *lists[] = {a->all_blocks, a->tmp_active, a->tmp_free};
        for (s32 i = 0; i < 3; i++)
        {
            block_header *curr = (block_header *)lists[i];
            while (curr)
            {
                block_header *next = curr->next;
                raw_free_block(curr);
                curr = next;
            }
        }

        free(a);
    }

#define FDS_MAX_ALLOC_STACK 16

    static FDS_THREAD_LOCAL fds_allocator *tls_current_allocator = NULL;
    static FDS_THREAD_LOCAL fds_allocator *tls_alloc_stack[FDS_MAX_ALLOC_STACK];
    static FDS_THREAD_LOCAL s32 tls_alloc_stack_depth = 0;

    static FDS_THREAD_LOCAL fds_allocator *tls_default_allocator = NULL;

    fds_allocator *fds_allocator_current(void)
    {
        if (tls_current_allocator == NULL)
        {
            if (tls_default_allocator == NULL)
            {
                tls_default_allocator = fds_allocator_create();
            }
            return tls_default_allocator;
        }
        return tls_current_allocator;
    }

    void fds_allocator_thread_cleanup(void)
    {
        if (tls_default_allocator)
        {
            fds_allocator_destroy(tls_default_allocator);
            tls_default_allocator = NULL;
        }
    }

    void fds_allocator_adopt(fds_allocator *a)
    {
        if (!a)
            return;
        a->owner_tid = fds_thread_self_id();
        alloc_drain_inbox(a);
    }

    void *fds_alloc_transfer(void *ptr, fds_allocator *dst)
    {
        if (!ptr)
            return NULL;
        if (!dst)
            dst = fds_allocator_current();
        block_header *h = header_from_ptr(ptr);
        if (!h || !h->owner || !dst)
            return NULL;

        fds_allocator *src = h->owner;
        if (src == dst)
            return ptr;
        if (h->is_tmp)
        {
            fds_log(FERROR, "temporary blocks cannot be transferred");
            return NULL;
        }
        if (!alloc_owned(src))
        {
            fds_log(FERROR, "block can only be transferred by the thread that owns "
                            "its allocator");
            return NULL;
        }

        // Make sure `h` is really in src's list (it may still sit in src's inbox if
        // it was transferred to src a moment ago).
        alloc_drain_inbox(src);

        list_remove((block_header **)&src->all_blocks, h);
        acct_remove(src, h);
        h->owner = dst;

        inbox_push(dst, h, h);
        if (alloc_owned(dst))
            alloc_drain_inbox(dst);
        return ptr;
    }

    usize fds_allocator_transfer_all(fds_allocator *src, fds_allocator *dst)
    {
        if (!src)
            src = fds_allocator_current();
        if (!dst)
            dst = fds_allocator_current();
        if (!src || !dst || src == dst)
            return 0;
        if (!alloc_owned(src))
        {
            fds_log(FERROR, "only the owner thread can transfer from an allocator");
            return 0;
        }

        alloc_drain_inbox(src);

        // Detach the whole list, re-label each block, and publish it to dst as ONE
        // chain with a single CAS.
        block_header *first = NULL, *last = NULL;
        usize moved = 0;
        block_header *h = (block_header *)src->all_blocks;
        while (h)
        {
            block_header *next = h->next;
            acct_remove(src, h);
            h->owner = dst;
            h->prev = NULL;
            h->next = NULL;
            h->inbox_next = NULL;
            if (last)
                last->inbox_next = h;
            else
                first = h;
            last = h;
            moved++;
            h = next;
        }
        src->all_blocks = NULL;
        src->live_blocks_count = 0;

        if (first)
        {
            inbox_push(dst, first, last);
            if (alloc_owned(dst))
                alloc_drain_inbox(dst);
        }
        return moved;
    }

    void fds_allocator_thread_handoff(fds_allocator *dst)
    {
        if (!tls_default_allocator)
            return;
        if (dst)
            fds_allocator_transfer_all(tls_default_allocator, dst);
        fds_allocator_thread_cleanup();
    }

    void fds_allocator_push(fds_allocator *a)
    {
        if (tls_alloc_stack_depth < FDS_MAX_ALLOC_STACK)
        {
            tls_alloc_stack[tls_alloc_stack_depth++] = tls_current_allocator;
        }
        tls_current_allocator = a;
    }

    void fds_allocator_pop(void)
    {
        if (tls_alloc_stack_depth > 0)
        {
            tls_current_allocator = tls_alloc_stack[--tls_alloc_stack_depth];
        }
        else
        {
            tls_current_allocator = NULL;
        }
    }

    usize fds_allocator_live_blocks_count(fds_allocator *a)
    {
        if (!a)
            a = fds_allocator_current();
        if (alloc_owned(a))
            alloc_drain_inbox(a);
        return a->live_blocks_count;
    }

#ifdef DEBUG_MEM
    void fds_allocator_get_stats(fds_allocator *a, fds_allocator_stats *out_stats)
    {
        if (!a)
            a = fds_allocator_current();
        if (!out_stats)
            return;

        out_stats->alloc_count = a->stats_alloc_count;
        out_stats->realloc_count = a->stats_realloc_count;
        out_stats->free_count = a->stats_free_count;
        out_stats->tmp_alloc_calls = a->stats_tmp_alloc_calls;
        out_stats->tmp_new_blocks = a->stats_tmp_new_blocks;
        out_stats->permanent_count = a->stats_permanent_count;
        out_stats->current_allocated = a->stats_current_allocated;
        out_stats->peak_allocated = a->stats_peak_allocated;
        out_stats->total_allocated = a->stats_total_allocated;
        out_stats->total_freed = a->stats_total_freed;
    }

    void fds_allocator_print_stats(fds_allocator *a)
    {
        if (!a)
            a = fds_allocator_current();
        fds_allocator_stats s;
        fds_allocator_get_stats(a, &s);

        fprintf(stderr, "=== Allocator stats ===\n");
        fprintf(stderr, "Alloc count:        %zu\n", s.alloc_count);
        fprintf(stderr, "Realloc count:      %zu\n", s.realloc_count);
        fprintf(stderr, "Free count:         %zu\n", s.free_count);
        fprintf(stderr, "Temp alloc calls:   %zu\n", s.tmp_alloc_calls);
        fprintf(stderr, "Temp new blocks:    %zu\n", s.tmp_new_blocks);
        fprintf(stderr, "Temp reuse count:   %zu\n",
                s.tmp_alloc_calls - s.tmp_new_blocks);
        fprintf(stderr, "Permanent blocks:   %zu\n", s.permanent_count);
        fprintf(stderr, "Current allocated:  %zu bytes\n", s.current_allocated);
        fprintf(stderr, "Peak allocated:     %zu bytes\n", s.peak_allocated);
        fprintf(stderr, "Total allocated:    %zu bytes\n", s.total_allocated);
        fprintf(stderr, "Total freed:        %zu bytes\n", s.total_freed);
        fprintf(stderr, "=======================\n");
    }
#endif

    static char *fds_shell_quote(const char *arg)
    {
        if (!arg)
            arg = "";

#ifdef _WIN32
        usize extra = 2;
        for (const char *p = arg; *p; ++p)
        {
            if (*p == '"')
                extra++;
        }
        usize n = strlen(arg);
        char *out = (char *)FDS_MALLOC(n + extra + 1);
        if (!out)
            return NULL;
        char *w = out;
        *w++ = '"';
        for (const char *p = arg; *p; ++p)
        {
            if (*p == '"')
                *w++ = '"';
            *w++ = *p;
        }
        *w++ = '"';
        *w = '\0';
        return out;
#else
        usize extra = 2;
        for (const char *p = arg; *p; ++p)
        {
            if (*p == '\'')
                extra += 3;
        }
        usize n = strlen(arg);
        char *out = (char *)FDS_MALLOC(n + extra + 1);
        if (!out)
            return NULL;
        char *w = out;
        *w++ = '\'';
        for (const char *p = arg; *p; ++p)
        {
            if (*p == '\'')
            {
                memcpy(w, "'\\''", 4);
                w += 4;
            }
            else
            {
                *w++ = *p;
            }
        }
        *w++ = '\'';
        *w = '\0';
        return out;
#endif
    }

    char *fds_cmd_render(const StringArray *cmd)
    {
        if (!cmd || cmd->size == 0)
            return fds_strdup("");

        StringArray quoted = zero;
        for (usize i = 0; i < cmd->size; ++i)
        {
            char *q = fds_shell_quote(cmd->data[i]);
            if (!q)
            {
                sa_free(&quoted);
                return NULL;
            }
            sa_push(&quoted, q);
            FDS_FREE(q);
        }

        char *joined = sa_join(&quoted, " ");
        sa_free(&quoted);
        return joined;
    }

    fds_cmd_result fds_cmd_run_sa(const StringArray *cmd)
    {
        char *line = fds_cmd_render(cmd);
        if (!line)
        {
            fds_cmd_result res = zero;
            res.exit_code = -1;
            return res;
        }
        fds_cmd_result res = fds_cmd_run_ext(line);
        FDS_FREE(line);
        return res;
    }

    bool fds_cmd_run_detached(const char *cmd_utf8)
    {
        if (!cmd_utf8)
            return false;

#ifdef _WIN32
        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
            return false;

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = zero;

        bool success = CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL,
                                      &si, &pi) != 0;
        FDS_FREE(wcmd);

        if (!success)
            return false;

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
#else
        pid_t pid = fork();
        if (pid < 0)
            return false;
        if (pid == 0)
        {
            setsid();
            execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
            _exit(127);
        }
        return true;
#endif
    }

    s32 fds_needs_rebuild(const char *output_path, const char *input_path)
    {
        if (!output_path || !input_path)
            return -1;

        time_t in_mtime = fds_get_file_mtime(input_path);
        if (in_mtime == (time_t)-1)
            return -1;

        time_t out_mtime = fds_get_file_mtime(output_path);
        if (out_mtime == (time_t)-1)
            return 1;

        return in_mtime > out_mtime ? 1 : 0;
    }

    s32 fds_needs_rebuild_many(const char *output_path, const char *const *inputs,
                               usize input_count)
    {
        if (!output_path || !inputs)
            return -1;

        time_t out_mtime = fds_get_file_mtime(output_path);
        s32 out_missing = (out_mtime == (time_t)-1);

        for (usize i = 0; i < input_count; ++i)
        {
            if (!inputs[i])
                return -1;
            time_t in_mtime = fds_get_file_mtime(inputs[i]);
            if (in_mtime == (time_t)-1)
                return -1;
            if (out_missing || in_mtime > out_mtime)
                return 1;
        }
        return 0;
    }

    s32 fds_mkdir_if_not_exists(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        if (fds_dir_exists(dirpath) == 0)
            return 0;
        if (fds_dir_create(dirpath) == 0)
            return 0;
        // Creation can fail only because another thread created it a moment ago.
        return fds_dir_exists(dirpath) == 0 ? 0 : 1;
    }

    static bool fds_is_path_sep(char c) { return c == '/' || c == '\\'; }

    static s32 fds_dir_create_chain(const char *path, bool include_last)
    {
        if (!path || !*path)
            return 1;
        usize n = strlen(path);
        char *buf = (char *)FDS_MALLOC(n + 1);
        if (!buf)
            return 1;
        memcpy(buf, path, n + 1);

        // Skip a Windows drive ("C:") and leading separators: they always exist.
        usize start = 0;
        if (n >= 2 && buf[1] == ':')
            start = 2;
        while (start < n && fds_is_path_sep(buf[start]))
            start++;

        s32 rc = 0;
        for (usize i = start; i < n && rc == 0; i++)
        {
            if (!fds_is_path_sep(buf[i]))
                continue;
            char saved = buf[i];
            buf[i] = '\0';
            rc = fds_mkdir_if_not_exists(buf);
            buf[i] = saved;
        }
        if (rc == 0 && include_last)
            rc = fds_mkdir_if_not_exists(buf);
        FDS_FREE(buf);
        return rc;
    }

    s32 fds_dir_create_all(const char *dirpath)
    {
        return fds_dir_create_chain(dirpath, true);
    }

    s32 fds_dir_create_parents(const char *filepath)
    {
        return fds_dir_create_chain(filepath, false);
    }

    s32 fds_get_cwd(char *out, usize out_size)
    {
        if (!out || out_size == 0)
            return 1;
#ifdef _WIN32
        DWORD n = GetCurrentDirectoryA((DWORD)out_size, out);
        return (n > 0 && n < out_size) ? 0 : 1;
#else
        return getcwd(out, out_size) ? 0 : 1;
#endif
    }

    char *fds_get_cwd_str(void)
    {
#ifdef _WIN32
        DWORD len = GetCurrentDirectoryA(0, NULL);
        if (len == 0)
            return NULL;

        char *buf = (char *)FDS_MALLOC(len);
        if (!buf)
            return NULL;

        DWORD n = GetCurrentDirectoryA(len, buf);
        if (n == 0 || n >= len)
        {
            FDS_FREE(buf);
            return NULL;
        }
        return buf;
#else
        usize cap = 256;
        char *buf = (char *)FDS_MALLOC(cap);
        if (!buf)
            return NULL;

        while (!getcwd(buf, cap))
        {
            if (errno != ERANGE || cap >= 65536)
            {
                FDS_FREE(buf);
                return NULL;
            }
            cap *= 2;
            char *next = (char *)FDS_REALLOC(buf, cap);
            if (!next)
            {
                FDS_FREE(buf);
                return NULL;
            }
            buf = next;
        }
        return buf;
#endif
    }

    static void fds_resolve_binary_path(const char *argv0, char *out,
                                        usize out_sz)
    {
        snprintf(out, out_sz, "%s", argv0 ? argv0 : "");
#ifdef _WIN32
        usize n = strlen(out);
        s32 has_exe = (n >= 4 && _stricmp(out + n - 4, ".exe") == 0);
        if (!has_exe)
        {
            char with_exe[1024];
            snprintf(with_exe, sizeof(with_exe), "%s.exe", out);
            if (fds_file_exists(with_exe) == 0 || fds_file_exists(out) != 0)
                snprintf(out, out_sz, "%s", with_exe);
        }
#endif
    }

    static void fds_restart_self(s32 argc, char **argv, const char *binary_path)
    {
#ifdef _WIN32
        StringArray restart = zero;
        sa_push(&restart, binary_path);
        for (s32 i = 1; i < argc; ++i)
            sa_push(&restart, argv[i]);

        char *line = fds_cmd_render(&restart);
        sa_free(&restart);
        if (!line)
            exit(1);

        wchar_t *wcmd = fds_internal_utf8_to_utf16(line);
        FDS_FREE(line);
        if (!wcmd)
            exit(1);

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = zero;
        BOOL ok =
            CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
        FDS_FREE(wcmd);
        if (!ok)
        {
            fds_log(FERROR, "failed to restart %s", binary_path);
            exit(1);
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        exit((s32)code);
#else
        char **new_argv = (char **)FDS_MALLOC((usize)(argc + 1) * sizeof(char *));
        if (!new_argv)
            exit(1);
        new_argv[0] = (char *)binary_path;
        for (s32 i = 1; i < argc; ++i)
            new_argv[i] = argv[i];
        new_argv[argc] = NULL;
        execv(binary_path, new_argv);
        fds_log(FERROR, "execv(%s) failed", binary_path);
        exit(1);
#endif
    }

    void fds_go_rebuild_urself(s32 argc, char **argv, const char *source_path)
    {
        if (!argv || !argv[0] || !source_path)
            return;

        char binary_path[KB];
        fds_resolve_binary_path(argv[0], binary_path, sizeof(binary_path));

        // The build script also compiles this header, so a change to either one
        // makes it stale. __FILE__ here names fds.h the way the script included it.
        const char *inputs[2] = {source_path, __FILE__};
        s32 rebuild = fds_needs_rebuild_many(binary_path, inputs, 2);

        if (rebuild < 0)
        {
            fds_log(FERROR, "cannot stat source %s", source_path);
            exit(1);
        }
        if (!rebuild)
            return;

        char temp_binary_path[KB + 8];
        char old_binary_path[KB + 8];
        snprintf(temp_binary_path, sizeof(temp_binary_path), "%s.tmp", binary_path);
        snprintf(old_binary_path, sizeof(old_binary_path), "%s.old", binary_path);

        const char *cc = getenv("CC");
        if (!cc || !cc[0])
            cc = FDS_REBUILD_CC;

        StringArray cmd = zero;
        sa_push(&cmd, cc);

        StringArray extra_flags = zero;
        sa_split(&extra_flags, FDS_REBUILD_CFLAGS, " \t", true);
        sa_append_array(&cmd, &extra_flags);
        sa_free(&extra_flags);

        sa_push(&cmd, source_path);
        sa_push(&cmd, "-o");
        sa_push(&cmd, temp_binary_path);

        fds_log(FINFO, "rebuilding %s", binary_path);
        fds_cmd_result res = fds_cmd_run_sa(&cmd);
        if (res.stdout_len != 0)
            fds_log(FINFO, "%.*s", (s32)res.stdout_len, res.stdout_data);
        if (res.stderr_len > 0)
            fds_log(FINFO, "%.*s", (s32)res.stderr_len, res.stderr_data);
        sa_free(&cmd);

        if (!res.success || res.exit_code != 0)
        {
            fds_file_delete(temp_binary_path);
            if (res.stderr_len)
                fds_log(FERROR, "%s", res.stderr_data);
            else if (res.stdout_len)
                fds_log(FERROR, "%s", res.stdout_data);
            else
                fds_log(FERROR, "rebuild failed for %s", source_path);
            fds_cmd_result_free(&res);
            exit(1);
        }
        fds_cmd_result_free(&res);

        fds_file_delete(old_binary_path);

        if (fds_rename(binary_path, old_binary_path) != 0)
        {
            fds_log(FERROR, "failed to rename %s -> %s", binary_path, old_binary_path);
            fds_file_delete(temp_binary_path);
            exit(1);
        }

        if (fds_rename(temp_binary_path, binary_path) != 0)
        {
            fds_log(FERROR, "failed to rename temp binary -> %s", binary_path);
            fds_rename(old_binary_path, binary_path);
            fds_file_delete(temp_binary_path);
            exit(1);
        }

#ifndef _WIN32
        chmod(binary_path, 0755);
#endif

        fds_restart_self(argc, argv, binary_path);
    }
    // FDS files and folders fuctions End
    // ================================================================================================================
    // Threads functions Start
    // ================================================================================================================

    // Context handed to the new thread. Allocated with the RAW libc malloc on
    // purpose: it is allocated by the creator and freed by the worker, which would
    // break the (thread-local) fds_allocator bookkeeping.
    typedef struct
    {
        FdsThreadFn fn;
        void *arg;
        bool keep_allocator;
        fds_allocator *handoff;
        usize temp_arena_size;
    } fds_thread_ctx;

    static s32 fds_thread_run(fds_thread_ctx *ctx)
    {
        FdsThreadFn fn = ctx->fn;
        void *arg = ctx->arg;
        bool keep_allocator = ctx->keep_allocator;
        fds_allocator *handoff = ctx->handoff;
        temp_arena_capacity =
            ctx->temp_arena_size ? ctx->temp_arena_size : FDS_THREAD_TEMP_ARENA_SIZE;
        free(ctx);

        s32 code = fn(arg);

        // Per-thread cleanup. Order matters: the temp arena's buffer belongs to the
        // thread's default allocator, so it must go first.
        temp_arena_destroy();
        if (g_state.log_file)
        {
            fclose(g_state.log_file);
            g_state.log_file = NULL;
        }
        if (handoff)
            fds_allocator_thread_handoff(handoff);
        else if (!keep_allocator)
            fds_allocator_thread_cleanup();
        return code;
    }

#ifdef _WIN32
    static unsigned __stdcall fds_thread_entry(void *p)
    {
        return (unsigned)fds_thread_run((fds_thread_ctx *)p);
    }
#else
    static void *fds_thread_entry(void *p)
    {
        s32 code = fds_thread_run((fds_thread_ctx *)p);
        return (void *)(iptr)code;
    }
#endif

    bool fds_thread_create(FdsThread *t, FdsThreadFn fn, void *arg)
    {
        return fds_thread_create_ex(t, fn, arg, NULL);
    }

    bool fds_thread_create_ex(FdsThread *t, FdsThreadFn fn, void *arg,
                              const FdsThreadOpts *opts)
    {
        if (!t || !fn)
            return false;
        t->is_valid = false;

        fds_thread_ctx *ctx = (fds_thread_ctx *)malloc(sizeof(*ctx));
        if (!ctx)
            return false;
        ctx->fn = fn;
        ctx->arg = arg;
        ctx->keep_allocator = opts ? opts->keep_allocator : false;
        ctx->handoff = opts ? opts->handoff_allocator : NULL;
        ctx->temp_arena_size = opts ? opts->temp_arena_size : 0;
        usize stack_size = opts ? opts->stack_size : 0;

#ifdef _WIN32
        uptr h = (uptr)_beginthreadex(NULL, (unsigned)stack_size, fds_thread_entry,
                                      ctx, 0, NULL);
        if (h == 0)
        {
            free(ctx);
            return false;
        }
        t->handle = h;
#else
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        if (stack_size > 0)
            pthread_attr_setstacksize(&attr, stack_size);
        s32 rc = pthread_create(&t->handle, &attr, fds_thread_entry, ctx);
        pthread_attr_destroy(&attr);
        if (rc != 0)
        {
            free(ctx);
            return false;
        }
#endif
        t->is_valid = true;
        return true;
    }

    bool fds_thread_join(FdsThread *t, s32 *out_exit_code)
    {
        if (!t || !t->is_valid)
            return false;
#ifdef _WIN32
        HANDLE h = (HANDLE)t->handle;
        if (WaitForSingleObject(h, INFINITE) != WAIT_OBJECT_0)
            return false;
        DWORD code = 0;
        GetExitCodeThread(h, &code);
        CloseHandle(h);
        if (out_exit_code)
            *out_exit_code = (s32)code;
#else
        void *ret = NULL;
        if (pthread_join(t->handle, &ret) != 0)
            return false;
        if (out_exit_code)
            *out_exit_code = (s32)(iptr)ret;
#endif
        t->is_valid = false;
        return true;
    }

    bool fds_thread_detach(FdsThread *t)
    {
        if (!t || !t->is_valid)
            return false;
#ifdef _WIN32
        CloseHandle((HANDLE)t->handle);
#else
        if (pthread_detach(t->handle) != 0)
            return false;
#endif
        t->is_valid = false;
        return true;
    }

    u64 fds_thread_self_id(void)
    {
#ifdef _WIN32
        return (u64)GetCurrentThreadId();
#else
        return (u64)(uptr)pthread_self();
#endif
    }

    void fds_thread_yield(void)
    {
#ifdef _WIN32
        SwitchToThread();
#else
        sched_yield();
#endif
    }

    s32 fds_cpu_count(void)
    {
#ifdef _WIN32
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        return si.dwNumberOfProcessors > 0 ? (s32)si.dwNumberOfProcessors : 1;
#else
        long n = sysconf(_SC_NPROCESSORS_ONLN);
        return n > 0 ? (s32)n : 1;
#endif
    }

// ---- Mutex ----
#ifdef _WIN32
#define FDS_SRW(m) ((PSRWLOCK) & (m)->srw)
#define FDS_CV(c) ((PCONDITION_VARIABLE) & (c)->cv)
#endif

    void fds_mutex_init(FdsMutex *m)
    {
        FDS_ASSERT(m != NULL, "FdsMutex pointer is NULL");
#ifdef _WIN32
        InitializeSRWLock(FDS_SRW(m));
#else
        s32 rc = pthread_mutex_init(&m->m, NULL);
        FDS_ASSERT(rc == 0, "pthread_mutex_init failed");
        fds_unused(rc);
#endif
    }

    void fds_mutex_destroy(FdsMutex *m)
    {
        FDS_ASSERT(m != NULL, "FdsMutex pointer is NULL");
#ifdef _WIN32
        fds_unused(m); /* SRWLOCK needs no cleanup */
#else
        pthread_mutex_destroy(&m->m);
#endif
    }

    void fds_mutex_lock(FdsMutex *m)
    {
        FDS_ASSERT(m != NULL, "FdsMutex pointer is NULL");
#ifdef _WIN32
        AcquireSRWLockExclusive(FDS_SRW(m));
#else
        s32 rc = pthread_mutex_lock(&m->m);
        FDS_ASSERT(rc == 0, "pthread_mutex_lock failed");
        fds_unused(rc);
#endif
    }

    bool fds_mutex_trylock(FdsMutex *m)
    {
        FDS_ASSERT(m != NULL, "FdsMutex pointer is NULL");
#ifdef _WIN32
        return TryAcquireSRWLockExclusive(FDS_SRW(m)) != 0;
#else
        return pthread_mutex_trylock(&m->m) == 0;
#endif
    }

    void fds_mutex_unlock(FdsMutex *m)
    {
        FDS_ASSERT(m != NULL, "FdsMutex pointer is NULL");
#ifdef _WIN32
        ReleaseSRWLockExclusive(FDS_SRW(m));
#else
        s32 rc = pthread_mutex_unlock(&m->m);
        FDS_ASSERT(rc == 0, "pthread_mutex_unlock failed");
        fds_unused(rc);
#endif
    }

    // ---- Condition variable ----
    void fds_cond_init(FdsCond *c)
    {
        FDS_ASSERT(c != NULL, "FdsCond pointer is NULL");
#ifdef _WIN32
        InitializeConditionVariable(FDS_CV(c));
#else
        s32 rc = pthread_cond_init(&c->c, NULL);
        FDS_ASSERT(rc == 0, "pthread_cond_init failed");
        fds_unused(rc);
#endif
    }

    void fds_cond_destroy(FdsCond *c)
    {
        FDS_ASSERT(c != NULL, "FdsCond pointer is NULL");
#ifdef _WIN32
        fds_unused(c);
#else
        pthread_cond_destroy(&c->c);
#endif
    }

    void fds_cond_wait(FdsCond *c, FdsMutex *m)
    {
        FDS_ASSERT(c != NULL && m != NULL, "FdsCond / FdsMutex pointer is NULL");
#ifdef _WIN32
        SleepConditionVariableSRW(FDS_CV(c), FDS_SRW(m), INFINITE, 0);
#else
        pthread_cond_wait(&c->c, &m->m);
#endif
    }

    bool fds_cond_timedwait(FdsCond *c, FdsMutex *m, u32 timeout_ms)
    {
        FDS_ASSERT(c != NULL && m != NULL, "FdsCond / FdsMutex pointer is NULL");
#ifdef _WIN32
        return SleepConditionVariableSRW(FDS_CV(c), FDS_SRW(m), timeout_ms, 0) != 0;
#else
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += (time_t)(timeout_ms / 1000);
        ts.tv_nsec += (long)(timeout_ms % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L)
        {
            ts.tv_sec += 1;
            ts.tv_nsec -= 1000000000L;
        }
        return pthread_cond_timedwait(&c->c, &m->m, &ts) == 0;
#endif
    }

    void fds_cond_signal(FdsCond *c)
    {
        FDS_ASSERT(c != NULL, "FdsCond pointer is NULL");
#ifdef _WIN32
        WakeConditionVariable(FDS_CV(c));
#else
        pthread_cond_signal(&c->c);
#endif
    }

    void fds_cond_broadcast(FdsCond *c)
    {
        FDS_ASSERT(c != NULL, "FdsCond pointer is NULL");
#ifdef _WIN32
        WakeAllConditionVariable(FDS_CV(c));
#else
        pthread_cond_broadcast(&c->c);
#endif
    }

    // ---- Once ----
    void fds_once(FdsOnce *once, void (*fn)(void))
    {
        FDS_ASSERT(once != NULL && fn != NULL, "FdsOnce / fn is NULL");
        if (fds_atomic_load_s32(&once->state) == 2)
            return;
        if (fds_atomic_cas_s32(&once->state, 0, 1))
        {
            fn();
            fds_atomic_store_s32(&once->state, 2);
        }
        else
        {
            while (fds_atomic_load_s32(&once->state) != 2)
                fds_thread_yield();
        }
    }

    // Threads functions End
    // ================================================================================================================

    // Path functions Start
    // ================================================================================================================

    static FdsPathStyle fds_path_resolve_style(FdsPathStyle style)
    {
        if (style != FDS_PATH_NATIVE)
            return style;
#ifdef _WIN32
        return FDS_PATH_WINDOWS;
#else
        return FDS_PATH_POSIX;
#endif
    }

    static bool fds_path_sep_for(char c, FdsPathStyle style)
    {
        return style == FDS_PATH_WINDOWS ? fds_is_path_sep(c) : c == '/';
    }

    // sa_push needs a '\0' terminated string, this one copies `len` bytes.
    static bool fds_path_push_n(StringArray *sa, const char *str, usize len)
    {
        if (sa->size == sa->capacity && !sa_grow(sa))
            return false;
        char *copy = (char *)FDS_MALLOC(len + 1);
        if (!copy)
            return false;
        memcpy(copy, str, len);
        copy[len] = '\0';
        sa->data[sa->size++] = copy;
        return true;
    }

    // Number of leading parts that belong to the root and must never be removed.
    static usize fds_path_root_parts(const FdsPath *p)
    {
        return p->kind == FDS_PATH_UNC ? 2 : 0;
    }

    void fds_path_free(FdsPath *p)
    {
        if (!p)
            return;
        sa_free(&p->parts);
        p->kind = FDS_PATH_RELATIVE;
        p->drive = 0;
    }

    bool fds_path_copy(FdsPath *dst, const FdsPath *src)
    {
        if (!dst || !src || dst == src)
        return false;

        memset(dst, 0, sizeof(*dst));
        dst->kind = src->kind;
        dst->drive = src->drive;

        for (usize i = 0; i < src->parts.size; i++)
        {
        if (!sa_push(&dst->parts, src->parts.data[i]))
        {
            fds_path_free(dst);
            return false;
        }
        }
        return true;
    }


    FdsPathError fds_path_parse(FdsPath *out, const char *str, FdsPathStyle style)
    {
        FDS_ASSERT(out != NULL, "FdsPath pointer is NULL");
        memset(out, 0, sizeof(*out));
        if (!str || !*str)
            return FDS_PATH_ERR_EMPTY;

        style = fds_path_resolve_style(style);
        const char *s = str;

        if (style == FDS_PATH_WINDOWS)
        {
            if (fds_is_path_sep(s[0]) && fds_is_path_sep(s[1]))
            {
                out->kind = FDS_PATH_UNC;
                s += 2;
                if ((s[0] == '?' || s[0] == '.') && (!s[1] || fds_is_path_sep(s[1])))
                {
                    out->kind = FDS_PATH_RELATIVE;
                    return FDS_PATH_ERR_UNSUPPORTED;
                }
            }
            else if (isalpha((unsigned char)s[0]) && s[1] == ':')
            {
                out->drive = (char)toupper((unsigned char)s[0]);
                s += 2;
                out->kind = fds_is_path_sep(*s) ? FDS_PATH_DRIVE_ABSOLUTE
                                                : FDS_PATH_DRIVE_RELATIVE;
            }
            else if (fds_is_path_sep(s[0]))
            {
                out->kind = FDS_PATH_ROOTED;
            }
        }
        else if (s[0] == '/')
        {
            out->kind = FDS_PATH_ROOTED;
        }

        // UNC: server and share must follow the prefix with no empty component.
        if (out->kind == FDS_PATH_UNC)
        {
            for (s32 i = 0; i < 2; i++)
            {
                usize len = 0;
                while (s[len] && !fds_is_path_sep(s[len]))
                    len++;
                FdsPathError err = FDS_PATH_OK;
                if (len == 0)
                    err = FDS_PATH_ERR_BAD_UNC;
                else if (!fds_path_push_n(&out->parts, s, len))
                    err = FDS_PATH_ERR_NOMEM;
                if (err != FDS_PATH_OK)
                {
                    fds_path_free(out);
                    return err;
                }
                s += len;
                if (i == 0 && *s)
                    s++;
            }
        }

        while (*s)
        {
            if (fds_path_sep_for(*s, style))
            {
                s++;
                continue;
            }
            usize len = 0;
            while (s[len] && !fds_path_sep_for(s[len], style))
                len++;
            if (!fds_path_push_n(&out->parts, s, len))
            {
                fds_path_free(out);
                return FDS_PATH_ERR_NOMEM;
            }
            s += len;
        }
        return FDS_PATH_OK;
    }

    // Length in UTF-16 code units of a UTF-8 string (what Windows limits count).
    static usize fds_path_utf16_len(const char *s)
    {
        usize n = 0;
        for (; *s; s++)
        {
            unsigned char c = (unsigned char)*s;
            if ((c & 0xC0) != 0x80)
                n += c >= 0xF0 ? 2 : 1;
        }
        return n;
    }

    static bool fds_path_is_reserved(const char *name)
    {
        // The extension does not help: "nul.txt" is still the NUL device.
        usize len = strcspn(name, ".");
        while (len > 0 && name[len - 1] == ' ')
            len--;
        if (len < 3 || len > 4)
            return false;

        char up[5] = {0};
        for (usize i = 0; i < len; i++)
            up[i] = (char)toupper((unsigned char)name[i]);

        if (len == 3)
            return !strcmp(up, "CON") || !strcmp(up, "PRN") || !strcmp(up, "AUX") ||
                   !strcmp(up, "NUL");
        return (!strncmp(up, "COM", 3) || !strncmp(up, "LPT", 3)) && up[3] >= '1' &&
               up[3] <= '9';
    }

    static FdsPathError fds_path_validate_name(const char *name,
                                               FdsPathStyle style)
    {
        if (!*name)
            return FDS_PATH_ERR_EMPTY;

        if (style != FDS_PATH_WINDOWS)
        {
            if (strchr(name, '/'))
                return FDS_PATH_ERR_BAD_CHAR;
            return strlen(name) > FDS_PATH_NAME_MAX ? FDS_PATH_ERR_TOO_LONG
                                                    : FDS_PATH_OK;
        }

        for (const char *c = name; *c; c++)
        {
            if ((unsigned char)*c < 32 || strchr("<>:\"/\\|?*", *c))
                return FDS_PATH_ERR_BAD_CHAR;
        }
        if (fds_path_utf16_len(name) > FDS_PATH_NAME_MAX)
            return FDS_PATH_ERR_TOO_LONG;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            return FDS_PATH_OK;
        if (fds_path_is_reserved(name))
            return FDS_PATH_ERR_RESERVED_NAME;

        char last = name[strlen(name) - 1];
        if (last == '.' || last == ' ')
            return FDS_PATH_ERR_TRAILING;
        return FDS_PATH_OK;
    }

    FdsPathError fds_path_validate(const FdsPath *p, FdsPathStyle style)
    {
        if (!p)
            return FDS_PATH_ERR_EMPTY;
        style = fds_path_resolve_style(style);

        if (style == FDS_PATH_POSIX && p->kind != FDS_PATH_RELATIVE &&
            p->kind != FDS_PATH_ROOTED)
            return FDS_PATH_ERR_BAD_KIND;
        if (p->kind == FDS_PATH_UNC && p->parts.size < 2)
            return FDS_PATH_ERR_BAD_UNC;

        usize total = 4; // drive or UNC prefix and '\0'
        for (usize i = 0; i < p->parts.size; i++)
        {
            const char *name = p->parts.data[i];
            FdsPathError err = fds_path_validate_name(name, style);
            if (err != FDS_PATH_OK)
                return err;
            total += 1 + (style == FDS_PATH_WINDOWS ? fds_path_utf16_len(name)
                                                    : strlen(name));
        }

        usize max = style == FDS_PATH_WINDOWS ? FDS_PATH_WINDOWS_MAX
                                              : FDS_PATH_POSIX_MAX;
        return total > max ? FDS_PATH_ERR_TOO_LONG : FDS_PATH_OK;
    }

    FdsPathError fds_path_check(const char *str, FdsPathStyle style)
    {
        FdsPath p;
        FdsPathError err = fds_path_parse(&p, str, style);
        if (err == FDS_PATH_OK)
            err = fds_path_validate(&p, style);
        fds_path_free(&p);
        return err;
    }

    const char *fds_path_error_str(FdsPathError err)
    {
        switch (err)
        {
        case FDS_PATH_OK:
            return "ok";
        case FDS_PATH_ERR_EMPTY:
            return "empty path";
        case FDS_PATH_ERR_NOMEM:
            return "out of memory";
        case FDS_PATH_ERR_BAD_UNC:
            return "malformed UNC path";
        case FDS_PATH_ERR_UNSUPPORTED:
            return "unsupported path prefix";
        case FDS_PATH_ERR_BAD_KIND:
            return "root is not valid on this platform";
        case FDS_PATH_ERR_BAD_CHAR:
            return "invalid character";
        case FDS_PATH_ERR_RESERVED_NAME:
            return "reserved name";
        case FDS_PATH_ERR_TRAILING:
            return "name ends with a dot or a space";
        case FDS_PATH_ERR_TOO_LONG:
            return "path or name is too long";
        }
        return "unknown error";
    }

    char *fds_path_format(const FdsPath *p, FdsPathStyle style)
    {
        if (!p)
            return NULL;
        style = fds_path_resolve_style(style);
        bool win = style == FDS_PATH_WINDOWS;
        char sep = win ? '\\' : '/';

        if (!win && p->kind != FDS_PATH_RELATIVE && p->kind != FDS_PATH_ROOTED)
            return NULL;
        // A component must not turn into something else in the target style.
        for (usize i = 0; i < p->parts.size; i++)
        {
            if (strpbrk(p->parts.data[i], win ? "\\/:" : "/"))
                return NULL;
        }

        SB sb = sb_new();
        if (p->kind == FDS_PATH_ROOTED)
            sb_append_char(&sb, sep);
        else if (p->kind == FDS_PATH_UNC)
            sb_append(&sb, "\\\\");
        else if (p->drive)
        {
            sb_append_char(&sb, p->drive);
            sb_append_char(&sb, ':');
            if (p->kind == FDS_PATH_DRIVE_ABSOLUTE)
                sb_append_char(&sb, sep);
        }

        for (usize i = 0; i < p->parts.size; i++)
        {
            if (i > 0)
                sb_append_char(&sb, sep);
            sb_append(&sb, p->parts.data[i]);
        }

        if (sb.count == 0)
            sb_append_char(&sb, '.');
        return sb_to_cstr(&sb);
    }

    bool fds_path_push(FdsPath *p, const char *name)
    {
        // Both separators are rejected so that the result stays portable.
        if (!p || !name || !*name || strpbrk(name, "/\\"))
            return false;
        return sa_push(&p->parts, name);
    }

    bool fds_path_join(FdsPath *dst, const FdsPath *tail)
    {
        if (!dst || !tail || tail->kind != FDS_PATH_RELATIVE)
            return false;
        usize old_size = dst->parts.size;
        usize count = tail->parts.size; // taken once: dst may be the same as tail
        for (usize i = 0; i < count; i++)
        {
            if (!sa_push(&dst->parts, tail->parts.data[i]))
            {
                while (dst->parts.size > old_size)
                    sa_remove(&dst->parts, dst->parts.size - 1);
                return false;
            }
        }
        return true;
    }

    bool fds_path_pop(FdsPath *p)
    {
        if (!p || p->parts.size <= fds_path_root_parts(p))
            return false;
        return sa_remove(&p->parts, p->parts.size - 1);
    }

    void fds_path_normalize(FdsPath *p)
    {
        if (!p)
            return;
        usize base = fds_path_root_parts(p);
        // Above these roots there is nothing, so a leading ".." is dropped.
        bool has_root = p->kind == FDS_PATH_ROOTED || p->kind == FDS_PATH_UNC ||
                        p->kind == FDS_PATH_DRIVE_ABSOLUTE;

        usize i = base;
        while (i < p->parts.size)
        {
            const char *name = p->parts.data[i];
            if (!strcmp(name, "."))
            {
                sa_remove(&p->parts, i);
            }
            else if (!strcmp(name, ".."))
            {
                if (i > base && strcmp(p->parts.data[i - 1], "..") != 0)
                {
                    sa_remove(&p->parts, i);
                    sa_remove(&p->parts, i - 1);
                    i--;
                }
                else if (i == base && has_root)
                    sa_remove(&p->parts, i);
                else
                    i++;
            }
            else
                i++;
        }
    }

    bool fds_path_is_absolute(const FdsPath *p, FdsPathStyle style)
    {
        if (!p)
            return false;
        if (fds_path_resolve_style(style) == FDS_PATH_POSIX)
            return p->kind == FDS_PATH_ROOTED;
        return p->kind == FDS_PATH_DRIVE_ABSOLUTE || p->kind == FDS_PATH_UNC;
    }

    const char *fds_path_filename(const FdsPath *p)
    {
        if (!p || p->parts.size <= fds_path_root_parts(p))
            return NULL;
        return p->parts.data[p->parts.size - 1];
    }

    // Path functions End
    // ================================================================================================================

    // Hash functions Start
    // ================================================================================================================

    static u32 fds_hash_read32le(const void *ptr)
    {
        const u8 *p = (const u8 *)ptr;
        return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
    }

    static u64 fds_hash_read64le(const void *ptr)
    {
        const u8 *p = (const u8 *)ptr;
        return (u64)p[0] | ((u64)p[1] << 8) | ((u64)p[2] << 16) |
               ((u64)p[3] << 24) | ((u64)p[4] << 32) | ((u64)p[5] << 40) |
               ((u64)p[6] << 48) | ((u64)p[7] << 56);
    }

    static inline u64 fds_hash_rotl64(u64 x, unsigned r)
    {
        return (x << r) | (x >> (64 - r));
    }

    static inline u32 fds_hash_bswap32(u32 x)
    {
        return (x >> 24) | ((x >> 8) & 0x0000FF00U) | ((x << 8) & 0x00FF0000U) |
               (x << 24);
    }

    static inline u64 fds_hash_bswap64(u64 x)
    {
        return ((u64)fds_hash_bswap32((u32)x) << 32) |
               fds_hash_bswap32((u32)(x >> 32));
    }

    // Returns the lower and upper halves of a 64x64 multiplication.
    static void fds_hash_mul128(u64 a, u64 b, u64 *lo, u64 *hi)
    {
#if defined(__SIZEOF_INT128__) && !defined(FDS_HASH_NO_INT128)
        __uint128_t product = (__uint128_t)a * (__uint128_t)b;
        *lo = (u64)product;
        *hi = (u64)(product >> 64);
#else
        u64 a0 = (u32)a;
        u64 a1 = a >> 32;
        u64 b0 = (u32)b;
        u64 b1 = b >> 32;

        u64 t = a0 * b0;
        u64 w0 = (u32)t;
        u64 carry = t >> 32;

        t = a1 * b0 + carry;

        u64 w1 = (u32)t;
        u64 w2 = t >> 32;

        t = a0 * b1 + w1;

        *hi = a1 * b1 + w2 + (t >> 32);
        *lo = (t << 32) + w0;
#endif
    }

    // 64x64 -> 128 multiplication folded to 64 bits (XXH3 "mul128_fold64",
    // wyhash "mix").
    static u64 fds_hash_mulfold(u64 a, u64 b)
    {
        u64 lo, hi;
        fds_hash_mul128(a, b, &lo, &hi);
        return lo ^ hi;
    }

    // ---- XXH64 ----

#define FDS_XXH_PRIME64_1 11400714785074694791ULL
#define FDS_XXH_PRIME64_2 14029467366897019727ULL
#define FDS_XXH_PRIME64_3 1609587929392839161ULL
#define FDS_XXH_PRIME64_4 9650029242287828579ULL
#define FDS_XXH_PRIME64_5 2870177450012600261ULL

    static u64 fds_xxh64_round(u64 acc, u64 input)
    {
        acc += input * FDS_XXH_PRIME64_2;
        acc = fds_hash_rotl64(acc, 31);
        return acc * FDS_XXH_PRIME64_1;
    }

    static u64 fds_xxh64_merge(u64 acc, u64 value)
    {
        acc ^= fds_xxh64_round(0, value);
        return acc * FDS_XXH_PRIME64_1 + FDS_XXH_PRIME64_4;
    }

    static u64 fds_xxh64_avalanche(u64 hash)
    {
        hash ^= hash >> 33;
        hash *= FDS_XXH_PRIME64_2;
        hash ^= hash >> 29;
        hash *= FDS_XXH_PRIME64_3;
        hash ^= hash >> 32;
        return hash;
    }

    static u64 fds_hash_xxh64(const void *input, usize len, u64 seed)
    {
        const u8 *p = len ? (const u8 *)input : (const u8 *)"";
        const u8 *end = p + len;
        u64 hash;

        if (len >= 32)
        {
            const u8 *limit = end - 32;

            u64 v1 = seed + FDS_XXH_PRIME64_1 + FDS_XXH_PRIME64_2;
            u64 v2 = seed + FDS_XXH_PRIME64_2;
            u64 v3 = seed;
            u64 v4 = seed - FDS_XXH_PRIME64_1;

            do
            {
                v1 = fds_xxh64_round(v1, fds_hash_read64le(p));
                p += 8;
                v2 = fds_xxh64_round(v2, fds_hash_read64le(p));
                p += 8;
                v3 = fds_xxh64_round(v3, fds_hash_read64le(p));
                p += 8;
                v4 = fds_xxh64_round(v4, fds_hash_read64le(p));
                p += 8;
            } while (p <= limit);

            hash = fds_hash_rotl64(v1, 1) + fds_hash_rotl64(v2, 7) +
                   fds_hash_rotl64(v3, 12) + fds_hash_rotl64(v4, 18);

            hash = fds_xxh64_merge(hash, v1);
            hash = fds_xxh64_merge(hash, v2);
            hash = fds_xxh64_merge(hash, v3);
            hash = fds_xxh64_merge(hash, v4);
        }
        else
        {
            hash = seed + FDS_XXH_PRIME64_5;
        }

        hash += (u64)len;

        while ((usize)(end - p) >= 8)
        {
            u64 k = fds_xxh64_round(0, fds_hash_read64le(p));
            hash ^= k;
            hash = fds_hash_rotl64(hash, 27) * FDS_XXH_PRIME64_1 + FDS_XXH_PRIME64_4;
            p += 8;
        }

        if ((usize)(end - p) >= 4)
        {
            hash ^= (u64)fds_hash_read32le(p) * FDS_XXH_PRIME64_1;
            hash = fds_hash_rotl64(hash, 23) * FDS_XXH_PRIME64_2 + FDS_XXH_PRIME64_3;
            p += 4;
        }

        while (p < end)
        {
            hash ^= (u64)*p * FDS_XXH_PRIME64_5;
            hash = fds_hash_rotl64(hash, 11) * FDS_XXH_PRIME64_1;
            p++;
        }

        return fds_xxh64_avalanche(hash);
    }

    // ---- XXH3 64 ----

#define FDS_XXH3_MX1 0x165667919E3779F9ULL
#define FDS_XXH3_MX2 0x9FB21C651E98DF25ULL

    /*
     * XXH3 reference constants.
     *
     * Based on xxHash v0.8.4.
     * Copyright (C) 2012-2023 Yann Collet.
     *
     * BSD 2-Clause License:
     *
     * Redistribution and use in source and binary forms, with or without
     * modification, are permitted provided that the following conditions
     * are met:
     *
     * 1. Redistributions of source code must retain the above copyright
     * notice, this list of conditions and the following disclaimer.
     *
     * 2. Redistributions in binary form must reproduce the above copyright
     * notice, this list of conditions and the following disclaimer in the
     * documentation and/or other materials provided with the distribution.
     *
     * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
     * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
     * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
     * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
     * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
     * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
     * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
     * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
     * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
     * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
     * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
     */

    static const u8 fds_xxh3_secret[192] = {
        0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c,
        0xf7, 0x21, 0xad, 0x1c, 0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb,
        0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f, 0xcb, 0x79, 0xe6, 0x4e,
        0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
        0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6,
        0x81, 0x3a, 0x26, 0x4c, 0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb,
        0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3, 0x71, 0x64, 0x48, 0x97,
        0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
        0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7,
        0xc7, 0x0b, 0x4f, 0x1d, 0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31,
        0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64, 0xea, 0xc5, 0xac, 0x83,
        0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
        0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26,
        0x29, 0xd4, 0x68, 0x9e, 0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc,
        0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce, 0x45, 0xcb, 0x3a, 0x8f,
        0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e};

    static u64 fds_xxh3_avalanche(u64 hash)
    {
        hash ^= hash >> 37;
        hash *= FDS_XXH3_MX1;
        hash ^= hash >> 32;
        return hash;
    }

    static u64 fds_xxh3_rrmxmx(u64 hash, u64 len)
    {
        hash ^= fds_hash_rotl64(hash, 49) ^ fds_hash_rotl64(hash, 24);
        hash *= FDS_XXH3_MX2;
        hash ^= (hash >> 35) + len;
        hash *= FDS_XXH3_MX2;
        hash ^= hash >> 28;
        return hash;
    }

    static u64 fds_xxh3_mix16(const u8 *input, const u8 *secret, u64 seed)
    {
        u64 lo = fds_hash_read64le(input) ^ (fds_hash_read64le(secret) + seed);
        u64 hi =
            fds_hash_read64le(input + 8) ^ (fds_hash_read64le(secret + 8) - seed);
        return fds_hash_mulfold(lo, hi);
    }

    static u64 fds_xxh3_len0to16(const u8 *p, usize len, const u8 *secret,
                                 u64 seed)
    {
        if (len > 8)
        {
            u64 bit1 =
                (fds_hash_read64le(secret + 24) ^ fds_hash_read64le(secret + 32)) +
                seed;
            u64 bit2 =
                (fds_hash_read64le(secret + 40) ^ fds_hash_read64le(secret + 48)) -
                seed;

            u64 lo = fds_hash_read64le(p) ^ bit1;
            u64 hi = fds_hash_read64le(p + len - 8) ^ bit2;

            return fds_xxh3_avalanche((u64)len + fds_hash_bswap64(lo) + hi +
                                      fds_hash_mulfold(lo, hi));
        }

        if (len >= 4)
        {
            u64 keyed_seed = seed ^ ((u64)fds_hash_bswap32((u32)seed) << 32);

            u32 in1 = fds_hash_read32le(p);
            u32 in2 = fds_hash_read32le(p + len - 4);

            u64 bit =
                (fds_hash_read64le(secret + 8) ^ fds_hash_read64le(secret + 16)) -
                keyed_seed;

            u64 input64 = ((u64)in1 << 32) | in2;

            return fds_xxh3_rrmxmx(input64 ^ bit, len);
        }

        if (len > 0)
        {
            u32 combined = ((u32)p[0] << 16) | ((u32)p[len >> 1] << 24) |
                           ((u32)p[len - 1]) | ((u32)len << 8);

            u64 bit =
                (u64)(fds_hash_read32le(secret) ^ fds_hash_read32le(secret + 4)) +
                seed;

            return fds_xxh64_avalanche((u64)combined ^ bit);
        }

        return fds_xxh64_avalanche(
            seed ^ (fds_hash_read64le(secret + 56) ^ fds_hash_read64le(secret + 64)));
    }

    static u64 fds_xxh3_len17to128(const u8 *p, usize len, const u8 *secret,
                                   u64 seed)
    {
        u64 acc = (u64)len * FDS_XXH_PRIME64_1;

        if (len > 32)
        {
            if (len > 64)
            {
                if (len > 96)
                {
                    acc += fds_xxh3_mix16(p + 48, secret + 96, seed);
                    acc += fds_xxh3_mix16(p + len - 64, secret + 112, seed);
                }

                acc += fds_xxh3_mix16(p + 32, secret + 64, seed);
                acc += fds_xxh3_mix16(p + len - 48, secret + 80, seed);
            }

            acc += fds_xxh3_mix16(p + 16, secret + 32, seed);
            acc += fds_xxh3_mix16(p + len - 32, secret + 48, seed);
        }

        acc += fds_xxh3_mix16(p, secret, seed);
        acc += fds_xxh3_mix16(p + len - 16, secret + 16, seed);

        return fds_xxh3_avalanche(acc);
    }

    static u64 fds_xxh3_len129to240(const u8 *p, usize len, const u8 *secret,
                                    u64 seed)
    {
        u64 acc = (u64)len * FDS_XXH_PRIME64_1;
        unsigned rounds = (unsigned)(len / 16);

        for (unsigned i = 0; i < 8; i++)
            acc += fds_xxh3_mix16(p + 16 * i, secret + 16 * i, seed);

        u64 acc_end = fds_xxh3_mix16(p + len - 16, secret + 119, seed);

        acc = fds_xxh3_avalanche(acc);

        for (unsigned i = 8; i < rounds; i++)
            acc_end += fds_xxh3_mix16(p + 16 * i, secret + 16 * (i - 8) + 3, seed);

        return fds_xxh3_avalanche(acc + acc_end);
    }

    static void fds_xxh3_accum_stripe(u64 acc[8], const u8 *p, const u8 *secret)
    {
        for (unsigned i = 0; i < 8; i++)
        {
            u64 value = fds_hash_read64le(p + 8 * i);
            u64 keyed = value ^ fds_hash_read64le(secret + 8 * i);

            acc[i ^ 1] += value;
            acc[i] += (u64)(u32)keyed * (u64)(u32)(keyed >> 32);
        }
    }

    static void fds_xxh3_scramble(u64 acc[8], const u8 *secret)
    {
        for (unsigned i = 0; i < 8; i++)
        {
            u64 value = acc[i];

            value ^= value >> 47;
            value ^= fds_hash_read64le(secret + 8 * i);
            value *= 0x9E3779B1U;

            acc[i] = value;
        }
    }

    static u64 fds_xxh3_long(const u8 *p, usize len, const u8 *secret)
    {
        u64 acc[8] = {0xC2B2AE3DU, FDS_XXH_PRIME64_1, FDS_XXH_PRIME64_2,
                      FDS_XXH_PRIME64_3, FDS_XXH_PRIME64_4, 0x85EBCA77U,
                      FDS_XXH_PRIME64_5, 0x9E3779B1U};

        const usize block_len = 1024;
        const usize stripe_len = 64;
        const usize secret_rate = 8;

        usize blocks = (len - 1) / block_len;

        for (usize b = 0; b < blocks; b++)
        {
            const u8 *block = p + b * block_len;

            for (usize s = 0; s < 16; s++)
                fds_xxh3_accum_stripe(acc, block + s * stripe_len,
                                      secret + s * secret_rate);

            fds_xxh3_scramble(acc, secret + 128);
        }

        usize remaining = len - blocks * block_len;
        usize stripes = (remaining - 1) / stripe_len;
        const u8 *last_block = p + blocks * block_len;

        for (usize s = 0; s < stripes; s++)
            fds_xxh3_accum_stripe(acc, last_block + s * stripe_len,
                                  secret + s * secret_rate);

        fds_xxh3_accum_stripe(acc, p + len - 64, secret + 121);

        u64 result = (u64)len * FDS_XXH_PRIME64_1;

        for (unsigned i = 0; i < 4; i++)
        {
            result += fds_hash_mulfold(
                acc[2 * i] ^ fds_hash_read64le(secret + 11 + 16 * i),
                acc[2 * i + 1] ^ fds_hash_read64le(secret + 19 + 16 * i));
        }

        return fds_xxh3_avalanche(result);
    }

    static u64 fds_hash_xxh3(const void *input, usize len, u64 seed)
    {
        const u8 *p = (const u8 *)input;

        if (len <= 16)
            return fds_xxh3_len0to16(p, len, fds_xxh3_secret, seed);

        if (len <= 128)
            return fds_xxh3_len17to128(p, len, fds_xxh3_secret, seed);

        if (len <= 240)
            return fds_xxh3_len129to240(p, len, fds_xxh3_secret, seed);

        if (seed == 0)
            return fds_xxh3_long(p, len, fds_xxh3_secret);

        // For long inputs XXH3 derives a custom secret from the seed.
        u8 custom_secret[192];

        for (unsigned i = 0; i < 192; i += 16)
        {
            u64 a = fds_hash_read64le(fds_xxh3_secret + i) + seed;
            u64 b = fds_hash_read64le(fds_xxh3_secret + i + 8) - seed;

            for (unsigned j = 0; j < 8; j++)
            {
                custom_secret[i + j] = (u8)(a >> (8 * j));
                custom_secret[i + 8 + j] = (u8)(b >> (8 * j));
            }
        }

        return fds_xxh3_long(p, len, custom_secret);
    }

    // ---- FNV-1a 64 ----

    static u64 fds_hash_fnv1a64(const void *data, usize len, u64 seed)
    {
        const u8 *p = (const u8 *)data;

        // Seed zero selects the standard FNV-1a offset basis.
        u64 hash = seed ? seed : 14695981039346656037ULL;

        for (usize i = 0; i < len; i++)
        {
            hash ^= p[i];
            hash *= 1099511628211ULL;
        }

        return hash;
    }

    // ---- wyhash v4.3 (public domain, The Unlicense) ----

    static u64 fds_hash_wyhash(const void *key, usize len, u64 seed)
    {
        static const u64 secret[4] = {0x2d358dccaa6c78a5ULL, 0x8bb84b93962eacc9ULL,
                                      0x4b33a62ed433d4a3ULL, 0x4d5a2da51de1aa47ULL};

        const u8 *p = (const u8 *)key;
        u64 a, b;

        seed ^= fds_hash_mulfold(seed ^ secret[0], secret[1]);

        if (len <= 16)
        {
            if (len >= 4)
            {
                a = ((u64)fds_hash_read32le(p) << 32) |
                    fds_hash_read32le(p + ((len >> 3) << 2));
                b = ((u64)fds_hash_read32le(p + len - 4) << 32) |
                    fds_hash_read32le(p + len - 4 - ((len >> 3) << 2));
            }
            else if (len > 0)
            {
                a = ((u64)p[0] << 16) | ((u64)p[len >> 1] << 8) | p[len - 1];
                b = 0;
            }
            else
            {
                a = 0;
                b = 0;
            }
        }
        else
        {
            usize i = len;

            if (i >= 48)
            {
                u64 see1 = seed;
                u64 see2 = seed;

                do
                {
                    seed = fds_hash_mulfold(fds_hash_read64le(p) ^ secret[1],
                                            fds_hash_read64le(p + 8) ^ seed);
                    see1 = fds_hash_mulfold(fds_hash_read64le(p + 16) ^ secret[2],
                                            fds_hash_read64le(p + 24) ^ see1);
                    see2 = fds_hash_mulfold(fds_hash_read64le(p + 32) ^ secret[3],
                                            fds_hash_read64le(p + 40) ^ see2);
                    p += 48;
                    i -= 48;
                } while (i >= 48);

                seed ^= see1 ^ see2;
            }

            while (i > 16)
            {
                seed = fds_hash_mulfold(fds_hash_read64le(p) ^ secret[1],
                                        fds_hash_read64le(p + 8) ^ seed);
                p += 16;
                i -= 16;
            }

            a = fds_hash_read64le(p + i - 16);
            b = fds_hash_read64le(p + i - 8);
        }

        a ^= secret[1];
        b ^= seed;

        u64 lo, hi;
        fds_hash_mul128(a, b, &lo, &hi);

        return fds_hash_mulfold(lo ^ secret[0] ^ (u64)len, hi ^ secret[1]);
    }

    // ---- Public API ----

    bool fds_hash_init(FdsHash *hash, FdsHashAlgorithm algorithm, u64 seed)
    {
        if (!hash)
            return false;

        switch (algorithm)
        {
        case FDS_HASH_XXH3_64:
        case FDS_HASH_XXH64:
        case FDS_HASH_FNV1A_64:
        case FDS_HASH_WYHASH:
            hash->algorithm = algorithm;
            hash->seed = seed;
            return true;
        }
        return false;
    }

    u64 fds_hash_data(const FdsHash *hash, const void *data, usize size)
    {
        if (!hash || (!data && size != 0))
            return 0;

        switch (hash->algorithm)
        {
        case FDS_HASH_XXH3_64:
            return fds_hash_xxh3(data, size, hash->seed);
        case FDS_HASH_XXH64:
            return fds_hash_xxh64(data, size, hash->seed);
        case FDS_HASH_FNV1A_64:
            return fds_hash_fnv1a64(data, size, hash->seed);
        case FDS_HASH_WYHASH:
            return fds_hash_wyhash(data, size, hash->seed);
        }
        return 0;
    }

    u64 fds_hash_sv(const FdsHash *hash, SV sv)
    {
        return fds_hash_data(hash, sv.data, sv.count);
    }

    u64 fds_hash_cstr(const FdsHash *hash, const char *str)
    {
        return str ? fds_hash_data(hash, str, strlen(str)) : 0;
    }

    // Hash functions End
    // ================================================================================================================

    // Random functions Start
    // ================================================================================================================

    // Small float helpers so that this module does not need <math.h> / -lm.
    static inline f32 fds_absf(f32 x) { return x < 0.0f ? -x : x; }
    static inline f32 fds_maxf(f32 a, f32 b) { return a > b ? a : b; }

    // Round half away from zero (like roundf).
    static inline f32 fds_roundf(f32 x)
    {
        if (fds_absf(x) >= 8388608.0f) // 2^23: every float here is already integral
            return x;
        f32 whole = (f32)(s32)x;
        f32 frac = x - whole;
        if (frac >= 0.5f)
            return whole + 1.0f;
        if (frac <= -0.5f)
            return whole - 1.0f;
        return whole;
    }

    FdsRng fds_rng_init(u32 seed)
    {
        FDS_ASSERT(seed != 0, "RNG seed cannot be 0");
        FdsRng rng;
        rng.state = seed;
        return rng;
    }

    u32 fds_rng_u32(FdsRng *rng)
    {
        FDS_ASSERT(rng != NULL, "RNG pointer is NULL");
        FDS_ASSERT(rng->state != 0, "RNG state cannot be 0");
        u32 x = rng->state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng->state = x;
        return x;
    }

    f32 fds_rng_f32(FdsRng *rng)
    {
        // 24 random bits: exactly representable in a float, result is in [0, 1).
        return (f32)(fds_rng_u32(rng) & 0xFFFFFF) / 16777216.0f;
    }

    s32 fds_rng_rangei(FdsRng *rng, s32 min_val, s32 max_val)
    {
        FDS_ASSERT(min_val <= max_val, "min_val must be <= max_val");
        if (min_val == max_val)
            return min_val;

        // Unsigned arithmetic: max - min + 1 can exceed INT32_MAX.
        u32 span = (u32)max_val - (u32)min_val + 1u;
        u32 r = fds_rng_u32(rng);
        if (span != 0) // 0 means the full 32-bit range
            r %= span;
        return (s32)((u32)min_val + r);
    }

    f32 fds_rng_rangef(FdsRng *rng, f32 min_val, f32 max_val)
    {
        FDS_ASSERT(min_val <= max_val, "min_val must be <= max_val");
        return min_val + fds_rng_f32(rng) * (max_val - min_val);
    }

    bool fds_rng_bool(FdsRng *rng) { return (fds_rng_u32(rng) & 1) != 0; }

    bool fds_rng_chance(FdsRng *rng, f32 probability)
    {
        // "<": probability 0 never succeeds, probability 1 always does.
        return fds_rng_f32(rng) < probability;
    }

    // ---- Sloppy helpers ----

    SloppyRNG sloppy_rng_init(u32 seed)
    {
        SloppyRNG rng;
        rng.state = seed ? seed : 0xACE1u;
        return rng;
    }

    u32 sloppy_rng_next(SloppyRNG *rng) { return fds_rng_u32(rng); }

    f32 sloppy_rand01(SloppyRNG *rng) { return fds_rng_f32(rng); }

    f32 sloppy_rand_range(SloppyRNG *rng, f32 min, f32 max)
    {
        // No min <= max assert here: sloppy_jitter relies on being forgiving.
        return min + sloppy_rand01(rng) * (max - min);
    }

    bool sloppy_chance(SloppyRNG *rng, f32 probability)
    {
        return fds_rng_chance(rng, probability);
    }

    f32 sloppy_jitter(SloppyRNG *rng, f32 val, f32 amount)
    {
        return val + sloppy_rand_range(rng, -amount, amount);
    }

    // Average of three uniform samples: a cheap bell-shaped curve in [min, max).
    f32 sloppy_rand_bell(SloppyRNG *rng, f32 min, f32 max)
    {
        f32 u1 = sloppy_rand_range(rng, min, max);
        f32 u2 = sloppy_rand_range(rng, min, max);
        f32 u3 = sloppy_rand_range(rng, min, max);
        return (u1 + u2 + u3) / 3.0f;
    }

    bool sloppy_eq(f32 a, f32 b, f32 max_diff)
    {
        return fds_absf(a - b) <= max_diff;
    }

    bool sloppy_eq_rel(f32 a, f32 b, f32 rel_eps)
    {
        f32 largest = fds_maxf(fds_absf(a), fds_absf(b));
        return fds_absf(a - b) <= largest * rel_eps;
    }

    bool sloppy_between(f32 val, f32 min, f32 max, f32 margin)
    {
        return val >= (min - margin) && val <= (max + margin);
    }

    s32 sloppy_sign(f32 val, f32 deadzone)
    {
        if (fds_absf(val) <= deadzone)
            return 0;
        return (val > 0.0f) ? 1 : -1;
    }

    f32 sloppy_snap(f32 val, f32 step)
    {
        if (step <= 0.0f)
            return val;
        return fds_roundf(val / step) * step;
    }

    // Random functions End
    // ================================================================================================================

    // Environment functions Start
    // ================================================================================================================

    static bool fds_env_is_name_start(char c)
    {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
    }

    static bool fds_env_is_name_char(char c)
    {
        return fds_env_is_name_start(c) || (c >= '0' && c <= '9');
    }

    static bool fds_env_valid_name_n(const char *name, usize len)
    {
        if (!name || len == 0 || !fds_env_is_name_start(name[0]))
            return false;
        for (usize i = 1; i < len; ++i)
        {
            if (!fds_env_is_name_char(name[i]))
                return false;
        }
        return true;
    }

    // Hands the buffer of `sb` over to the caller (release with fds_free).
    static char *fds_env_sb_detach(SB *sb)
    {
        char *result = sb_to_cstr(sb);
        sb->items = NULL;
        sb->count = 0;
        sb->capacity = 0;
        return result;
    }

    char *fds_env_get(const char *name)
    {
        if (!name || !name[0] || strchr(name, '='))
            return NULL;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        if (!wname)
            return NULL;

        SetLastError(ERROR_SUCCESS);
        DWORD needed = GetEnvironmentVariableW(wname, NULL, 0);

        if (needed == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
        {
            FDS_FREE(wname);
            return NULL;
        }

        // The value can change between the two calls, so retry a few times.
        DWORD capacity = needed ? needed : 1;
        wchar_t *wvalue = NULL;

        for (s32 attempt = 0; attempt < 4; ++attempt)
        {
            wvalue = (wchar_t *)FDS_MALLOC((usize)capacity * sizeof(wchar_t));
            if (!wvalue)
                break;

            wvalue[0] = L'\0';
            SetLastError(ERROR_SUCCESS);
            DWORD copied = GetEnvironmentVariableW(wname, wvalue, capacity);

            if (copied == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
            {
                FDS_FREE(wvalue);
                wvalue = NULL;
                break;
            }
            if (copied < capacity)
                break; // success, a defined but empty variable has copied == 0

            FDS_FREE(wvalue);
            wvalue = NULL;
            capacity = copied + 1;
        }

        FDS_FREE(wname);
        if (!wvalue)
            return NULL;

        char *result = fds_internal_utf16_to_utf8(wvalue);
        FDS_FREE(wvalue);
        return result;
#else
        const char *value = getenv(name);
        return value ? fds_strdup(value) : NULL;
#endif
    }

    // Like fds_env_get, but an empty value counts as "not set".
    static char *fds_env_get_nonempty(const char *name)
    {
        char *value = fds_env_get(name);
        if (value && !value[0])
        {
            FDS_FREE(value);
            return NULL;
        }
        return value;
    }

    bool fds_env_set(const char *name, const char *value)
    {
        if (!name || !name[0] || !value || strchr(name, '='))
            return false;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        wchar_t *wvalue = fds_internal_utf8_to_utf16(value);
        BOOL ok = FALSE;

        if (wname && wvalue)
            ok = SetEnvironmentVariableW(wname, wvalue);

        FDS_FREE(wname);
        FDS_FREE(wvalue);
        return ok != 0;
#else
        return setenv(name, value, 1) == 0;
#endif
    }

    bool fds_env_unset(const char *name)
    {
        if (!name || !name[0] || strchr(name, '='))
            return false;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        BOOL ok = wname ? SetEnvironmentVariableW(wname, NULL) : FALSE;
        FDS_FREE(wname);
        return ok != 0;
#else
        return unsetenv(name) == 0;
#endif
    }

    static void fds_env_append_variable(SB *out, SV name, SV literal)
    {
        char *key = sv_to_cstr(name);
        char *value = fds_env_get(key);
        FDS_FREE(key);

        if (value)
        {
            sb_append(out, value);
            FDS_FREE(value);
        }
        else
        {
            // Unknown variable: preserve the original expression.
            sb_append_sv(out, literal);
        }
    }

    char *fds_env_expand(const char *str)
    {
        if (!str)
            return NULL;

        SB out = sb_new();
        SV in = sv_from_cstr(str);
        usize i = 0;

        while (i < in.count)
        {
            char c = in.data[i];

            // %NAME%
            if (c == '%')
            {
                SV rest = sv_from_parts(in.data + i + 1, in.count - i - 1);
                usize close = sv_find_char(rest, '%');

                if (close != SV_NPOS && fds_env_valid_name_n(rest.data, close))
                {
                    fds_env_append_variable(&out, sv_from_parts(rest.data, close),
                                            sv_from_parts(in.data + i, close + 2));
                    i += close + 2;
                    continue;
                }
            }

            // $NAME or ${NAME}
            if (c == '$' && i + 1 < in.count)
            {
                const char *name = in.data + i + 1;
                usize avail = in.count - i - 1;

                if (name[0] == '{')
                {
                    SV rest = sv_from_parts(name + 1, avail - 1);
                    usize close = sv_find_char(rest, '}');

                    if (close != SV_NPOS && fds_env_valid_name_n(rest.data, close))
                    {
                        fds_env_append_variable(&out, sv_from_parts(rest.data, close),
                                                sv_from_parts(in.data + i, close + 3));
                        i += close + 3;
                        continue;
                    }
                }
                else if (fds_env_is_name_start(name[0]))
                {
                    usize len = 1;
                    while (len < avail && fds_env_is_name_char(name[len]))
                        ++len;

                    fds_env_append_variable(&out, sv_from_parts(name, len),
                                            sv_from_parts(in.data + i, len + 1));
                    i += len + 1;
                    continue;
                }
            }

            sb_append_char(&out, c);
            ++i;
        }

        return fds_env_sb_detach(&out);
    }

    // Parses the part after '=' of a .env line. Returns false on a syntax error
    // (unterminated quote, text after the closing quote).
    static bool fds_env_parse_value(SV raw, char **out_value)
    {
        *out_value = NULL;
        raw = sv_trim_ext(raw);

        SB value = sb_new();

        if (raw.count > 0 && (raw.data[0] == '\'' || raw.data[0] == '"'))
        {
            char quote = raw.data[0];
            usize i = 1;
            bool closed = false;

            while (i < raw.count)
            {
                char c = raw.data[i++];

                if (c == quote)
                {
                    closed = true;
                    break;
                }

                if (quote == '"' && c == '\\' && i < raw.count)
                {
                    char escaped = raw.data[i++];

                    switch (escaped)
                    {
                    case 'n':
                        sb_append_char(&value, '\n');
                        break;
                    case 'r':
                        sb_append_char(&value, '\r');
                        break;
                    case 't':
                        sb_append_char(&value, '\t');
                        break;
                    case '\\':
                    case '"':
                    case '$':
                        sb_append_char(&value, escaped);
                        break;
                    default:
                        sb_append_char(&value, '\\');
                        sb_append_char(&value, escaped);
                        break;
                    }
                }
                else
                {
                    sb_append_char(&value, c);
                }
            }

            SV tail = sv_trim_ext(sv_from_parts(raw.data + i, raw.count - i));

            if (!closed || (tail.count > 0 && tail.data[0] != '#'))
            {
                sb_free(&value);
                return false;
            }
        }
        else
        {
            usize end = raw.count;

            // Inline comments require whitespace before '#'.
            for (usize i = 1; i < raw.count; ++i)
            {
                if (raw.data[i] == '#' && isspace((unsigned char)raw.data[i - 1]))
                {
                    end = i;
                    break;
                }
            }

            sb_append_sv(&value, sv_trim_ext(sv_from_parts(raw.data, end)));
        }

        *out_value = fds_env_sb_detach(&value);
        return true;
    }

    // keys[i] / vals[i] are one assignment. The last occurrence of a key wins.
    static bool fds_env_store(StringArray *keys, StringArray *vals, SV key,
                              const char *value)
    {
        char *name = sv_to_cstr(key);
        usize idx = sa_find(keys, name);
        bool ok;

        if (idx != (usize)-1)
            ok = sa_set(vals, idx, value);
        else
            ok = sa_push(keys, name) && sa_push(vals, value);

        FDS_FREE(name);
        return ok;
    }

    bool fds_env_load_ex(const char *filepath, bool overwrite_existing)
    {
        if (!filepath)
            return false;

        void *file_data = NULL;
        usize file_size = 0;

        if (!fds_file_read_bytes(filepath, &file_data, &file_size))
            return false;

        // .env is a text file, an embedded NUL is invalid.
        if (file_size > 0 && memchr(file_data, '\0', file_size) != NULL)
        {
            FDS_FREE(file_data);
            return false;
        }

        StringArray keys = zero;
        StringArray vals = zero;
        bool ok = true;

        SV text = sv_from_parts((const char *)file_data, file_size);
        sv_consume(&text, SV("\xEF\xBB\xBF")); // UTF-8 BOM

        SV line;
        while (ok && sv_next_line(&text, &line) == 0)
        {
            line = sv_trim_ext(line);

            if (line.count == 0 || line.data[0] == '#')
                continue;

            // Optional "export " prefix.
            if (line.count > 7 && sv_starts_with(line, SV("export")) &&
                isspace((unsigned char)line.data[6]))
            {
                sv_remove_prefix(&line, 6);
                line = sv_trim_left_ext(line);
            }

            usize equal = sv_find_char(line, '=');
            if (equal == SV_NPOS)
            {
                ok = false;
                break;
            }

            SV key = sv_trim_ext(sv_from_parts(line.data, equal));
            if (!fds_env_valid_name_n(key.data, key.count))
            {
                ok = false;
                break;
            }

            char *value = NULL;
            SV raw = sv_from_parts(line.data + equal + 1, line.count - equal - 1);

            if (!fds_env_parse_value(raw, &value))
            {
                ok = false;
                break;
            }

            ok = fds_env_store(&keys, &vals, key, value);
            FDS_FREE(value);
        }

        FDS_FREE(file_data);

        // Apply only after the whole file parsed successfully.
        for (usize i = 0; ok && i < keys.size; ++i)
        {
            if (!overwrite_existing)
            {
                char *existing = fds_env_get(keys.data[i]);
                if (existing)
                {
                    FDS_FREE(existing);
                    continue;
                }
            }
            ok = fds_env_set(keys.data[i], vals.data[i]);
        }

        sa_free(&keys);
        sa_free(&vals);
        return ok;
    }

    bool fds_env_load(const char *filepath)
    {
        return fds_env_load_ex(filepath, false);
    }

    // Takes ownership of `path`: returns it without trailing separators (and with
    // the separators of this platform), or unchanged if it cannot be parsed.
    static char *fds_env_clean_path(char *path)
    {
        char *clean = fds_path_clean(path, FDS_PATH_NATIVE);
        if (!clean)
            return path;
        FDS_FREE(path);
        return clean;
    }

    static bool fds_env_path_is_absolute(const char *str)
    {
        FdsPath p;
        if (fds_path_parse(&p, str, FDS_PATH_NATIVE) != FDS_PATH_OK)
            return false;
        bool absolute = fds_path_is_absolute(&p, FDS_PATH_NATIVE);
        fds_path_free(&p);
        return absolute;
    }

    // $env_name if it is set to an absolute path, otherwise ~/home_subdir.
    static char *fds_env_dir(const char *env_name, const char *home_subdir)
    {
        char *dir = env_name ? fds_env_get_nonempty(env_name) : NULL;

        if (dir && fds_env_path_is_absolute(dir))
            return fds_env_clean_path(dir);
        FDS_FREE(dir);

        char *home = fds_get_user_home();
        if (!home)
            return NULL;

        char *result = fds_path_join_str(home, home_subdir);
        FDS_FREE(home);
        return result;
    }

    char *fds_get_user_home(void)
    {
#ifdef _WIN32
        char *home = fds_env_get_nonempty("USERPROFILE");
        if (home)
            return fds_env_clean_path(home);

        char *drive = fds_env_get_nonempty("HOMEDRIVE");
        char *path = fds_env_get_nonempty("HOMEPATH");
        char *result = NULL;

        if (drive && path)
        {
            SB joined = sb_new();
            sb_appendf(&joined, "%s%s", drive, path);
            result = fds_env_clean_path(fds_env_sb_detach(&joined));
        }

        FDS_FREE(drive);
        FDS_FREE(path);
        return result;
#else
        char *home = fds_env_get_nonempty("HOME");
        if (home)
            return fds_env_clean_path(home);

        struct passwd *pw = getpwuid(getuid());
        if (pw && pw->pw_dir && pw->pw_dir[0])
            return fds_env_clean_path(fds_strdup(pw->pw_dir));
        return NULL;
#endif
    }

    char *fds_get_user_config_dir(void)
    {
#if defined(_WIN32)
        return fds_env_dir("APPDATA", "AppData/Roaming");
#elif defined(__APPLE__)
        return fds_env_dir(NULL, "Library/Application Support");
#else
        return fds_env_dir("XDG_CONFIG_HOME", ".config");
#endif
    }

    char *fds_get_user_cache_dir(void)
    {
#if defined(_WIN32)
        return fds_env_dir("LOCALAPPDATA", "AppData/Local");
#elif defined(__APPLE__)
        return fds_env_dir(NULL, "Library/Caches");
#else
        return fds_env_dir("XDG_CACHE_HOME", ".cache");
#endif
    }

    char *fds_get_temp_dir(void)
    {
#ifdef _WIN32
        DWORD capacity = MAX_PATH;

        for (s32 attempt = 0; attempt < 4; ++attempt)
        {
            wchar_t *buffer = (wchar_t *)FDS_MALLOC((usize)capacity * sizeof(wchar_t));
            if (!buffer)
                return NULL;

            DWORD length = GetTempPathW(capacity, buffer);

            if (length == 0)
            {
                FDS_FREE(buffer);
                break;
            }

            if (length < capacity)
            {
                char *result = fds_internal_utf16_to_utf8(buffer);
                FDS_FREE(buffer);
                return result ? fds_env_clean_path(result) : NULL;
            }

            FDS_FREE(buffer);
            capacity = length + 1; // too small: `length` is the required size
        }

        char *fallback = fds_env_get_nonempty("TEMP");
        if (!fallback)
            fallback = fds_env_get_nonempty("TMP");
        return fallback ? fds_env_clean_path(fallback) : NULL;
#else
        char *dir = fds_env_get_nonempty("TMPDIR");
        return dir ? fds_env_clean_path(dir) : fds_strdup("/tmp");
#endif
    }

    // Environment functions End
    // ================================================================================================================

    // FdsPath wrappers Start
    // ================================================================================================================

    char *fds_path_clean(const char *str, FdsPathStyle style)
    {
        FdsPath p;
        if (fds_path_parse(&p, str, style) != FDS_PATH_OK)
            return NULL;
        char *result = fds_path_format(&p, style);
        fds_path_free(&p);
        return result;
    }

    char *fds_path_join_str(const char *base, const char *tail)
    {
        FdsPath b, t;
        char *result = NULL;

        if (fds_path_parse(&b, base, FDS_PATH_NATIVE) == FDS_PATH_OK)
        {
            if (fds_path_parse(&t, tail, FDS_PATH_NATIVE) == FDS_PATH_OK)
            {
                if (fds_path_join(&b, &t))
                    result = fds_path_format(&b, FDS_PATH_NATIVE);
                fds_path_free(&t);
            }
            fds_path_free(&b);
        }
        return result;
    }

    s32 fds_path_cwd(FdsPath *out)
    {
        if (!out)
            return 1;
        memset(out, 0, sizeof(*out));

        char *cwd = NULL;

#ifdef _WIN32
        // fds_get_cwd uses the ANSI API; this one keeps non-ASCII folders intact.
        DWORD need = GetCurrentDirectoryW(0, NULL);
        wchar_t *wide = need ? (wchar_t *)FDS_MALLOC((usize)need * sizeof(wchar_t))
                             : NULL;
        if (wide)
        {
            DWORD got = GetCurrentDirectoryW(need, wide);
            if (got > 0 && got < need)
                cwd = fds_internal_utf16_to_utf8(wide);
        }
        FDS_FREE(wide);
#else
        for (usize cap = 256; cap <= 1024 * 1024 && !cwd; cap *= 2)
        {
            char *buf = (char *)FDS_MALLOC(cap);
            if (!buf)
                return 1;
            if (getcwd(buf, cap))
                cwd = buf;
            else
            {
                FDS_FREE(buf);
                if (errno != ERANGE)
                    return 1;
            }
        }
#endif

        if (!cwd)
            return 1;
        FdsPathError err = fds_path_parse(out, cwd, FDS_PATH_NATIVE);
        FDS_FREE(cwd);
        return err == FDS_PATH_OK ? 0 : 1;
    }

    bool fds_path_make_absolute(FdsPath *p)
    {
        if (!p)
            return false;
        if (fds_path_is_absolute(p, FDS_PATH_NATIVE))
            return true;

        FdsPath cwd;
        if (fds_path_cwd(&cwd) != 0)
            return false;

        // "C:name" only makes sense relative to the current directory of drive C.
        if (p->kind == FDS_PATH_DRIVE_RELATIVE && p->drive != cwd.drive)
        {
            fds_path_free(&cwd);
            return false;
        }

        // "\name" (rooted) keeps only the drive / share of the current directory.
        usize keep = p->kind == FDS_PATH_ROOTED ? fds_path_root_parts(&cwd)
                                                : cwd.parts.size;

        FdsPath out;
        memset(&out, 0, sizeof(out));
        out.kind = cwd.kind;
        out.drive = cwd.drive;

        bool ok = true;
        for (usize i = 0; ok && i < keep; ++i)
            ok = sa_push(&out.parts, cwd.parts.data[i]);
        for (usize i = 0; ok && i < p->parts.size; ++i)
            ok = sa_push(&out.parts, p->parts.data[i]);

        fds_path_free(&cwd);

        if (!ok)
        {
            fds_path_free(&out);
            return false;
        }
        fds_path_free(p);
        *p = out;
        return true;
    }

    static bool fds_path_from_owned(FdsPath *out, char *str)
    {
        memset(out, 0, sizeof(*out));
        if (!str)
            return false;
        bool ok = fds_path_parse(out, str, FDS_PATH_NATIVE) == FDS_PATH_OK;
        FDS_FREE(str);
        return ok;
    }

    bool fds_path_user_home(FdsPath *out)
    {
        return fds_path_from_owned(out, fds_get_user_home());
    }
    bool fds_path_user_config_dir(FdsPath *out)
    {
        return fds_path_from_owned(out, fds_get_user_config_dir());
    }
    bool fds_path_user_cache_dir(FdsPath *out)
    {
        return fds_path_from_owned(out, fds_get_user_cache_dir());
    }
    bool fds_path_temp_dir(FdsPath *out)
    {
        return fds_path_from_owned(out, fds_get_temp_dir());
    }

// Formats `p` for this platform as `s`, evaluates `call`, frees `s`.
#define FDS_PATH_WRAP(ret_type, name, fail, call)      \
    ret_type name(const FdsPath *p)                    \
    {                                                  \
        char *s = fds_path_format(p, FDS_PATH_NATIVE); \
        if (!s)                                        \
            return (fail);                             \
        ret_type r = (call);                           \
        FDS_FREE(s);                                   \
        return r;                                      \
    }

    FDS_PATH_WRAP(s32, fds_path_file_exists, 1, fds_file_exists(s))
    FDS_PATH_WRAP(s32, fds_path_dir_exists, 1, fds_dir_exists(s))
    FDS_PATH_WRAP(s32, fds_path_dir_create, 1, fds_dir_create(s))
    FDS_PATH_WRAP(s32, fds_path_dir_create_all, 1, fds_dir_create_all(s))
    FDS_PATH_WRAP(s32, fds_path_dir_create_parents, 1, fds_dir_create_parents(s))
    FDS_PATH_WRAP(s32, fds_path_file_delete, 1, fds_file_delete(s))
    FDS_PATH_WRAP(s32, fds_path_dir_delete_force, 1, fds_dir_delete_force(s))
    FDS_PATH_WRAP(time_t, fds_path_mtime, 0, fds_get_file_mtime(s))
    FDS_PATH_WRAP(usize, fds_path_file_size, 0, fds_get_file_size(s))

    s32 fds_path_rename(const FdsPath *from, const FdsPath *to)
    {
        char *a = fds_path_format(from, FDS_PATH_NATIVE);
        char *b = fds_path_format(to, FDS_PATH_NATIVE);
        s32 r = (a && b) ? fds_rename(a, b) : 1;
        FDS_FREE(a);
        FDS_FREE(b);
        return r;
    }

    bool fds_path_read_bytes(const FdsPath *p, void **out_buf, usize *out_size)
    {
        char *s = fds_path_format(p, FDS_PATH_NATIVE);
        if (!s)
            return false;
        bool ok = fds_file_read_bytes(s, out_buf, out_size);
        FDS_FREE(s);
        return ok;
    }

    // FdsPath wrappers End
    // ================================================================================================================

#endif // FDS_IMPL

#ifdef __cplusplus
}
#endif

// #if defined(__GNUC__) || defined(__clang__)
// #pragma GCC diagnostic pop
// #endif

#endif // FDS_H