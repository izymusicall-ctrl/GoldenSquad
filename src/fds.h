#ifndef FDS_H
#define FDS_H
/*//////////////////////////////////////////////////////////////////////////////////////////////////////
//
//                                              FDS
//      Author: temaune(Arti Elorian)
//      This is my library with different useful features made only for my
project.
//
//	Version: 0.3.11
//	Development rules: see FDS_MANIFEST.md.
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
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <float.h>
#include <math.h>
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

/* Initial capacity for FDS-owned per-thread scratch memory. */
#ifndef FDS_INTERNAL_ARENA_INITIAL_CAPACITY
#define FDS_INTERNAL_ARENA_INITIAL_CAPACITY (64 * KB)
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

#define FDS_UNIMPLEMENTED() fds_panic("unimplemented: %s", __func__)
#define FDS_UNREACHABLE() \
    fds_panic("unreachable reached: %s:%d", __FILE__, __LINE__)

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
    usize capacity; \
    fds_allocator *allocator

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

/* Safe for zero-initialized and capacity-zero StringArray values. The array
 * expression is evaluated once, and no pointer arithmetic is performed when
 * data is NULL. __COUNTER__ gives nested/adjacent loops independent locals. */
#define FDS_SA_FOREACH_IMPL(sa, it, n)                                             \
    for (__typeof__(sa) FDS_CAT(_fds_sa_foreach_, n) = (sa);                       \
         FDS_CAT(_fds_sa_foreach_, n) != NULL;                                     \
         FDS_CAT(_fds_sa_foreach_, n) = NULL)                                      \
        for (char **it = FDS_CAT(_fds_sa_foreach_, n)->data;                       \
             it != NULL &&                                                         \
             it < FDS_CAT(_fds_sa_foreach_, n)->data +                             \
                      FDS_CAT(_fds_sa_foreach_, n)->size;                          \
             ++it)
#define SA_FOREACH(sa, it) FDS_SA_FOREACH_IMPL(sa, it, __COUNTER__)

// Macro for logging
#define fds_log(level, ...) \
    fds_log_impl(level, __FILE__, __LINE__, __func__, __VA_ARGS__)

// The logger uses ANSI colors only when the target stream is a terminal.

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
        /* Bound by sa_new()/sa_new_a(); must outlive this container. All strings
         * and the pointer buffer use this allocator. */
        fds_allocator *allocator;
    } StringArray;

    //=======================================================
    //                    String builder
    //=======================================================
    typedef struct
    {
        usize count;
        usize capacity;
        char *items;
        /* Bound by sb_new()/sb_from_cstr()/their _a variants; must outlive SB. */
        fds_allocator *allocator;
    } SB;

    //=======================================================
    //                    String Buffer
    //=======================================================
    typedef struct
    {
        char *data;
        usize count;
        usize capacity; // Total buffer size including the trailing '\0'.
    } StrBuf;

    //=======================================================
    //                     String view
    //=======================================================
    typedef struct
    {
        usize count;
        const char *data;
    } SV;

    //=======================================================
    //                    String Validator
    //=======================================================

    typedef enum
    {
        FDS_STR_ALLOW,
        FDS_STR_DENY
    } FdsStrMode;

    typedef struct
    {
        const char *chars;
        FdsStrMode mode;
    } FdsStrRule;

    typedef enum
    {
        FDS_STR_VALID,
        FDS_STR_INVALID_ARGUMENT,
        FDS_STR_UTF8_NOT_ALLOWED,
        FDS_STR_DISALLOWED_CHAR,
        FDS_STR_TOO_SHORT,
        FDS_STR_TOO_LONG,
        FDS_STR_INVALID_UTF8
    } FdsStrResult;

    enum
    {
        FDS_STR_CHAR_ALLOW = 1 << 0,
        FDS_STR_CHAR_DENY = 1 << 1
    };

    typedef struct
    {
        u8 chars[256];
        usize min_length;
        usize max_length; // 0 = unlimited; lengths are measured in bytes
        bool has_allow;
        bool allow_utf8;
        bool initialized;
    } FdsStrValidator;

    /* Rules are ASCII character sets. DENY takes precedence over ALLOW.
     * If at least one ALLOW rule exists, ASCII characters must match one.
     * Valid UTF-8 bytes are accepted when allow_utf8 is true. */
    bool fds_str_validator_init(FdsStrValidator *validator,
                                const FdsStrRule *rules, usize rules_count,
                                usize min_length, usize max_length,
                                bool allow_utf8);
    FdsStrResult fds_str_validate(const char *str,
                                  const FdsStrValidator *validator);
    const char *fds_str_result_str(FdsStrResult result);

    /* SV_NULL means "no value"; an empty but valid view is created with sv_new().
    Keep this distinct from sv_from_parts(NULL, 0), which normalizes to
    EMPTY_STR. */
    SV sv_null(void);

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

    // A section (for example [Window]). Section and key names are case-sensitive.
    typedef struct
    {
        SV name;
        IniKV *items; // Dynamic array (controlled by macros da_*)
        usize count;
        usize capacity;
    } IniSection;

    // The main structure of an INI config. Parsed views and decoded quoted
    // values are owned by arena; release the whole config with ini_free().
    // Repeated sections are merged; for a repeated key, the last value wins.
    typedef struct
    {
        IniSection *items; // Dynamic array of sections
        usize count;
        usize capacity;
        GrowingArena arena; // Owns parsed text and strings added with ini_set()
    } IniConfig;

    typedef enum
    {
        INI_PARSE_OK = 0,
        INI_PARSE_INVALID_ARGUMENT,
        INI_PARSE_IO_ERROR,
        INI_PARSE_OUT_OF_MEMORY,
        INI_PARSE_EMBEDDED_NUL,
        INI_PARSE_INVALID_SECTION,
        INI_PARSE_INVALID_KEY,
        INI_PARSE_INVALID_VALUE,
        INI_PARSE_UNEXPECTED_TOKEN
    } IniParseStatus;

    typedef struct
    {
        IniParseStatus status;
        usize line;   // 1-based; 0 when no line is available
        usize column; // 1-based; 0 when no column is available
    } IniParseError;

    //=======================================================
    //              FDS folders manipulation struct
    //=======================================================
    typedef struct
    {
        void *internal_handle;
        void *internal_find_data;
        s32 is_first;
    } FdsDirIter;

    // Metadata returned by fds_file_stat(). Timestamps use Unix time;
    // modified_nsec is always in [0, 1,000,000,000).
    typedef struct
    {
        u64 size;
        s64 modified_sec;
        u32 modified_nsec;
        bool is_file;
        bool is_directory;
    } FdsFileInfo;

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
        FLAG_STRING_ARRAY,
        FLAG_INT_LIST,
        FLAG_FLOAT_LIST
    } FlagType;

    typedef enum
    {
        FLAG_PARSE_OK = 0,
        FLAG_PARSE_HELP,
        FLAG_PARSE_ERROR
    } FlagParseStatus;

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


    typedef enum
    {
        FDS_PROC_TASK_INVALID = -1,
        FDS_PROC_TASK_QUEUED = 0,
        FDS_PROC_TASK_RUNNING,
        FDS_PROC_TASK_DONE,
        FDS_PROC_TASK_START_FAILED,
        FDS_PROC_TASK_CANCELLED
    } FdsProcTaskState;

    typedef struct
    {
        char *command_line; /* Owned copy; released when the task starts or is cancelled. */
        FdsProc proc;
        fds_cmd_result result;
        usize stdout_capacity;
        usize stderr_capacity;
        FdsProcTaskState state;
        bool capture_ok;
    } FdsProcTask;

    typedef struct
    {
        FdsProcTask *items;
        usize count;
        usize capacity;
        usize max_parallel;
        usize running_count;
        usize completed_count;
        bool cancelled;
    } FdsProcsPool;

#define FDS_PROCS_POOL_INIT {0}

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

    // READ opens for reading; WRITE opens for writing (truncating unless APPEND).
    // APPEND can be used on its own. READ|WRITE opens for update; adding CREATE
    // selects a truncating update open (w+b). Zero flags default to read-only.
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

    //=======================================================
    //                      Lock File
    //=======================================================
    typedef enum
    {
        FDS_LOCK_OK = 0,
        FDS_LOCK_BUSY = 1,
        FDS_LOCK_ERROR = -1
    } FdsLockResult;

    // Initialize with zero: FdsLockFile lock = zero. Do not copy an open lock.
    typedef struct
    {
#ifdef _WIN32
        void *handle;
        /* LockFileEx and UnlockFileEx must use the same OVERLAPPED state. */
        u64 overlapped_storage[4];
#else
        s32 fd;
#endif
        bool is_open;
        bool locked;
    } FdsLockFile;

#define FDS_LOCK_FILE_INIT {0}

    // The lock file is persistent and is never unlinked by unlock.
    FdsLockResult fds_lock_file_try_lock(FdsLockFile *lock, const char *path);
    bool fds_lock_file_lock(FdsLockFile *lock, const char *path);
    bool fds_lock_file_unlock(FdsLockFile *lock);
    bool fds_lock_file_is_locked(const FdsLockFile *lock);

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

    // Logging functions
    // ================================================================================================================
    const char *fds_shift_args(s32 *argc, char ***argv);
    void fds_log_impl(fds_log_level level, const char *file, s32 line,
                      const char *func, const char *fmt, ...);
    void fds_log_set_level(fds_log_level level);
    bool fds_log_set_file(const char *path);

    // Panic handling. The handler receives a transient formatted message.
    // Returning from the handler does not resume execution: fds_panic aborts.
    // Tests may escape deliberately (e.g. longjmp); production handlers should
    // save diagnostics/show UI and return so the process terminates.
    typedef void (*FdsPanicHandler)(const char *message, void *user_data);
    void fds_panic_set_handler(FdsPanicHandler handler, void *user_data);
    void fds_panic_reset_handler(void);
    void fds_panic(const char *fmt, ...) FDS_PRINTF_FMT(1, 2)
#if defined(__GNUC__) || defined(__clang__)
        __attribute__((noreturn));
#else
        ;
#endif

    // Logging functions End
    // ================================================================================================================

    // Console utility functions Start
    // ================================================================================================================

    void fds_cli_init(s32 *argc, char ***argv);
#ifdef _WIN32
    /* Returned buffers are owned by the current thread's internal scratch arena.
     * They are valid only during the enclosing FDS operation and must not be freed. */
    char *fds_internal_utf16_to_utf8(const wchar_t *utf16_str);
    wchar_t *fds_internal_utf8_to_utf16(const char *utf8_str);
#endif
    usize utf8_strlen(const char *s);

    // Console utility functions End
    // ================================================================================================================

    // Flag parser fuctions Start
    // ================================================================================================================

    FlagSet *flagset_new(void);
    void flagset_free(FlagSet *fs);
    void flagset_var(FlagSet *fs, FlagType type, void *ptr, const char *name,
                     const char *defval, const char *usage);
    void flagset_required(FlagSet *fs); // marks the last added checkbox as required

    FlagParseStatus flagset_parse_ex(FlagSet *fs, s32 argc, char **argv);
    FlagParseStatus flagset_parse_sa(FlagSet *fs, const StringArray *args);
    void flagset_parse(FlagSet *fs, s32 argc, char **argv);
    usize flagset_narg(FlagSet *fs);
    SV flagset_arg(FlagSet *fs, usize i);
    void flagset_usage(FlagSet *fs);
    Flag *find_flag(FlagSet *fs, SV name);
    bool validate_flag_value(const Flag *f, SV val);
    bool set_flag_value(Flag *f, SV val);

    /* Inline utilities below use the FDS formatter itself. */
    s32 fds_snprintf(char *buf, usize size, const char *fmt, ...);

    void flagset_bool(FlagSet *fs, bool *ptr, const char *name,
                                    bool defval, const char *usage);
    void flagset_string(FlagSet *fs, char **ptr, const char *name,
                                      const char *defval, const char *usage);
    void flagset_int(FlagSet *fs, s32 *ptr, const char *name,
                                   s32 defval, const char *usage);
    void flagset_float(FlagSet *fs, f32 *ptr, const char *name,
                                     f32 defval, const char *usage);
    void flagset_string_list(FlagSet *fs, da_SV *list,
                                           const char *name, const char *usage);
    void flagset_string_array(FlagSet *fs, StringArray *list,
                                            const char *name, const char *usage);
    void flagset_int_list(FlagSet *fs, da_int *list, const char *name,
                                        const char *usage);

    void flagset_float_list(FlagSet *fs, da_float *list, const char *name,
                                          const char *usage);

    // Flag parser fuctions End
    // ================================================================================================================

    // String Array fuctions
    // Start================================================================================================================

    // A function that accepts strings via a variable list,
    // NULL terminated.
    bool sa_init_from_strings(StringArray *sa, const char *first, ...);

    // Returned strings are FDS allocations; release them with fds_free().
    char *fds_strdup(const char *s);
    char *fds_strdup_a(fds_allocator *alloc, const char *s);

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
    // Returns a new FDS allocation (release via fds_free()).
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

    bool sa_pushf(StringArray *sa, const char *fmt, ...);
    
    bool sa_push_sv(StringArray *sa, SV sv);
    
    // Just print the array, each line on a new line (or with a prefix).
    void sa_print(const StringArray *sa); // uses printf for each line
    void sa_fprint(FILE *stream, const StringArray *sa);

    // --- Lifecycle ---
    /* Initialize a fresh or zero-initialized array. Call sa_free() before reusing
     * an already initialized array; sa_free() is safe on a zero-initialized value.
     * The selected allocator must outlive the StringArray. */
    bool sa_new(StringArray *sa, usize initial_cap);
    bool sa_new_a(StringArray *sa, usize initial_cap, fds_allocator *alloc);
    void sa_free(StringArray *sa);

    // --- Adding / removing ---
    bool sa_push(StringArray *sa, const char *str); // copies the string
    bool sa_push_many_impl(StringArray *sa, const char *first, ...);
    char *sa_pop(StringArray *sa); // caller must release with fds_free()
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
    // Returned buffers are FDS allocations; release them with fds_free().
    bool fds_file_read_bytes(const char *filepath, void **out_buf, usize *out_size);

    bool fds_file_write_bytes(const char *filepath, const void *buf, usize size);

    bool fds_file_append_bytes(const char *filepath, const void *buf, usize size);

    // Returns a NUL-terminated FDS allocation; release it with fds_free().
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
    
    // String buffer functions
    // Start================================================================================================================
    
    #define STRBUF_ARRAY(arr) strbuf_init((arr), sizeof(arr))

    // Lifecycle & inspection
    StrBuf strbuf_init(char *buf, usize capacity);
    bool strbuf_is_valid(const StrBuf *sb);
    usize strbuf_remaining(const StrBuf *sb);
    SV strbuf_to_sv(const StrBuf *sb);
    const char *strbuf_cstr(const StrBuf *sb);

    // Writing & replacing (return false if invalid or truncated)
    bool strbuf_set_n(StrBuf *sb, const char *str, usize len);
    bool strbuf_set(StrBuf *sb, const char *cstr);
    bool strbuf_set_sv(StrBuf *sb, SV sv);
    bool strbuf_set_sb(StrBuf *sb, const SB *src);
    bool strbuf_append_n(StrBuf *sb, const char *str, usize len);
    bool strbuf_append(StrBuf *sb, const char *cstr);
    bool strbuf_append_sv(StrBuf *sb, SV sv);
    bool strbuf_append_sb(StrBuf *sb, const SB *src);
    bool strbuf_append_char(StrBuf *sb, char c);
    bool strbuf_appendf(StrBuf *sb, const char *fmt, ...) FDS_PRINTF_FMT(2, 3);

    // Comparison
    bool strbuf_eq(const StrBuf *a, const StrBuf *b);
    bool strbuf_eq_cstr(const StrBuf *sb, const char *cstr);
    bool strbuf_eq_sv(const StrBuf *sb, SV sv);
    bool strbuf_eq_sb(const StrBuf *sb, const SB *other);
    bool strbuf_starts_with(const StrBuf *sb, SV prefix);
    bool strbuf_ends_with(const StrBuf *sb, SV suffix);

    // Clearing, truncating & trimming
    void strbuf_clear(StrBuf *sb);
    void strbuf_truncate(StrBuf *sb, usize new_len);
    void strbuf_remove_prefix(StrBuf *sb, usize n);
    void strbuf_remove_suffix(StrBuf *sb, usize n);
    void strbuf_trim_left(StrBuf *sb);
    void strbuf_trim_right(StrBuf *sb);
    void strbuf_trim(StrBuf *sb);
    
    // String buffer functions
    // End================================================================================================================
    
    
    // String builder fuctions
    // Start================================================================================================================

    // Create SB from a regular string. The allocator must outlive the SB.
    SB sb_from_cstr(const char *str);
    SB sb_from_cstr_a(const char *str, fds_allocator *alloc);

    // Create an empty SB
    SB sb_new(void);
    SB sb_new_a(fds_allocator *alloc);

    // Attach sv to sb
    void sb_append_sv(SB *sb, SV sv);

    // Release SB
    void sb_free(SB *sb);

    //
    bool sb_eq(const SB *a, const SB *b);
    // Append a normal line
    void sb_append(SB *sb, const char *str);

    // Append a string of a specified length
    void sb_append_n(SB *sb, const char *str, usize len);

    // Allocate the specified amount of memory for sb if less than already allocated
    // will cause an error
    void sb_reserve(SB *sb, usize capacity);

    // Allocate additional memory
    void sb_reserve_extra(SB *sb, usize extra);

    // Copies SB into the temp arena without modifying SB.
    char *sb_to_temp_cstr(const SB *sb);

    // Allocates a new NUL-terminated copy via fds_alloc; release with fds_free().
    char *sb_to_cstr_alloc(const SB *sb);

    // Returns a pointer to an ordinary string with SB
    char *sb_to_cstr(SB *sb);
    // Add '\0' at the end
    void sb_append_null(SB *sb);

    // Appends one character
    void sb_append_char(SB *sb, char c);
    // Appends a quoted JSON string, escaping quotes, backslashes and controls.
    // UTF-8 bytes above 0x1F are preserved as-is.
    void sb_append_json_string(SB *sb, SV value);
    // Creates a full copy of SB
    SB sb_clone(const SB *sb);

    // Appends a string with formatting
    void sb_appendf(SB *sb, const char *fmt, ...);
    // String builder fuctions End
    // ================================================================================================================

    // Calendar date/time utilities
    // ================================================================================================================

    /* FdsTime описує wall-clock дату/час; Unix-конверсії трактують його як UTC.
     * Функції з готовим FdsTime* вимагають валідне значення, якщо не зазначено інше.
     * Модуль не виділяє пам'ять. */
    /* Межі підтримуваного діапазону. */
#define FDS_TIME_MIN_YEAR  1
#define FDS_TIME_MAX_YEAR  9999
#define FDS_TIME_UNIX_MIN  (-62135596800LL)  /* 0001-01-01 00:00:00 UTC */
#define FDS_TIME_UNIX_MAX  (253402300799LL)  /* 9999-12-31 23:59:59 UTC */

    /* Достатній розмір буфера для будь-якого fds_time_format*. */
#define FDS_TIME_BUF_SIZE  40

    /* Дата й час без прив'язки до поясу (wall-clock). */
    typedef struct {
        int year;    /* 1..9999 */
        int month;   /* 1..12 */
        int day;     /* 1..31 */
        int hour;    /* 0..23 */
        int minute;  /* 0..59 */
        int second;  /* 0..59 */
    } FdsTime;



    /* ========================================================================
     *  Високосні роки та валідація
     * ====================================================================== */

    bool fds_time_is_leap(int y);

    /* Днів у місяці (m = 1..12); для некоректного місяця повертає 0. */
    int fds_time_days_in_month(int y, int m);

    int fds_time_days_in_year(int y);

    bool fds_time_is_valid(const FdsTime *t);

    int fds_time_day_of_year(const FdsTime *t);

    /* Створити з компонентів. false, якщо дата некоректна (out не змінюється). */
    bool fds_time_make(FdsTime *out, int y, int mo, int d,
                                     int h, int mi, int s);

    /* ========================================================================
     *  Календарна математика та Unix time (UTC)
     * ====================================================================== */

    /* Дні від 1970-01-01 (алгоритм H. Hinnant). */
    int64_t fds_time_days_from_civil(int y, int m, int d);

    void fds_time_civil_from_days(int64_t z, int *y, int *m, int *d);

    /* FdsTime (трактується як UTC) -> Unix time. Вимагає валідний ненульовий t. */
    int64_t fds_time_to_unix(const FdsTime *t);

    /* Unix time -> FdsTime (UTC).
     * Значення поза [FDS_TIME_UNIX_MIN, FDS_TIME_UNIX_MAX] обрізаються до меж. */
    FdsTime fds_time_from_unix(int64_t ts);

    int64_t fds_time_now_unix(void);
    FdsTime fds_time_now_utc(void);

    /* День тижня: 0 = неділя ... 6 = субота; -1 для невалідної дати. */
    int fds_time_weekday(const FdsTime *t);

    /* ========================================================================
     *  Порівняння, різниця, додавання
     * ====================================================================== */

    /* -1 / 0 / 1 для a < b / a == b / a > b. Обидва вказівники мають бути
     * ненульовими, а значення — валідними та в одному часовому поясі. */
    int fds_time_compare(const FdsTime *a, const FdsTime *b);

    /* a - b у секундах. Обидва вказівники мають бути ненульовими й валідними. */
    int64_t fds_time_diff_seconds(const FdsTime *a, const FdsTime *b);

    /* a - b у ПОВНИХ добах (відкидається дробова частина, до нуля).
     * 10.11 01:00 - 09.11 23:00 = 0 днів. */
    int64_t fds_time_diff_days(const FdsTime *a, const FdsTime *b);

    /* a - b у календарних днях, час доби ігнорується.
     * 10.11 01:00 - 09.11 23:00 = 1 день. */
    int64_t fds_time_diff_calendar_days(const FdsTime *a, const FdsTime *b);

    /* Додавання інтервалів вимагає валідний ненульовий t; результат обмежується
     * підтримуваним діапазоном років 0001..9999. */
    FdsTime fds_time_add_seconds(const FdsTime *t, int64_t sec);

    FdsTime fds_time_add_days(const FdsTime *t, int64_t days);

    /* Додати місяці (можна від'ємні). Якщо дня в новому місяці немає —
     * береться останній день (31.01 + 1 міс = 28/29.02). Час доби зберігається.
     * Результат обрізається до років 0001..9999. */
    FdsTime fds_time_add_months(const FdsTime *t, int64_t months);

    /* 29.02.2024 + 1 рік = 28.02.2025. */
    FdsTime fds_time_add_years(const FdsTime *t, int64_t years);

    /* ========================================================================
     *  Часові пояси та літній час (DST)
     *
     *  Вбудовані правила (без tzdb):
     *   - FDS_DST_EU: остання неділя березня 01:00 UTC -> остання неділя жовтня 01:00 UTC
     *   - FDS_DST_US: 2-га неділя березня 02:00 -> 1-ша неділя листопада 02:00 (локально)
     *  Це поточні правила (EU з 1996, US з 2007); для старіших дат вони
     *  можуть не збігатися з історією. Південна півкуля не підтримується.
     * ====================================================================== */

    typedef enum { FDS_DST_NONE = 0, FDS_DST_EU, FDS_DST_US } FdsDstRule;

    typedef struct {
        const char *name;
        int std_offset_min;   /* зсув зимового часу від UTC, хвилини */
        FdsDstRule dst;
    } FdsZone;

    bool fds_time_zone_is_valid(const FdsZone *z);

    static const FdsZone FDS_ZONE_UTC      = { "UTC",                 0,    FDS_DST_NONE };
    static const FdsZone FDS_ZONE_KYIV     = { "Europe/Kyiv",         120,  FDS_DST_EU   };
    static const FdsZone FDS_ZONE_WARSAW   = { "Europe/Warsaw",       60,   FDS_DST_EU   };
    static const FdsZone FDS_ZONE_BERLIN   = { "Europe/Berlin",       60,   FDS_DST_EU   };
    static const FdsZone FDS_ZONE_PARIS    = { "Europe/Paris",        60,   FDS_DST_EU   };
    static const FdsZone FDS_ZONE_LONDON   = { "Europe/London",       0,    FDS_DST_EU   };
    static const FdsZone FDS_ZONE_NEW_YORK = { "America/New_York",    -300, FDS_DST_US   };
    static const FdsZone FDS_ZONE_CHICAGO  = { "America/Chicago",     -360, FDS_DST_US   };
    static const FdsZone FDS_ZONE_LA       = { "America/Los_Angeles", -480, FDS_DST_US   };
    static const FdsZone FDS_ZONE_TOKYO    = { "Asia/Tokyo",          540,  FDS_DST_NONE };

    /* Зона з фіксованим зсувом без DST (напр. 330 для +05:30).
     * Допустимий зсув: від -14:00 до +14:00; перевірити через
     * fds_time_zone_is_valid(), якщо значення прийшло з користувацького вводу. */
    FdsZone fds_time_zone_fixed(int offset_min);

    /* Пошук у невеликому вбудованому списку назв; це не повна реалізація IANA tzdb. */
    const FdsZone *fds_time_zone_find(const char *name);

    /* n-й (1..4) або останній (n = -1) день тижня wd (0 = нд) у місяці -> число. */
    int fds_time_nth_weekday(int y, int m, int wd, int n);

    /* Межі літнього часу в UTC для року. false, якщо зона без DST. */
    bool fds_time_zone_dst_range(const FdsZone *z, int year,
                                               int64_t *start, int64_t *end);

    /* Чи діє літній час у зоні в момент UTC ts. */
    bool fds_time_zone_is_dst(const FdsZone *z, int64_t ts);

    /* Поточний зсув від UTC (з урахуванням DST), хвилини. */
    int fds_time_zone_offset_min(const FdsZone *z, int64_t ts);

    /* UTC Unix time -> локальний час у зоні. */
    FdsTime fds_time_utc_to_local(int64_t ts, const FdsZone *z);

    /* Поточний локальний час у зоні. Не плутати з монотонним fds_time_now(). */
    FdsTime fds_time_now_in_zone(const FdsZone *z);

    typedef enum {
        FDS_LOCAL_OK        = 0,   /* час однозначний */
        FDS_LOCAL_AMBIGUOUS = 1,   /* година повторюється (перехід на зимовий); обрано перше входження (літнє) */
        FDS_LOCAL_GAP       = -1,  /* такого часу немає (перехід на літній); результат зсунуто вперед */
        FDS_LOCAL_INVALID   = -2   /* некоректна дата, зона або вихідний параметр */
    } FdsLocalResult;

    /* Локальний час у зоні -> UTC Unix time. */
    FdsLocalResult fds_time_local_to_utc(const FdsTime *t,
                                                       const FdsZone *z,
                                                       int64_t *out);

    /* Часовий пояс системи (з ОС): зсув у хвилинах і ознака DST для моменту ts.
     * false при помилці (ts поза діапазоном time_t, збій localtime).
     * На платформах без localtime_r/localtime_s fallback через localtime може
     * використовувати спільний внутрішній буфер і бути непотокобезпечним. */
    bool fds_time_system_offset_min(int64_t ts, int *offset_min,
                                                  bool *is_dst);

    /* ========================================================================
     *  Парсинг
     *
     *  Формати:
     *    "10.11.2027"                    — тільки дата (00:00:00)
     *    "11.02.2025 22:09"              — дата + час (секунди необов'язкові)
     *    "11.02.2025, 22:09:30"          — також через кому
     *    "2025-02-11T22:09:30"           — ISO ("T" або пробіл)
     *    "11.02.2025 22:09 +02:00"       — зі зсувом (+HH:MM, +HHMM, Z)
     *  Роздільники дати: '.', '-', '/'. Рік у форматі Д.М.Р — рівно 4 цифри.
     *  Пробіли на початку й в кінці ігноруються.
     * ====================================================================== */





    /* Розширений розбір: повертає час «як написано» + зсув, якщо він був.
     * has_offset / offset_min можуть бути NULL. */
    bool fds_time_parse_ex(const char *str, FdsTime *out,
                                         bool *has_offset, int *offset_min);

    /* Простий розбір. Якщо в рядку був зсув (+02:00 / Z), результат
     * переводиться в UTC; інакше повертається час як написано. */
    bool fds_time_parse(const char *str, FdsTime *out);

    /* ========================================================================
     *  Форматування (повертають як snprintf: кількість символів без '\0'
     *  або від'ємне значення при помилці; буфер FDS_TIME_BUF_SIZE достатній)
     * ====================================================================== */

    /* "DD.MM.YYYY HH:MM:SS" */
    int fds_time_format(char *buf, size_t size, const FdsTime *t);

    /* "DD.MM.YYYY" */
    int fds_time_format_date(char *buf, size_t size, const FdsTime *t);

    /* ISO 8601: "2025-02-11T22:09:00+02:00". t має бути локальним wall-clock
     * значенням для переданого offset_min; функція сама час не конвертує. */
    int fds_time_format_iso(char *buf, size_t size, const FdsTime *t,
                                          int offset_min);

    // Monotonic timer utilities (independent from calendar time).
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

    /* Copies at most buf_size - 1 bytes and NUL-terminates the destination.
     * A NULL destination or zero-sized buffer is a no-op. */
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
    SB sv_to_sb_a(SV sv, fds_allocator *alloc);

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
    // Resets offsets but retains blocks; subsequent allocations reuse capacity.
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
    s32 fds_file_read_to_growing_arena(const char *filepath, GrowingArena *arena,
                                       SV *out_sv);

    s32 fds_file_read_to_sb(const char *filepath, SB *out_sb);
    s32 fds_file_write_sv(const char *filepath, SV content);
    s32 fds_file_append_sv(const char *filepath, SV content);
    s32 fds_file_append_sb(const char *filepath, const SB *sb);
    s32 fds_file_write_sb(const char *filepath, const SB *sb);
    /*
     * Extract the final extension from a path-like SV.
     * Returns 0 on success, 1 for invalid arguments or embedded NUL bytes.
     * `out_ext` is a non-owning view into `filepath` and includes the leading
     * dot (for example, ".txt"). A file with no extension succeeds with an
     * empty SV. A leading dot alone (".profile") is not an extension; in
     * "archive.tar.gz", the extension is ".gz". The special basename
     * components "." and ".." have no extension. Both slash styles delimit
     * path components on every platform.
     * On failure, `out_ext` is left unchanged.
     */
    s32 fds_path_extension(SV filepath, SV *out_ext);
    s32 fds_rename(const char *oldpath, const char *newpath);
    s32 fds_file_delete(const char *filepath);
    s32 fds_dir_delete(const char *dirpath);
    // Also clears the read-only attribute on Windows.
    s32 fds_file_delete_force(const char *filepath);
    // Deletes a folder and everything inside it.
    s32 fds_dir_delete_force(const char *dirpath);

    // Returns 0 on success, 1 on error. Follows symbolic links on POSIX.
    s32 fds_file_stat(const char *path, FdsFileInfo *out_info);
    time_t fds_get_file_mtime(const char *path);

    s32 fds_dir_create(const char *dirpath);

    s32 fds_file_exists(const char *filepath);
    s32 fds_dir_exists(const char *dirpath);

    // Close an active iterator before reusing this structure; open resets it.
    s32 fds_dir_iter_open(const char *dirpath, FdsDirIter *iter);
    // out_name is iterator-owned and remains valid only until the next call or close.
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

    // Strict parsing APIs. out_config must be zero-initialized or previously
    // freed. On failure it is reset; error reports the first syntax/I/O error
    // (line and column are 1-based when available). LF, CRLF, CR and UTF-8 BOM
    // are supported. Whole-line ;/# comments and whitespace-prefixed inline
    // comments are supported. Quoted values decode backslash, quote, newline,
    // carriage-return and tab escape sequences.
    bool ini_parse_ex(const char *filepath, IniConfig *out_config,
                      IniParseError *error);
    bool ini_parse_sv_ex(SV content, IniConfig *out_config,
                         IniParseError *error);
    bool ini_parse_sb_ex(const SB *content, IniConfig *out_config,
                         IniParseError *error);
    const char *ini_parse_status_str(IniParseStatus status);

    // Compatibility wrappers: return an empty config if parsing fails.
    IniConfig ini_parse(const char *filepath);
    IniConfig ini_parse_sv(SV content);
    IniConfig ini_parse_sb(const SB *content);

    // Section & key lookup helpers (dotted sections work out of the box)
    bool ini_has_section(const IniConfig *config, const char *section);
    bool ini_has_key(const IniConfig *config, const char *section, const char *key);
    // Collects exact section and all "<prefix>.*" descendants into out_sections.
    // Does not match partial names like "windows" for prefix "window".
    bool ini_get_sections_prefix(const IniConfig *config, const char *prefix,
                                 da_SV *out_sections);
    // Collects direct child section names under prefix (e.g. "size" for "window.size").
    // If prefix is NULL or "", collects top-level sections without '.'.
    bool ini_get_child_sections(const IniConfig *config, const char *prefix,
                                da_SV *out_children);

    // Strict typed scalar getters (return false on missing key or parse error)
    bool ini_get_int_ex(const IniConfig *config, const char *section,
                        const char *key, s32 *out_value);
    bool ini_get_float_ex(const IniConfig *config, const char *section,
                          const char *key, f32 *out_value);
    bool ini_get_bool_ex(const IniConfig *config, const char *section,
                         const char *key, bool *out_value);

    // Array helpers for values like [1280, 720] or ["ui", "icons"]
    bool ini_get_sa(const IniConfig *config, const char *section,
                    const char *key, StringArray *out_values);
    bool ini_get_int_list(const IniConfig *config, const char *section,
                          const char *key, da_int *out_values);
    bool ini_get_float_list(const IniConfig *config, const char *section,
                            const char *key, da_float *out_values);

    bool ini_set_sa(IniConfig *config, const char *section,
                    const char *key, const StringArray *values);
    bool ini_set_int_list(IniConfig *config, const char *section,
                          const char *key, const s32 *values, usize count);
    bool ini_set_float_list(IniConfig *config, const char *section,
                            const char *key, const f32 *values, usize count);

    // INI fuctions End
    // ================================================================================================================

    // Procs fuctions Start
    // ================================================================================================================

    // Run process and gets everything what proccess put into stdout
    s32 fds_cmd_run_Simp(const char *cmd_utf8, char **out_output);

    // Run process and gets pointer to stdout stdin stderr file descryptors
    fds_cmd_result fds_cmd_run_ext(const char *cmd_utf8);

    // Runs an argument array without consuming or modifying it.
    bool fds_run_cmd(const FdsCmd *cmd, fds_cmd_result *out);

    void fds_cmd_result_free(fds_cmd_result *res);

    bool fds_append_pipe_data(char **buffer, usize *len, usize *cap,
                              const char *chunk, usize chunk_size);

    // Returns a platform-specific command line for FDS process APIs; release with fds_free().
    char *fds_cmd_render(const FdsCmd *cmd);

    fds_cmd_result fds_cmd_run_sa(const FdsCmd *cmd);

    bool fds_cmd_run_detached(const char *cmd_utf8);

    // Checks whether an executable exists without running it.
    // Searches PATH (using FDS_PATH_LIST_SEP and PATHEXT on Windows).
    // If `name` contains a path separator, checks that path directly.
    // If `out_path` is non-NULL, it receives the resolved UTF-8 path (release with sb_free).
    bool fds_find_executable(const char *name, SB *out_path);
    bool fds_has_executable(const char *name);

    // Async / non-blocking process API (FdsProc)
    FdsProc fds_proc_start_ex(const char *cmd_utf8, FdsProcIOMode io_mode);
    FdsProc fds_proc_start_sa_ex(const FdsCmd *cmd, FdsProcIOMode io_mode);
    FdsProc fds_proc_start(const char *cmd_utf8);
    FdsProc fds_proc_start_sa(const FdsCmd *cmd);
    bool fds_proc_is_running(FdsProc *proc);
    isize fds_proc_read_stdout(FdsProc *proc, void *buf, usize size);
    isize fds_proc_read_stderr(FdsProc *proc, void *buf, usize size);
    bool fds_proc_read_available(FdsProc *proc, SB *out_stdout, SB *out_stderr);
    isize fds_proc_write(FdsProc *proc, const void *data, usize size);
    bool fds_proc_write_str(FdsProc *proc, const char *str);
    void fds_proc_close_stdin(FdsProc *proc);
    // Waits for exit only; in FDS_PROC_PIPE mode the caller must keep draining
    // stdout/stderr concurrently or the child can block when a pipe fills.
    s32 fds_proc_wait(FdsProc *proc);
    // Closes stdin (sends EOF), drains stdout/stderr, and waits without pipe deadlock.
    fds_cmd_result fds_proc_wait_result(FdsProc *proc);
    bool fds_proc_kill(FdsProc *proc);
    // Release pipe/process handles. The child is not implicitly terminated or
    // detached: wait for it (or kill it and then wait) before closing the FdsProc.
    void fds_proc_close(FdsProc *proc);

    // Batch / parallel processes API (FdsProcs)
    bool fds_procs_start_ex(FdsProcs *procs, const char *cmd_utf8,
                            FdsProcIOMode io_mode);
    bool fds_procs_start_sa_ex(FdsProcs *procs, const FdsCmd *cmd,
                               FdsProcIOMode io_mode);
    bool fds_procs_start(FdsProcs *procs, const char *cmd_utf8);
    bool fds_procs_start_sa(FdsProcs *procs, const FdsCmd *cmd);
    bool fds_procs_push(FdsProcs *procs, FdsProc proc);
    usize fds_procs_active_count(FdsProcs *procs);
    // Closes stdin, drains stdout/stderr concurrently (discarding the data), then waits.
    bool fds_procs_wait(FdsProcs *procs);
    bool fds_procs_wait_results(FdsProcs *procs, fds_cmd_result *out_results);
    // Like fds_proc_wait(), this does not drain output pipes; keep consuming them
    // while waiting, or use fds_procs_wait_results() to capture all output.
    isize fds_procs_wait_any(FdsProcs *procs);
    void fds_procs_kill_all(FdsProcs *procs);
    // Call fds_procs_wait() after kill_all() and before free() to reap children.
    void fds_procs_free(FdsProcs *procs);


    // Queued process pool. All pool operations must be called from one thread.
    // Initialize a fresh/zero-initialized pool. max_parallel == 0 selects the
    // detected CPU count (at least one).
    bool fds_procs_pool_init(FdsProcsPool *pool, usize max_parallel);
    // Commands are copied/rendered on submit; caller retains ownership of cmd.
    bool fds_procs_pool_submit(FdsProcsPool *pool, const char *cmd_utf8);
    bool fds_procs_pool_submit_sa(FdsProcsPool *pool, const FdsCmd *cmd);
    // Starts queued jobs up to max_parallel and drains output from running jobs.
    // Returns the number of tasks that became terminal during this call.
    usize fds_procs_pool_update(FdsProcsPool *pool);
    bool fds_procs_pool_is_done(const FdsProcsPool *pool);
    // Blocks until all jobs are terminal. False means start/capture failure,
    // cancellation, or at least one non-zero process exit code.
    bool fds_procs_pool_wait(FdsProcsPool *pool);
    FdsProcTaskState fds_procs_pool_task_state(const FdsProcsPool *pool,
                                               usize task_index);
    // Borrowed result; valid after the task reaches a terminal state.
    const fds_cmd_result *fds_procs_pool_result(const FdsProcsPool *pool,
                                                usize task_index);
    // Kills and reaps running jobs, and marks queued jobs cancelled.
    void fds_procs_pool_cancel(FdsProcsPool *pool);
    // Releases all pool memory. Active jobs are terminated and reaped first.
    void fds_procs_pool_free(FdsProcsPool *pool);

#define fds_procs_foreach(it, procs)                                 \
    for (FdsProc *it = ((procs)->count > 0) ? (procs)->items : NULL; \
         it && it < (procs)->items + (procs)->count; ++it)

#define fds_procs_foreach_running(it, procs) \
    fds_procs_foreach(it, procs) if (fds_proc_is_running(it))

    s32 fds_needs_rebuild(const char *output_path, const char *input_path);

    s32 fds_needs_rebuild_many(const char *output_path, const char *const *inputs,
                               usize input_count);
    // StringView variant; inputs may be NULL only when input_count is zero.
    s32 fds_needs_rebuild_many_sv(SV output_path, const SV *inputs,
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
    
    typedef struct
    {
        u32 state[4];
        u64 byte_count;
        u8 buffer[64];
        usize buffer_len;
        bool initialized;
    } FdsMd5;

    typedef struct
    {
        u8 bytes[16];
    } FdsMd5Digest;

    // SHA-1 is provided for legacy interoperability and stable identifiers.
    // It is not collision-resistant enough for security-sensitive use.
    typedef struct
    {
        u32 state[5];
        u64 byte_count;
        u8 buffer[64];
        usize buffer_len;
        bool initialized;
    } FdsSha1;

    typedef struct
    {
        u8 bytes[20];
    } FdsSha1Digest;

    bool fds_md5_init(FdsMd5 *ctx);
    bool fds_md5_update(FdsMd5 *ctx, const void *data, usize size);
    bool fds_md5_finish(const FdsMd5 *ctx, u8 out_digest[16]);
    bool fds_md5_compute(const void *data, usize size, u8 out_digest[16]);
    bool fds_md5_to_hex(const u8 digest[16], char out_hex[33]);

    FdsMd5Digest fds_hash_md5_data(const void *data, usize size);
    FdsMd5Digest fds_hash_md5_sv(SV sv);
    FdsMd5Digest fds_hash_md5_cstr(const char *str);
    bool fds_md5_digest_eq(FdsMd5Digest a, FdsMd5Digest b);

    bool fds_sha1_init(FdsSha1 *ctx);
    bool fds_sha1_update(FdsSha1 *ctx, const void *data, usize size);
    bool fds_sha1_finish(const FdsSha1 *ctx, u8 out_digest[20]);
    bool fds_sha1_compute(const void *data, usize size, u8 out_digest[20]);
    bool fds_sha1_to_hex(const u8 digest[20], char out_hex[41]);

    FdsSha1Digest fds_hash_sha1_data(const void *data, usize size);
    FdsSha1Digest fds_hash_sha1_sv(SV sv);
    FdsSha1Digest fds_hash_sha1_cstr(const char *str);
    bool fds_sha1_digest_eq(FdsSha1Digest a, FdsSha1Digest b);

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
    //                       Checksum
    //=======================================================
    // CRC-32, CRC-32C and Adler-32. These detect accidental corruption; they
    // are not cryptographic hashes and must not be used for authentication.

    typedef enum
    {
        FDS_CHECKSUM_CRC32 = 0,
        FDS_CHECKSUM_CRC32C,
        FDS_CHECKSUM_ADLER32
    } FdsChecksumAlgorithm;

    typedef struct
    {
        FdsChecksumAlgorithm algorithm;
        u32 state;
        bool initialized;
    } FdsChecksum;

    bool fds_checksum_init(FdsChecksum *checksum,
                           FdsChecksumAlgorithm algorithm);
    bool fds_checksum_update(FdsChecksum *checksum,
                             const void *data, usize size);
    bool fds_checksum_finish(const FdsChecksum *checksum,
                             u32 *out_result);
    bool fds_checksum_compute(FdsChecksumAlgorithm algorithm,
                              const void *data, usize size,
                              u32 *out_result);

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
    s32 fds_path_stat(const FdsPath *p, FdsFileInfo *out_info);
    usize fds_path_file_size(const FdsPath *p);
    bool fds_path_read_bytes(const FdsPath *p, void **out_buf, usize *out_size);

    // Procs fuctions End
    // ================================================================================================================


    //=======================================================
    //                 Custom & Extended Formatter
    //=======================================================
    // Supports common printf-style conversions (%d, %s, %.2f, %*.*s, %n, etc.)
    // and FDS extensions. Formatting is implemented internally; floating-point
    // output prioritizes speed and deterministic useful precision over exact
    // bit-for-bit compatibility with every C runtime rounding edge case.
    //   - Binary integers: %b / %B (with # for 0b/0B)
    //   - Custom registered printers: %{name}, %{name:opts}, {name}, {name:opts},
    //     or single-char %<c>
    //   - Alternative typed syntax: {d}, {s:>10}, {f:.2}, {b:08}, {sv}, {sb},
    //     {bool}, {time:iso}, {{ / }}
    //   - C11 _Generic auto-typed syntax via fds_print / fds_println / fds_format /
    //     fds_sb_format: {}, {:08x}, {:.2}, {0}, {1:>10}

    typedef struct
    {
        char align;    /* '<', '>', '^', or 0 */
        char fill;     /* fill character (default ' ') */
        char sign;     /* '+', '-', ' ', or 0 */
        bool alt;      /* '#' */
        bool zero_pad; /* '0' */
        s32 width;     /* -1 if unspecified */
        s32 precision; /* -1 if unspecified */
        char conv;     /* conversion specifier char, or 0 */
        SV opts;       /* raw options slice after ':' (or empty) */
    } FdsFmtSpec;

    typedef void (*FdsFmtFn)(SB *out, const void *arg, const FdsFmtSpec *spec,
                             void *user_data);

    /* Thread-safe custom formatter registration.
     * Single-character names (e.g. "V") can also be invoked as %V if they do not
     * collide with standard printf specifiers. Any name can be invoked as
     * %{name}, %{name:opts}, {name}, or {name:opts}. */
    bool fds_fmt_register(const char *name, FdsFmtFn fn, void *user_data);
    bool fds_fmt_unregister(const char *name);
    void fds_fmt_clear_custom(void);

    /* va_list / variadic formatting API (standard printf + extended + typed {…}) */
    void fds_sb_vappendf(SB *sb, const char *fmt, va_list ap);
    void fds_sb_appendf(SB *sb, const char *fmt, ...);
    s32 fds_vsnprintf(char *buf, usize size, const char *fmt, va_list ap);
    s32 fds_snprintf(char *buf, usize size, const char *fmt, ...);
    char *fds_vsprintf(const char *fmt, va_list ap); /* release with fds_free() */
    char *fds_sprintf(const char *fmt, ...);         /* release with fds_free() */
    char *fds_temp_sprintf(const char *fmt, ...);    /* temp_arena_get() */
    s32 fds_vfprintf(FILE *stream, const char *fmt, va_list ap);
    s32 fds_fprintf(FILE *stream, const char *fmt, ...);
    s32 fds_printf(const char *fmt, ...);

    /* Type-safe argument wrapper for auto-typed {} / {:opts} formatting */
    typedef enum
    {
        FDS_FMT_ARG_NONE = 0,
        FDS_FMT_ARG_BOOL,
        FDS_FMT_ARG_CHAR,
        FDS_FMT_ARG_WCHAR,
        FDS_FMT_ARG_WSTR,
        FDS_FMT_ARG_S64,
        FDS_FMT_ARG_U64,
        FDS_FMT_ARG_F64,
        FDS_FMT_ARG_LD,
        FDS_FMT_ARG_CSTR,
        FDS_FMT_ARG_PTR,
        FDS_FMT_ARG_SV,
        FDS_FMT_ARG_SB,
        FDS_FMT_ARG_TIME,
        FDS_FMT_ARG_PATH,
        FDS_FMT_ARG_CUSTOM
    } FdsFmtArgKind;

    typedef struct
    {
        FdsFmtArgKind kind;
        union
        {
            bool b;
            char c;
            wchar_t wc;
            const wchar_t *ws;
            s64 i;
            u64 u;
            f64 f;
            long double ld;
            const char *s;
            const void *p;
            SV sv;
            const SB *sb;
            FdsTime time;
            FdsPath path;
            struct { const void *ptr; FdsFmtFn fn; void *user_data; } custom;
        } as;
    } FdsFmtArg;

    /* Custom typed values: the pointed-to object must outlive the formatting call. */
    FdsFmtArg fds_fmt_arg_custom(const void *ptr, FdsFmtFn fn,
                                                void *user_data);

    FdsFmtArg fds_fmt_arg_passthrough(FdsFmtArg v);

#define FDS_FMT_CUSTOM_PTR(ptr, fn, user_data) \
    fds_fmt_arg_custom((const void *)(ptr), (fn), (user_data))
/* Use with an lvalue whose lifetime covers the formatting call. */
#define FDS_FMT_CUSTOM_REF(value, fn, user_data) \
    FDS_FMT_CUSTOM_PTR(&(value), (fn), (user_data))
#define FDS_FMT_ENUM(value) fds_fmt_arg_s64((s64)(value))
#define FDS_FMT_WCHAR(value) fds_fmt_arg_wchar((wchar_t)(value))
#define FDS_FMT_DEFINE_CUSTOM_TYPE(Type, name, formatter_fn)                 \
    static FdsFmtArg fds_fmt_arg_##name(const Type *value)             \
    {                                                                         \
        return fds_fmt_arg_custom(value, (formatter_fn), NULL);                \
    }                                                                         \
    typedef int fds_fmt_custom_type_##name##_semicolon

    FdsFmtArg fds_fmt_arg_bool(bool v);
    FdsFmtArg fds_fmt_arg_char(char v);
    FdsFmtArg fds_fmt_arg_wchar(wchar_t v);
    FdsFmtArg fds_fmt_arg_wstr(const wchar_t *v);
    FdsFmtArg fds_fmt_arg_s64(s64 v);
    FdsFmtArg fds_fmt_arg_u64(u64 v);
    FdsFmtArg fds_fmt_arg_f64(f64 v);
    FdsFmtArg fds_fmt_arg_ld(long double v);
    FdsFmtArg fds_fmt_arg_cstr(const char *v);
    FdsFmtArg fds_fmt_arg_ptr(const void *v);
    FdsFmtArg fds_fmt_arg_sv(SV v);
    FdsFmtArg fds_fmt_arg_sb(const SB *v);
    FdsFmtArg fds_fmt_arg_time(FdsTime v);
    FdsFmtArg fds_fmt_arg_path(FdsPath v);

    void fds_sb_format_args(SB *sb, const char *fmt, usize argc,
                            const FdsFmtArg *args);
    char *fds_format_args(const char *fmt, usize argc, const FdsFmtArg *args);
    char *fds_temp_format_args(const char *fmt, usize argc,
                               const FdsFmtArg *args);
    s32 fds_fprint_args(FILE *stream, const char *fmt, usize argc,
                        const FdsFmtArg *args, bool newline);

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define FDS_FMT_ARG(x) _Generic((x),                                          \
    _Bool: fds_fmt_arg_bool,                                                  \
    FdsFmtArg: fds_fmt_arg_passthrough,                                       \
    char: fds_fmt_arg_char,                                                   \
    signed char: fds_fmt_arg_s64,                                             \
    short: fds_fmt_arg_s64,                                                   \
    int: fds_fmt_arg_s64,                                                     \
    long: fds_fmt_arg_s64,                                                    \
    long long: fds_fmt_arg_s64,                                               \
    unsigned char: fds_fmt_arg_u64,                                           \
    unsigned short: fds_fmt_arg_u64,                                          \
    unsigned int: fds_fmt_arg_u64,                                            \
    unsigned long: fds_fmt_arg_u64,                                           \
    unsigned long long: fds_fmt_arg_u64,                                      \
    float: fds_fmt_arg_f64,                                                   \
    double: fds_fmt_arg_f64,                                                  \
    long double: fds_fmt_arg_ld,                                              \
    char *: fds_fmt_arg_cstr,                                                 \
    const char *: fds_fmt_arg_cstr,                                           \
    wchar_t *: fds_fmt_arg_wstr,                                              \
    const wchar_t *: fds_fmt_arg_wstr,                                        \
    void *: fds_fmt_arg_ptr,                                                  \
    const void *: fds_fmt_arg_ptr,                                            \
    SV: fds_fmt_arg_sv,                                                       \
    SB *: fds_fmt_arg_sb,                                                     \
    const SB *: fds_fmt_arg_sb,                                               \
    FdsTime: fds_fmt_arg_time,                                                \
    FdsPath: fds_fmt_arg_path,                                                \
    default: fds_fmt_arg_ptr)(x)

#define FDS_PP_CAT_(a, b) a##b
#define FDS_PP_CAT(a, b) FDS_PP_CAT_(a, b)
#define FDS_PP_NARG_(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12,   \
                     _13, _14, _15, _16, _17, _18, _19, _20, _21, _22, _23,   \
                     _24, _25, _26, _27, _28, _29, _30, _31, _32, _33, N, ...) N
#define FDS_PP_NARG(...)                                                      \
    FDS_PP_NARG_(__VA_ARGS__, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, \
                 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6,  \
                 5, 4, 3, 2, 1, 0)

#define FDS_MAP_0(m, ...)
#define FDS_MAP_1(m, x) m(x)
#define FDS_MAP_2(m, x, ...) m(x), FDS_MAP_1(m, __VA_ARGS__)
#define FDS_MAP_3(m, x, ...) m(x), FDS_MAP_2(m, __VA_ARGS__)
#define FDS_MAP_4(m, x, ...) m(x), FDS_MAP_3(m, __VA_ARGS__)
#define FDS_MAP_5(m, x, ...) m(x), FDS_MAP_4(m, __VA_ARGS__)
#define FDS_MAP_6(m, x, ...) m(x), FDS_MAP_5(m, __VA_ARGS__)
#define FDS_MAP_7(m, x, ...) m(x), FDS_MAP_6(m, __VA_ARGS__)
#define FDS_MAP_8(m, x, ...) m(x), FDS_MAP_7(m, __VA_ARGS__)
#define FDS_MAP_9(m, x, ...) m(x), FDS_MAP_8(m, __VA_ARGS__)
#define FDS_MAP_10(m, x, ...) m(x), FDS_MAP_9(m, __VA_ARGS__)
#define FDS_MAP_11(m, x, ...) m(x), FDS_MAP_10(m, __VA_ARGS__)
#define FDS_MAP_12(m, x, ...) m(x), FDS_MAP_11(m, __VA_ARGS__)
#define FDS_MAP_13(m, x, ...) m(x), FDS_MAP_12(m, __VA_ARGS__)
#define FDS_MAP_14(m, x, ...) m(x), FDS_MAP_13(m, __VA_ARGS__)
#define FDS_MAP_15(m, x, ...) m(x), FDS_MAP_14(m, __VA_ARGS__)
#define FDS_MAP_16(m, x, ...) m(x), FDS_MAP_15(m, __VA_ARGS__)
#define FDS_MAP_17(m, x, ...) m(x), FDS_MAP_16(m, __VA_ARGS__)
#define FDS_MAP_18(m, x, ...) m(x), FDS_MAP_17(m, __VA_ARGS__)
#define FDS_MAP_19(m, x, ...) m(x), FDS_MAP_18(m, __VA_ARGS__)
#define FDS_MAP_20(m, x, ...) m(x), FDS_MAP_19(m, __VA_ARGS__)
#define FDS_MAP_21(m, x, ...) m(x), FDS_MAP_20(m, __VA_ARGS__)
#define FDS_MAP_22(m, x, ...) m(x), FDS_MAP_21(m, __VA_ARGS__)
#define FDS_MAP_23(m, x, ...) m(x), FDS_MAP_22(m, __VA_ARGS__)
#define FDS_MAP_24(m, x, ...) m(x), FDS_MAP_23(m, __VA_ARGS__)
#define FDS_MAP_25(m, x, ...) m(x), FDS_MAP_24(m, __VA_ARGS__)
#define FDS_MAP_26(m, x, ...) m(x), FDS_MAP_25(m, __VA_ARGS__)
#define FDS_MAP_27(m, x, ...) m(x), FDS_MAP_26(m, __VA_ARGS__)
#define FDS_MAP_28(m, x, ...) m(x), FDS_MAP_27(m, __VA_ARGS__)
#define FDS_MAP_29(m, x, ...) m(x), FDS_MAP_28(m, __VA_ARGS__)
#define FDS_MAP_30(m, x, ...) m(x), FDS_MAP_29(m, __VA_ARGS__)
#define FDS_MAP_31(m, x, ...) m(x), FDS_MAP_30(m, __VA_ARGS__)
#define FDS_MAP_32(m, x, ...) m(x), FDS_MAP_31(m, __VA_ARGS__)

#define FDS_FMT_SB_0(sb, fmt) fds_sb_format_args((sb), (fmt), 0, NULL)
#define FDS_FMT_SB_N(N, sb, fmt, ...)                                         \
    fds_sb_format_args(                                                       \
        (sb), (fmt), (N),                                                     \
        ((const FdsFmtArg[]){FDS_PP_CAT(FDS_MAP_, N)(FDS_FMT_ARG, __VA_ARGS__)}))
#define FDS_FMT_SB_SEL(N) FDS_PP_CAT(FDS_FMT_SB_CALL_, N)
#define FDS_FMT_SB_CALL_1(sb, fmt) FDS_FMT_SB_0(sb, fmt)
#define FDS_FMT_SB_CALL_2(sb, fmt, ...) FDS_FMT_SB_N(1, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_3(sb, fmt, ...) FDS_FMT_SB_N(2, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_4(sb, fmt, ...) FDS_FMT_SB_N(3, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_5(sb, fmt, ...) FDS_FMT_SB_N(4, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_6(sb, fmt, ...) FDS_FMT_SB_N(5, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_7(sb, fmt, ...) FDS_FMT_SB_N(6, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_8(sb, fmt, ...) FDS_FMT_SB_N(7, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_9(sb, fmt, ...) FDS_FMT_SB_N(8, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_10(sb, fmt, ...) FDS_FMT_SB_N(9, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_11(sb, fmt, ...) FDS_FMT_SB_N(10, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_12(sb, fmt, ...) FDS_FMT_SB_N(11, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_13(sb, fmt, ...) FDS_FMT_SB_N(12, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_14(sb, fmt, ...) FDS_FMT_SB_N(13, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_15(sb, fmt, ...) FDS_FMT_SB_N(14, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_16(sb, fmt, ...) FDS_FMT_SB_N(15, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_17(sb, fmt, ...) FDS_FMT_SB_N(16, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_18(sb, fmt, ...) FDS_FMT_SB_N(17, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_19(sb, fmt, ...) FDS_FMT_SB_N(18, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_20(sb, fmt, ...) FDS_FMT_SB_N(19, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_21(sb, fmt, ...) FDS_FMT_SB_N(20, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_22(sb, fmt, ...) FDS_FMT_SB_N(21, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_23(sb, fmt, ...) FDS_FMT_SB_N(22, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_24(sb, fmt, ...) FDS_FMT_SB_N(23, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_25(sb, fmt, ...) FDS_FMT_SB_N(24, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_26(sb, fmt, ...) FDS_FMT_SB_N(25, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_27(sb, fmt, ...) FDS_FMT_SB_N(26, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_28(sb, fmt, ...) FDS_FMT_SB_N(27, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_29(sb, fmt, ...) FDS_FMT_SB_N(28, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_30(sb, fmt, ...) FDS_FMT_SB_N(29, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_31(sb, fmt, ...) FDS_FMT_SB_N(30, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_32(sb, fmt, ...) FDS_FMT_SB_N(31, sb, fmt, __VA_ARGS__)
#define FDS_FMT_SB_CALL_33(sb, fmt, ...) FDS_FMT_SB_N(32, sb, fmt, __VA_ARGS__)

#define fds_sb_format(sb, ...)                                                \
    FDS_FMT_SB_SEL(FDS_PP_NARG(__VA_ARGS__))(sb, __VA_ARGS__)

#define FDS_FMT_STR_CALL_0(fn, fmt) fn((fmt), 0, NULL)
#define FDS_FMT_STR_CALL_N(N, fn, fmt, ...)                                   \
    fn((fmt), (N),                                                            \
       ((const FdsFmtArg[]){FDS_PP_CAT(FDS_MAP_, N)(FDS_FMT_ARG, __VA_ARGS__)}))
#define FDS_FMT_STR_CALL_1(fn, fmt) FDS_FMT_STR_CALL_0(fn, fmt)
#define FDS_FMT_STR_CALL_2(fn, fmt, ...) FDS_FMT_STR_CALL_N(1, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_3(fn, fmt, ...) FDS_FMT_STR_CALL_N(2, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_4(fn, fmt, ...) FDS_FMT_STR_CALL_N(3, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_5(fn, fmt, ...) FDS_FMT_STR_CALL_N(4, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_6(fn, fmt, ...) FDS_FMT_STR_CALL_N(5, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_7(fn, fmt, ...) FDS_FMT_STR_CALL_N(6, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_8(fn, fmt, ...) FDS_FMT_STR_CALL_N(7, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_9(fn, fmt, ...) FDS_FMT_STR_CALL_N(8, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_10(fn, fmt, ...) FDS_FMT_STR_CALL_N(9, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_11(fn, fmt, ...) FDS_FMT_STR_CALL_N(10, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_12(fn, fmt, ...) FDS_FMT_STR_CALL_N(11, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_13(fn, fmt, ...) FDS_FMT_STR_CALL_N(12, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_14(fn, fmt, ...) FDS_FMT_STR_CALL_N(13, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_15(fn, fmt, ...) FDS_FMT_STR_CALL_N(14, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_16(fn, fmt, ...) FDS_FMT_STR_CALL_N(15, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_17(fn, fmt, ...) FDS_FMT_STR_CALL_N(16, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_18(fn, fmt, ...) FDS_FMT_STR_CALL_N(17, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_19(fn, fmt, ...) FDS_FMT_STR_CALL_N(18, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_20(fn, fmt, ...) FDS_FMT_STR_CALL_N(19, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_21(fn, fmt, ...) FDS_FMT_STR_CALL_N(20, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_22(fn, fmt, ...) FDS_FMT_STR_CALL_N(21, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_23(fn, fmt, ...) FDS_FMT_STR_CALL_N(22, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_24(fn, fmt, ...) FDS_FMT_STR_CALL_N(23, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_25(fn, fmt, ...) FDS_FMT_STR_CALL_N(24, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_26(fn, fmt, ...) FDS_FMT_STR_CALL_N(25, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_27(fn, fmt, ...) FDS_FMT_STR_CALL_N(26, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_28(fn, fmt, ...) FDS_FMT_STR_CALL_N(27, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_29(fn, fmt, ...) FDS_FMT_STR_CALL_N(28, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_30(fn, fmt, ...) FDS_FMT_STR_CALL_N(29, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_31(fn, fmt, ...) FDS_FMT_STR_CALL_N(30, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_32(fn, fmt, ...) FDS_FMT_STR_CALL_N(31, fn, fmt, __VA_ARGS__)
#define FDS_FMT_STR_CALL_33(fn, fmt, ...) FDS_FMT_STR_CALL_N(32, fn, fmt, __VA_ARGS__)

#define fds_format(...)                                                       \
    FDS_PP_CAT(FDS_FMT_STR_CALL_, FDS_PP_NARG(__VA_ARGS__))(                  \
        fds_format_args, __VA_ARGS__)
#define fds_temp_format(...)                                                  \
    FDS_PP_CAT(FDS_FMT_STR_CALL_, FDS_PP_NARG(__VA_ARGS__))(                  \
        fds_temp_format_args, __VA_ARGS__)

#define FDS_FMT_FP_CALL_0(stream, nl, fmt)                                    \
    fds_fprint_args((stream), (fmt), 0, NULL, (nl))
#define FDS_FMT_FP_CALL_N(N, stream, nl, fmt, ...)                            \
    fds_fprint_args(                                                          \
        (stream), (fmt), (N),                                                 \
        ((const FdsFmtArg[]){FDS_PP_CAT(FDS_MAP_, N)(FDS_FMT_ARG, __VA_ARGS__)}), \
        (nl))
#define FDS_FMT_FP_CALL_1(s, nl, fmt) FDS_FMT_FP_CALL_0(s, nl, fmt)
#define FDS_FMT_FP_CALL_2(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(1, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_3(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(2, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_4(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(3, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_5(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(4, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_6(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(5, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_7(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(6, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_8(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(7, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_9(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(8, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_10(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(9, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_11(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(10, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_12(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(11, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_13(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(12, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_14(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(13, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_15(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(14, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_16(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(15, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_17(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(16, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_18(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(17, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_19(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(18, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_20(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(19, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_21(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(20, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_22(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(21, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_23(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(22, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_24(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(23, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_25(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(24, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_26(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(25, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_27(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(26, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_28(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(27, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_29(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(28, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_30(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(29, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_31(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(30, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_32(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(31, s, nl, fmt, __VA_ARGS__)
#define FDS_FMT_FP_CALL_33(s, nl, fmt, ...) FDS_FMT_FP_CALL_N(32, s, nl, fmt, __VA_ARGS__)

#define fds_fprint(stream, ...)                                               \
    FDS_PP_CAT(FDS_FMT_FP_CALL_, FDS_PP_NARG(__VA_ARGS__))(                   \
        stream, false, __VA_ARGS__)
#define fds_fprintln(stream, ...)                                             \
    FDS_PP_CAT(FDS_FMT_FP_CALL_, FDS_PP_NARG(__VA_ARGS__))(                   \
        stream, true, __VA_ARGS__)
#define fds_print(...) fds_fprint(stdout, __VA_ARGS__)
#define fds_println(...) fds_fprintln(stdout, __VA_ARGS__)
#endif /* C11 _Generic */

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

    void _fds_auto_cleanup(void *p);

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
    void fds_thread_cleanup(void);
    void temp_arena_restore_mark(FixedArenaMark *mark);
    char *temp_arena_sprintf(FixedArena *arena, const char *fmt, ...);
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
    // IMPORTANT (allocator): the default fds_allocator is THREAD-LOCAL. Every
    // allocation is owned by the allocator active when it was created. Non-temp
    // blocks may be freed from another thread (the free is forwarded to the owner),
    // but that allocator must remain alive until the owner processes the free.
    // Temporary blocks remain thread-local and must be released by their owner.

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
#define FDS_ONCE_INIT zero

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
    FdsMutex *_fds_lock_guard_acquire(FdsMutex *m);
    void _fds_lock_guard_release(FdsMutex **m);
#define FDS_CAT_(a, b) a##b
#define FDS_CAT(a, b) FDS_CAT_(a, b)
#define FDS_LOCK_SCOPE(mtx)                                 \
    FdsMutex *FDS_CAT(_fds_lock_guard_, __LINE__)           \
        __attribute__((cleanup(_fds_lock_guard_release))) = \
            _fds_lock_guard_acquire(mtx)

    // ---- Atomics (sequentially consistent; GCC/Clang __atomic builtins) ----
    s32 fds_atomic_load_s32(const s32 *p);
    void fds_atomic_store_s32(s32 *p, s32 v);
    // Returns the value BEFORE the addition.
    s32 fds_atomic_add_s32(s32 *p, s32 v);
    // If *p == expected, sets *p = desired and returns true.
    bool fds_atomic_cas_s32(s32 *p, s32 expected, s32 desired);
    s64 fds_atomic_load_s64(const s64 *p);
    void fds_atomic_store_s64(s64 *p, s64 v);
    s64 fds_atomic_add_s64(s64 *p, s64 v);
    bool fds_atomic_cas_s64(s64 *p, s64 expected, s64 desired);

    // Frees the calling thread's default allocator and resets it. Called
    // automatically at the end of every thread started by fds_thread_create.
    void fds_allocator_thread_cleanup(void);

    //=======================================================
    //                 FdsChan (bounded channel)
    //=======================================================
    // Thread-safe FIFO ring buffer for fixed-size values. Uses malloc/free so
    // any thread may send/receive; destroy only after all users have stopped.
    typedef struct
    {
        u8 *buf;
        usize elem_size;
        usize capacity;
        usize head;
        usize tail;
        usize count;
        bool closed;
        FdsMutex mtx;
        FdsCond not_empty;
        FdsCond not_full;
    } FdsChan;

#define FDS_CHAN_INIT {0}

    // Initialize a zero-initialized channel once; destroy it before reusing it.
    bool fds_chan_init(FdsChan *ch, usize elem_size, usize capacity);
    void fds_chan_destroy(FdsChan *ch);
    void fds_chan_close(FdsChan *ch);
    bool fds_chan_is_closed(FdsChan *ch);
    usize fds_chan_len(FdsChan *ch);
    // A closed channel rejects sends; receives drain queued elements first.
    bool fds_chan_send(FdsChan *ch, const void *elem);
    bool fds_chan_recv(FdsChan *ch, void *out_elem);
    bool fds_chan_try_send(FdsChan *ch, const void *elem);
    bool fds_chan_try_recv(FdsChan *ch, void *out_elem);
    // Timed calls use a monotonic deadline. A zero timeout is a nonblocking attempt.
    bool fds_chan_timed_send(FdsChan *ch, const void *elem, u32 timeout_ms);
    bool fds_chan_timed_recv(FdsChan *ch, void *out_elem, u32 timeout_ms);

    //=======================================================
    //                    FdsThreadPool
    //=======================================================
    typedef void (*FdsJobFn)(void *arg);
    typedef struct FdsJobNode
    {
        FdsJobFn fn;
        void *arg;
        struct FdsJobNode *next;
    } FdsJobNode;

    typedef struct
    {
        FdsThread *workers;
        usize worker_count;
        FdsJobNode *head;
        FdsJobNode *tail;
        usize pending; // queued jobs; excludes jobs currently running
        usize active;
        bool stopping;
        FdsMutex mtx;
        FdsCond has_job;
        FdsCond all_idle;
    } FdsThreadPool;

#define FDS_TPOOL_INIT {0}
    // Initialize a zero-initialized pool once; destroy it before reusing it.
    // worker_count == 0 selects fds_cpu_count(). Queue is unbounded.
    bool fds_tpool_init(FdsThreadPool *pool, usize worker_count);
    bool fds_tpool_submit(FdsThreadPool *pool, FdsJobFn fn, void *arg);
    void fds_tpool_wait(FdsThreadPool *pool);
    usize fds_tpool_pending(FdsThreadPool *pool);
    // Drains queued jobs and joins workers. No concurrent API calls may remain
    // when destroy starts; do not call wait/destroy from a worker callback.
    void fds_tpool_destroy(FdsThreadPool *pool);

    //=======================================================
    //          String-to-Any Hash Map (SM_FIELDS / sm_*)
    //=======================================================
    // Open-addressing map with owned, byte-length keys and typed values.
    // Map objects must be zero-initialized before sm_init()/sm_init_a().
    enum { FDS_SM_EMPTY = 0, FDS_SM_USED = 1, FDS_SM_TOMB = 2 };

#define SM_FIELDS(ValType)       \
    struct {                     \
        char *key;               \
        usize key_len;           \
        u64 hash;                \
        u8 state;                \
        ValType value;           \
    } *items;                    \
    usize count;                 \
    usize tombstones;            \
    usize capacity;              \
    fds_allocator *allocator;    \
    u64 seed

    bool _fds_sm_init(void **items, usize *count, usize *tombstones,
                      usize *capacity, fds_allocator **allocator, u64 *seed,
                      usize stride, usize key_off, usize key_len_off,
                      usize hash_off, usize state_off, usize initial_capacity,
                      fds_allocator *alloc);
    void _fds_sm_free(void **items, usize *count, usize *tombstones,
                      usize *capacity, fds_allocator *allocator,
                      usize stride, usize key_off, usize state_off);
    void _fds_sm_clear(void *items, usize *count, usize *tombstones,
                       usize capacity, fds_allocator *allocator,
                       usize stride, usize key_off, usize state_off);
    bool _fds_sm_put(void **items, usize *count, usize *tombstones,
                     usize *capacity, fds_allocator **allocator, u64 *seed,
                     usize stride, usize key_off, usize key_len_off,
                     usize hash_off, usize state_off, usize value_off,
                     SV key, const void *value, usize value_size);
    void *_fds_sm_get(void *items, usize capacity, u64 seed,
                      usize stride, usize key_off, usize key_len_off,
                      usize hash_off, usize state_off, usize value_off,
                      SV key);
    bool _fds_sm_del(void *items, usize *count, usize *tombstones,
                     usize capacity, u64 seed, fds_allocator *allocator,
                     usize stride, usize key_off, usize key_len_off,
                     usize hash_off, usize state_off, SV key);

#define _FDS_SM_OFF(m, field) offsetof(__typeof__(*(m)->items), field)
#define sm_init_a(m, initial_cap, alloc_arg)                                      \
    ({                                                                            \
        __typeof__(m) _sm = (m);                                                  \
        bool _ok = false;                                                         \
        if (_sm)                                                                  \
            _ok = _fds_sm_init((void **)&_sm->items, &_sm->count,                 \
                               &_sm->tombstones, &_sm->capacity,                 \
                               &_sm->allocator, &_sm->seed,                      \
                               sizeof(*_sm->items), _FDS_SM_OFF(_sm, key),        \
                               _FDS_SM_OFF(_sm, key_len),                        \
                               _FDS_SM_OFF(_sm, hash), _FDS_SM_OFF(_sm, state),  \
                               (usize)(initial_cap), (alloc_arg));                \
        _ok;                                                                      \
    })
#define sm_init(m, initial_cap) sm_init_a((m), (initial_cap), fds_allocator_current())
#define sm_free(m)                                                                 \
    do {                                                                          \
        __typeof__(m) _sm = (m);                                                  \
        if (_sm) {                                                               \
            _fds_sm_free((void **)&_sm->items, &_sm->count,                      \
                         &_sm->tombstones, &_sm->capacity, _sm->allocator,       \
                         sizeof(*_sm->items), _FDS_SM_OFF(_sm, key),             \
                         _FDS_SM_OFF(_sm, state));                               \
            _sm->allocator = NULL;                                               \
            _sm->seed = 0;                                                       \
        }                                                                         \
    } while (0)
#define sm_clear(m)                                                                \
    do {                                                                          \
        __typeof__(m) _sm = (m);                                                  \
        if (_sm) _fds_sm_clear(_sm->items, &_sm->count, &_sm->tombstones,         \
                               _sm->capacity, _sm->allocator,                     \
                               sizeof(*_sm->items), _FDS_SM_OFF(_sm, key),       \
                               _FDS_SM_OFF(_sm, state));                         \
    } while (0)
#define sm_put_sv(m, key_sv, val)                                                  \
    ({                                                                            \
        __typeof__(m) _sm = (m);                                                  \
        bool _ok = false;                                                         \
        SV _key = (key_sv);                                                      \
        if (_sm) {                                                               \
            __typeof__(_sm->items->value) _value = (val);                        \
            _ok = _fds_sm_put((void **)&_sm->items, &_sm->count,                 \
                              &_sm->tombstones, &_sm->capacity,                  \
                              &_sm->allocator, &_sm->seed,                       \
                              sizeof(*_sm->items), _FDS_SM_OFF(_sm, key),        \
                              _FDS_SM_OFF(_sm, key_len),                         \
                              _FDS_SM_OFF(_sm, hash), _FDS_SM_OFF(_sm, state),  \
                              _FDS_SM_OFF(_sm, value), _key,                     \
                              &_value, sizeof(_value));                         \
        }                                                                        \
        _ok;                                                                      \
    })
#define sm_put(m, key_cstr, val) sm_put_sv((m), sv_from_cstr(key_cstr), (val))
#define sm_get_sv(m, key_sv)                                                       \
    ({                                                                            \
        __typeof__(m) _sm = (m);                                                  \
        __typeof__(&_sm->items->value) _result = NULL;                           \
        SV _key = (key_sv);                                                      \
        if (_sm && _sm->items)                                                   \
            _result = (__typeof__(_result))_fds_sm_get(                          \
                _sm->items, _sm->capacity, _sm->seed, sizeof(*_sm->items),        \
                _FDS_SM_OFF(_sm, key), _FDS_SM_OFF(_sm, key_len),                \
                _FDS_SM_OFF(_sm, hash), _FDS_SM_OFF(_sm, state),                 \
                _FDS_SM_OFF(_sm, value), _key);                                  \
        _result;                                                                 \
    })
#define sm_get(m, key_cstr) sm_get_sv((m), sv_from_cstr(key_cstr))
#define sm_has_sv(m, key_sv) (sm_get_sv((m), (key_sv)) != NULL)
#define sm_has(m, key_cstr) (sm_get((m), (key_cstr)) != NULL)
#define sm_del_sv(m, key_sv)                                                       \
    ({                                                                            \
        __typeof__(m) _sm = (m);                                                  \
        bool _deleted = false;                                                   \
        SV _key = (key_sv);                                                      \
        if (_sm) _deleted = _fds_sm_del(                                          \
            _sm->items, &_sm->count, &_sm->tombstones, _sm->capacity,            \
            _sm->seed, _sm->allocator, sizeof(*_sm->items),                     \
            _FDS_SM_OFF(_sm, key), _FDS_SM_OFF(_sm, key_len),                    \
            _FDS_SM_OFF(_sm, hash), _FDS_SM_OFF(_sm, state), _key);              \
        _deleted;                                                                \
    })
#define sm_del(m, key_cstr) sm_del_sv((m), sv_from_cstr(key_cstr))
#define _FDS_SM_FOREACH(m, it, line)                                               \
    for (__typeof__(m) FDS_CAT(_fds_sm_map_, line) = (m);                        \
         FDS_CAT(_fds_sm_map_, line) != NULL;                                    \
         FDS_CAT(_fds_sm_map_, line) = NULL)                                     \
        for (__typeof__(FDS_CAT(_fds_sm_map_, line)->items) it =                 \
                 FDS_CAT(_fds_sm_map_, line)->items;                             \
             it != NULL && it < FDS_CAT(_fds_sm_map_, line)->items +             \
                                FDS_CAT(_fds_sm_map_, line)->capacity;           \
             ++it)                                                               \
            if (it->state == FDS_SM_USED)
#define sm_foreach(m, it) _FDS_SM_FOREACH((m), it, __LINE__)

    s32 fds_user_main(StringArray args);

// Start of implementation!!!
#ifdef FDS_IMPL

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>
#include <wchar.h>

#ifdef _WIN32
#define NOGDI
#define WIN32_LEAN_AND_MEAN

#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#define LoadImage Win32LoadImage
#define DrawText Win32DrawText
#define DrawTextEx Win32DrawTextEx

#include <windows.h>
#include <wchar.h>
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
#include <fcntl.h>
#include <pwd.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/file.h>
#endif


/* Public utility implementations moved out of the declaration section. */
    SV sv_null(void)
    {
        // FUCKING AI
        // I USE zero BECAUSE cross-compile with c++
        SV sv = zero;
        return sv;
    }

    void flagset_bool(FlagSet *fs, bool *ptr, const char *name,
                                    bool defval, const char *usage)
    {
        flagset_var(fs, FLAG_BOOL, ptr, name, defval ? "true" : "false", usage);
    }

    void flagset_string(FlagSet *fs, char **ptr, const char *name,
                                      const char *defval, const char *usage)
    {
        flagset_var(fs, FLAG_STRING, ptr, name, defval, usage);
    }

    void flagset_int(FlagSet *fs, s32 *ptr, const char *name,
                                   s32 defval, const char *usage)
    {
        char buf[32];
        fds_snprintf(buf, sizeof(buf), "%d", defval);
        flagset_var(fs, FLAG_INT, ptr, name, buf, usage);
    }

    void flagset_float(FlagSet *fs, f32 *ptr, const char *name,
                                     f32 defval, const char *usage)
    {
        char buf[64];
        fds_snprintf(buf, sizeof(buf), "%g", (f64)defval);
        flagset_var(fs, FLAG_FLOAT, ptr, name, buf, usage);
    }

    void flagset_string_list(FlagSet *fs, da_SV *list,
                                           const char *name, const char *usage)
    {
        flagset_var(fs, FLAG_STRING_LIST, list, name, "", usage);
    }

    void flagset_string_array(FlagSet *fs, StringArray *list,
                                            const char *name, const char *usage)
    {
        flagset_var(fs, FLAG_STRING_ARRAY, list, name, "", usage);
    }

    void flagset_int_list(FlagSet *fs, da_int *list, const char *name,
                                        const char *usage)
    {
        flagset_var(fs, FLAG_INT_LIST, list, name, "", usage);
    }

    void flagset_float_list(FlagSet *fs, da_float *list, const char *name,
                                          const char *usage)
    {
        flagset_var(fs, FLAG_FLOAT_LIST, list, name, "", usage);
    }

    static FdsTime fds_time_internal_make(int y, int mo, int d, int h, int mi, int s) {
        FdsTime t;
        t.year = y; t.month = mo; t.day = d;
        t.hour = h; t.minute = mi; t.second = s;
        return t;
    }

    bool fds_time_is_leap(int y) {
        return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    }

    int fds_time_days_in_month(int y, int m) {
        static const int d[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        if (m < 1 || m > 12) return 0;
        return (m == 2 && fds_time_is_leap(y)) ? 29 : d[m - 1];
    }

    int fds_time_days_in_year(int y) {
        return fds_time_is_leap(y) ? 366 : 365;
    }

    bool fds_time_is_valid(const FdsTime *t) {
        if (!t) return false;
        if (t->year < FDS_TIME_MIN_YEAR || t->year > FDS_TIME_MAX_YEAR) return false;
        if (t->month < 1 || t->month > 12) return false;
        if (t->day < 1 || t->day > fds_time_days_in_month(t->year, t->month)) return false;
        if (t->hour < 0 || t->hour > 23) return false;
        if (t->minute < 0 || t->minute > 59) return false;
        if (t->second < 0 || t->second > 59) return false;
        return true;
    }

    int fds_time_day_of_year(const FdsTime *t) {
        if (!fds_time_is_valid(t)) return 0;
        int n = t->day;
        for (int m = 1; m < t->month; m++) n += fds_time_days_in_month(t->year, m);
        return n;
    }

    bool fds_time_make(FdsTime *out, int y, int mo, int d,
                                     int h, int mi, int s) {
        if (!out) return false;
        FdsTime t = fds_time_internal_make(y, mo, d, h, mi, s);
        if (!fds_time_is_valid(&t)) return false;
        *out = t;
        return true;
    }

    int64_t fds_time_days_from_civil(int y, int m, int d) {
        y -= m <= 2;
        int64_t era = (y >= 0 ? y : y - 399) / 400;
        int64_t yoe = y - era * 400;
        int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
        int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + doe - 719468;
    }

    void fds_time_civil_from_days(int64_t z, int *y, int *m, int *d) {
        z += 719468;
        int64_t era = (z >= 0 ? z : z - 146096) / 146097;
        int64_t doe = z - era * 146097;
        int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        int64_t yy = yoe + era * 400;
        int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        int64_t mp = (5 * doy + 2) / 153;
        *d = (int)(doy - (153 * mp + 2) / 5 + 1);
        *m = (int)(mp < 10 ? mp + 3 : mp - 9);
        *y = (int)(yy + (*m <= 2));
    }

    int64_t fds_time_to_unix(const FdsTime *t) {
        return fds_time_days_from_civil(t->year, t->month, t->day) * 86400
             + t->hour * 3600 + t->minute * 60 + t->second;
    }

    FdsTime fds_time_from_unix(int64_t ts) {
        if (ts < FDS_TIME_UNIX_MIN) ts = FDS_TIME_UNIX_MIN;
        if (ts > FDS_TIME_UNIX_MAX) ts = FDS_TIME_UNIX_MAX;
        int64_t days = ts / 86400;
        int64_t rem  = ts % 86400;
        if (rem < 0) { rem += 86400; days--; }
        FdsTime t;
        fds_time_civil_from_days(days, &t.year, &t.month, &t.day);
        t.hour   = (int)(rem / 3600);
        t.minute = (int)((rem % 3600) / 60);
        t.second = (int)(rem % 60);
        return t;
    }

    int64_t fds_time_now_unix(void) { return (int64_t)time(NULL); }

    FdsTime fds_time_now_utc(void)  { return fds_time_from_unix(fds_time_now_unix()); }

    int fds_time_weekday(const FdsTime *t) {
        if (!fds_time_is_valid(t)) return -1;
        int64_t d = fds_time_days_from_civil(t->year, t->month, t->day);
        int w = (int)((d + 4) % 7);  /* 1970-01-01 = четвер */
        return w < 0 ? w + 7 : w;
    }

    int fds_time_compare(const FdsTime *a, const FdsTime *b) {
        if (a->year   != b->year)   return a->year   < b->year   ? -1 : 1;
        if (a->month  != b->month)  return a->month  < b->month  ? -1 : 1;
        if (a->day    != b->day)    return a->day    < b->day    ? -1 : 1;
        if (a->hour   != b->hour)   return a->hour   < b->hour   ? -1 : 1;
        if (a->minute != b->minute) return a->minute < b->minute ? -1 : 1;
        if (a->second != b->second) return a->second < b->second ? -1 : 1;
        return 0;
    }

    int64_t fds_time_diff_seconds(const FdsTime *a, const FdsTime *b) {
        return fds_time_to_unix(a) - fds_time_to_unix(b);
    }

    int64_t fds_time_diff_days(const FdsTime *a, const FdsTime *b) {
        return fds_time_diff_seconds(a, b) / 86400;
    }

    int64_t fds_time_diff_calendar_days(const FdsTime *a, const FdsTime *b) {
        return fds_time_days_from_civil(a->year, a->month, a->day)
             - fds_time_days_from_civil(b->year, b->month, b->day);
    }

    FdsTime fds_time_add_seconds(const FdsTime *t, int64_t sec) {
        int64_t base = fds_time_to_unix(t);
        if (sec > 0 && base > FDS_TIME_UNIX_MAX - sec)
            return fds_time_from_unix(FDS_TIME_UNIX_MAX);
        if (sec < 0 && base < FDS_TIME_UNIX_MIN - sec)
            return fds_time_from_unix(FDS_TIME_UNIX_MIN);
        return fds_time_from_unix(base + sec);
    }

    FdsTime fds_time_add_days(const FdsTime *t, int64_t days) {
        int64_t day = fds_time_days_from_civil(t->year, t->month, t->day);
        int64_t min_day = fds_time_days_from_civil(1, 1, 1);
        int64_t max_day = fds_time_days_from_civil(9999, 12, 31);
        if (days > 0 && day > max_day - days) day = max_day;
        else if (days < 0 && day < min_day - days) day = min_day;
        else day += days;

        FdsTime out = *t;
        fds_time_civil_from_days(day, &out.year, &out.month, &out.day);
        return out;
    }

    FdsTime fds_time_add_months(const FdsTime *t, int64_t months) {
        if (months >  120000) months =  120000;
        if (months < -120000) months = -120000;
        int64_t total = (int64_t)t->year * 12 + (t->month - 1) + months;
        int64_t q = total / 12, r = total % 12;
        if (r < 0) { r += 12; q--; }
        int y = (int)q, m = (int)r + 1;
        if (y < FDS_TIME_MIN_YEAR) { y = FDS_TIME_MIN_YEAR; m = 1; }
        if (y > FDS_TIME_MAX_YEAR) { y = FDS_TIME_MAX_YEAR; m = 12; }
        int dim = fds_time_days_in_month(y, m);
        FdsTime out = *t;
        out.year = y; out.month = m;
        if (out.day > dim) out.day = dim;
        return out;
    }

    FdsTime fds_time_add_years(const FdsTime *t, int64_t years) {
        if (years >  10000) years =  10000;
        if (years < -10000) years = -10000;
        return fds_time_add_months(t, years * 12);
    }

    bool fds_time_zone_is_valid(const FdsZone *z) {
        return z && z->std_offset_min >= -14 * 60 && z->std_offset_min <= 14 * 60 &&
               (z->dst == FDS_DST_NONE || z->dst == FDS_DST_EU || z->dst == FDS_DST_US);
    }

    FdsZone fds_time_zone_fixed(int offset_min) {
        FdsZone z;
        z.name = "fixed";
        z.std_offset_min = offset_min;
        z.dst = FDS_DST_NONE;
        return z;
    }

    const FdsZone *fds_time_zone_find(const char *name) {
        if (!name) return NULL;
        const FdsZone *all[] = {
            &FDS_ZONE_UTC, &FDS_ZONE_KYIV, &FDS_ZONE_WARSAW, &FDS_ZONE_BERLIN,
            &FDS_ZONE_PARIS, &FDS_ZONE_LONDON, &FDS_ZONE_NEW_YORK,
            &FDS_ZONE_CHICAGO, &FDS_ZONE_LA, &FDS_ZONE_TOKYO
        };
        for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++)
            if (strcmp(all[i]->name, name) == 0) return all[i];
        if (strcmp(name, "Europe/Kiev") == 0) return &FDS_ZONE_KYIV;  /* стара назва */
        return NULL;
    }

    int fds_time_nth_weekday(int y, int m, int wd, int n) {
        if (y < FDS_TIME_MIN_YEAR || y > FDS_TIME_MAX_YEAR ||
            m < 1 || m > 12 || wd < 0 || wd > 6 ||
            (n != -1 && (n < 1 || n > 4)))
            return 0;
        if (n < 0) {
            int dim = fds_time_days_in_month(y, m);
            FdsTime last = fds_time_internal_make(y, m, dim, 0, 0, 0);
            int w = fds_time_weekday(&last);
            return dim - ((w - wd + 7) % 7);
        }
        FdsTime first = fds_time_internal_make(y, m, 1, 0, 0, 0);
        int w = fds_time_weekday(&first);
        return 1 + ((wd - w + 7) % 7) + 7 * (n - 1);
    }

    bool fds_time_zone_dst_range(const FdsZone *z, int year,
                                               int64_t *start, int64_t *end) {
        if (!fds_time_zone_is_valid(z) || !start || !end ||
            year < FDS_TIME_MIN_YEAR || year > FDS_TIME_MAX_YEAR)
            return false;
        FdsTime s, e;
        switch (z->dst) {
        case FDS_DST_EU:
            s = fds_time_internal_make(year, 3,  fds_time_nth_weekday(year, 3, 0, -1), 1, 0, 0);
            e = fds_time_internal_make(year, 10, fds_time_nth_weekday(year, 10, 0, -1), 1, 0, 0);
            *start = fds_time_to_unix(&s);
            *end   = fds_time_to_unix(&e);
            return true;
        case FDS_DST_US:
            s = fds_time_internal_make(year, 3,  fds_time_nth_weekday(year, 3, 0, 2), 2, 0, 0);
            e = fds_time_internal_make(year, 11, fds_time_nth_weekday(year, 11, 0, 1), 1, 0, 0);
            *start = fds_time_to_unix(&s) - z->std_offset_min * 60LL;
            *end   = fds_time_to_unix(&e) - z->std_offset_min * 60LL;
            return true;
        case FDS_DST_NONE:
        default:
            return false;
        }
    }

    bool fds_time_zone_is_dst(const FdsZone *z, int64_t ts) {
        if (!fds_time_zone_is_valid(z) || ts < FDS_TIME_UNIX_MIN ||
            ts > FDS_TIME_UNIX_MAX)
            return false;
        int64_t s, e;
        int year = fds_time_from_unix(ts + z->std_offset_min * 60LL).year;
        if (!fds_time_zone_dst_range(z, year, &s, &e)) return false;
        return ts >= s && ts < e;
    }

    int fds_time_zone_offset_min(const FdsZone *z, int64_t ts) {
        if (!fds_time_zone_is_valid(z))
            return 0;
        return z->std_offset_min + (fds_time_zone_is_dst(z, ts) ? 60 : 0);
    }

    FdsTime fds_time_utc_to_local(int64_t ts, const FdsZone *z) {
        FdsTime utc = fds_time_from_unix(ts);
        int offset = fds_time_zone_offset_min(z, ts);
        return fds_time_add_seconds(&utc, (int64_t)offset * 60);
    }

    FdsTime fds_time_now_in_zone(const FdsZone *z) {
        return fds_time_utc_to_local(fds_time_now_unix(), z);
    }

    FdsLocalResult fds_time_local_to_utc(const FdsTime *t,
                                                       const FdsZone *z,
                                                       int64_t *out) {
        if (!out || !fds_time_is_valid(t) || !fds_time_zone_is_valid(z))
            return FDS_LOCAL_INVALID;
        int64_t wall = fds_time_to_unix(t);
        int cand[2], cc = 0;
        if (z->dst != FDS_DST_NONE) cand[cc++] = z->std_offset_min + 60;
        cand[cc++] = z->std_offset_min;

        int64_t found[2];
        int n = 0;
        for (int i = 0; i < cc; i++) {
            int64_t utc = wall - cand[i] * 60LL;
            if (utc < FDS_TIME_UNIX_MIN || utc > FDS_TIME_UNIX_MAX)
                continue;
            if (fds_time_zone_offset_min(z, utc) == cand[i]) found[n++] = utc;
        }
        if (n == 0) {
            int64_t utc = wall - (int64_t)z->std_offset_min * 60;
            if (utc < FDS_TIME_UNIX_MIN) utc = FDS_TIME_UNIX_MIN;
            if (utc > FDS_TIME_UNIX_MAX) utc = FDS_TIME_UNIX_MAX;
            *out = utc;
            return FDS_LOCAL_GAP;
        }
        *out = found[0];
        return n == 2 ? FDS_LOCAL_AMBIGUOUS : FDS_LOCAL_OK;
    }

    bool fds_time_system_offset_min(int64_t ts, int *offset_min,
                                                  bool *is_dst) {
        time_t tt = (time_t)ts;
        if ((int64_t)tt != ts) return false;   /* 32-бітний time_t */
        struct tm lt;
    #if defined(_WIN32)
        { const struct tm *p = localtime(&tt);  /* на Windows CRT потокобезпечний */
          if (!p) return false;
          lt = *p; }
    #elif (defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 1) || defined(_DEFAULT_SOURCE) \
          || defined(_BSD_SOURCE) || defined(__APPLE__)
        if (!localtime_r(&tt, &lt)) return false;
    #else
        { const struct tm *p = localtime(&tt);  /* ISO C; не потокобезпечний */
          if (!p) return false;
          lt = *p; }
    #endif
        FdsTime l = fds_time_internal_make(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                                 lt.tm_hour, lt.tm_min, lt.tm_sec);
        if (!fds_time_is_valid(&l)) return false;
        if (offset_min) *offset_min = (int)((fds_time_to_unix(&l) - ts) / 60);
        if (is_dst)     *is_dst = lt.tm_isdst > 0;
        return true;
    }

    static bool fds_time_internal_parse_num(const char **p, int *out, int *digits) {
        const char *s = *p;
        int v = 0, n = 0;
        while (*s >= '0' && *s <= '9') {
            if (n >= 9) return false;
            v = v * 10 + (*s - '0');
            s++; n++;
        }
        if (n == 0) return false;
        *out = v;
        if (digits) *digits = n;
        *p = s;
        return true;
    }

    static void fds_time_internal_skip_ws(const char **p) {
        while (**p == ' ' || **p == '\t') (*p)++;
    }

    bool fds_time_parse_ex(const char *str, FdsTime *out,
                                         bool *has_offset, int *offset_min) {
        if (!str || !out) return false;
        const char *p = str;
        FdsTime t = fds_time_internal_make(0, 0, 0, 0, 0, 0);
        int a, b, c, da, dc;

        fds_time_internal_skip_ws(&p);
        if (!fds_time_internal_parse_num(&p, &a, &da)) return false;
        char sep = *p;
        if (sep != '.' && sep != '-' && sep != '/') return false;
        p++;
        if (!fds_time_internal_parse_num(&p, &b, NULL)) return false;
        if (*p != sep) return false;
        p++;
        if (!fds_time_internal_parse_num(&p, &c, &dc)) return false;

        if (da == 4) { t.year = a; t.month = b; t.day = c; }
        else {
            if (dc != 4) return false;
            t.day = a; t.month = b; t.year = c;
        }

        /* Роздільник між датою і часом: пробіл, кома або 'T'. */
        bool had_explicit_separator = false;
        fds_time_internal_skip_ws(&p);
        if (*p == ',') {
            had_explicit_separator = true;
            p++;
            fds_time_internal_skip_ws(&p);
        }
        if (*p == 'T') {
            if (had_explicit_separator) return false;
            had_explicit_separator = true;
            p++;
        }

        bool has_time = false, off = false;
        int om = 0;

        if (*p >= '0' && *p <= '9') {
            int h, m, s = 0;
            if (!fds_time_internal_parse_num(&p, &h, NULL)) return false;
            if (*p != ':') return false;
            p++;
            if (!fds_time_internal_parse_num(&p, &m, NULL)) return false;
            if (*p == ':') {
                p++;
                if (!fds_time_internal_parse_num(&p, &s, NULL)) return false;
            }
            t.hour = h; t.minute = m; t.second = s;
            has_time = true;
        }

        if (had_explicit_separator && !has_time) return false;

        if (has_time) {
            fds_time_internal_skip_ws(&p);
            if (*p == 'Z' || *p == 'z') {
                off = true; om = 0; p++;
            } else if (*p == '+' || *p == '-') {
                int sign = (*p == '-') ? -1 : 1;
                int hh, mm = 0, nd, nd2;
                p++;
                if (!fds_time_internal_parse_num(&p, &hh, &nd)) return false;
                if (nd == 4) { mm = hh % 100; hh /= 100; }
                else if (nd == 2) {
                    if (*p == ':') {
                        p++;
                        if (!fds_time_internal_parse_num(&p, &mm, &nd2) || nd2 != 2) return false;
                    }
                } else return false;
                if (hh > 14 || mm > 59 || (hh == 14 && mm != 0)) return false;
                om = sign * (hh * 60 + mm);
                off = true;
            }
        }

        fds_time_internal_skip_ws(&p);
        if (*p != '\0') return false;
        if (!fds_time_is_valid(&t)) return false;

        *out = t;
        if (has_offset) *has_offset = off;
        if (offset_min) *offset_min = om;
        return true;
    }

    bool fds_time_parse(const char *str, FdsTime *out) {
        FdsTime t;
        bool off = false;
        int om = 0;
        if (!out) return false;
        if (!fds_time_parse_ex(str, &t, &off, &om)) return false;
        *out = off ? fds_time_add_seconds(&t, -om * 60LL) : t;
        return true;
    }

    int fds_time_format(char *buf, size_t size, const FdsTime *t) {
        if (!fds_time_is_valid(t) || (!buf && size != 0)) return -1;
        return fds_snprintf(buf, size, "%02d.%02d.%04d %02d:%02d:%02d",
                        t->day, t->month, t->year, t->hour, t->minute, t->second);
    }

    int fds_time_format_date(char *buf, size_t size, const FdsTime *t) {
        if (!fds_time_is_valid(t) || (!buf && size != 0)) return -1;
        return fds_snprintf(buf, size, "%02d.%02d.%04d", t->day, t->month, t->year);
    }

    int fds_time_format_iso(char *buf, size_t size, const FdsTime *t,
                                          int offset_min) {
        if (!fds_time_is_valid(t) || (!buf && size != 0) ||
            offset_min < -14 * 60 || offset_min > 14 * 60)
            return -1;
        char sign = offset_min < 0 ? '-' : '+';
        int a = offset_min < 0 ? -offset_min : offset_min;
        return fds_snprintf(buf, size, "%04d-%02d-%02dT%02d:%02d:%02d%c%02d:%02d",
                        t->year, t->month, t->day, t->hour, t->minute, t->second,
                        sign, a / 60, a % 60);
    }

    FdsFmtArg fds_fmt_arg_custom(const void *ptr, FdsFmtFn fn,
                                                void *user_data)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_CUSTOM;
        a.as.custom.ptr = ptr;
        a.as.custom.fn = fn;
        a.as.custom.user_data = user_data;
        return a;
    }

    FdsFmtArg fds_fmt_arg_passthrough(FdsFmtArg v) { return v; }

    FdsFmtArg fds_fmt_arg_bool(bool v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_BOOL;
        a.as.b = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_char(char v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_CHAR;
        a.as.c = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_wchar(wchar_t v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_WCHAR;
        a.as.wc = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_wstr(const wchar_t *v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_WSTR;
        a.as.ws = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_s64(s64 v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_S64;
        a.as.i = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_u64(u64 v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_U64;
        a.as.u = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_f64(f64 v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_F64;
        a.as.f = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_ld(long double v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_LD;
        a.as.ld = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_cstr(const char *v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_CSTR;
        a.as.s = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_ptr(const void *v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_PTR;
        a.as.p = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_sv(SV v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_SV;
        a.as.sv = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_sb(const SB *v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_SB;
        a.as.sb = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_time(FdsTime v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_TIME;
        a.as.time = v;
        return a;
    }

    FdsFmtArg fds_fmt_arg_path(FdsPath v)
    {
        FdsFmtArg a = zero;
        a.kind = FDS_FMT_ARG_PATH;
        a.as.path = v; /* Shallow read-only view; ownership is unchanged. */
        return a;
    }

    void _fds_auto_cleanup(void *p)
    {
        void **ptr_to_handle = (void **)p;
        if (ptr_to_handle && *ptr_to_handle)
        {
            fds_free(*ptr_to_handle);
            *ptr_to_handle = NULL;
        }
    }

    FdsMutex *_fds_lock_guard_acquire(FdsMutex *m)
    {
        fds_mutex_lock(m);
        return m;
    }

    void _fds_lock_guard_release(FdsMutex **m)
    {
        if (m && *m)
            fds_mutex_unlock(*m);
    }

    s32 fds_atomic_load_s32(const s32 *p)
    {
        return __atomic_load_n(p, __ATOMIC_SEQ_CST);
    }

    void fds_atomic_store_s32(s32 *p, s32 v)
    {
        __atomic_store_n(p, v, __ATOMIC_SEQ_CST);
    }

    s32 fds_atomic_add_s32(s32 *p, s32 v)
    {
        return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST);
    }

    bool fds_atomic_cas_s32(s32 *p, s32 expected, s32 desired)
    {
        return __atomic_compare_exchange_n(p, &expected, desired, false,
                                           __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    }

    s64 fds_atomic_load_s64(const s64 *p)
    {
        return __atomic_load_n(p, __ATOMIC_SEQ_CST);
    }

    void fds_atomic_store_s64(s64 *p, s64 v)
    {
        __atomic_store_n(p, v, __ATOMIC_SEQ_CST);
    }

    s64 fds_atomic_add_s64(s64 *p, s64 v)
    {
        return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST);
    }

    bool fds_atomic_cas_s64(s64 *p, s64 expected, s64 desired)
    {
        return __atomic_compare_exchange_n(p, &expected, desired, false,
                                           __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    }


/////////////////////////////////////////////////////////////
/////////////        GLOBALS                  ///////////////
/////////////////////////////////////////////////////////////
#ifdef _WIN32
    static f64 fds_g_timer_frequency = 0.0;
#endif

    static u32 fds_checksum_crc32_table[256];
    static u32 fds_checksum_crc32c_table[256];
    static FdsOnce fds_checksum_tables_once = zero;

    static u32 fds_md5_k[64];
    static FdsOnce fds_md5_table_once = zero;

    int _argc;
    char **_argv;

    static const char EMPTY_STR[] = "";

    #define FDS_CRC32_POLY  0xEDB88320U
    #define FDS_CRC32C_POLY 0x82F63B78U
    #define FDS_ADLER32_BASE 65521U
    #define FDS_ADLER32_NMAX 5552U

    FDS_THREAD_LOCAL FixedArena temp_arena_instance = zero;
    FDS_THREAD_LOCAL s32 temp_arena_initialized = 0;
    FDS_THREAD_LOCAL usize temp_arena_capacity = 0; /* 0 = TEMP_ARENA_SIZE */

    /* Private scratch arena: separate from the public, fixed-size temp arena. */
    static FDS_THREAD_LOCAL GrowingArena fds_internal_arena_instance = zero;
    static FDS_THREAD_LOCAL fds_allocator *fds_internal_arena_owner = NULL;
    static FDS_THREAD_LOCAL bool fds_internal_arena_initialized = false;

    typedef struct
    {
        GrowingArena *arena;
        GrowingArenaMark mark;
        bool active;
    } FdsInternalArenaScope;

    static GrowingArena *fds_internal_arena_get(void)
    {
        if (!fds_internal_arena_initialized)
        {
            fds_allocator *owner = fds_allocator_current();
            if (!owner)
                return NULL;

            GrowingArena arena = growing_arena_create(
                FDS_INTERNAL_ARENA_INITIAL_CAPACITY);
            if (!arena.first)
                return NULL;

            fds_internal_arena_instance = arena;
            fds_internal_arena_owner = owner;
            fds_internal_arena_initialized = true;
        }
        return &fds_internal_arena_instance;
    }

    static void fds_internal_arena_destroy(void)
    {
        if (fds_internal_arena_initialized)
        {
            growing_arena_free(&fds_internal_arena_instance);
            fds_internal_arena_owner = NULL;
            fds_internal_arena_initialized = false;
        }
    }

    static __attribute__((unused)) FdsInternalArenaScope
    fds_internal_arena_scope_begin(void)
    {
        FdsInternalArenaScope scope = zero;
        GrowingArena *arena = fds_internal_arena_get();
        if (!arena)
            return scope;
        scope.arena = arena;
        scope.mark = growing_arena_mark(arena);
        scope.active = true;
        return scope;
    }

    static __attribute__((unused)) void
    fds_internal_arena_scope_end(FdsInternalArenaScope *scope)
    {
        if (!scope || !scope->active || !scope->arena)
            return;
        growing_arena_restore(scope->arena, scope->mark);
        scope->active = false;
    }

#define FDS_INTERNAL_ARENA_SCOPE() \
    FdsInternalArenaScope _fds_internal_arena_scope \
        __attribute__((cleanup(fds_internal_arena_scope_end))) = \
            fds_internal_arena_scope_begin()

    typedef struct
    {
        fds_log_level min_level;
        FILE *log_file;
    } FdsLoggerState;
    FDS_THREAD_LOCAL FdsLoggerState g_state = {
        .min_level = FINFO,
        .log_file = NULL};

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

        fds_thread_cleanup();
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
        if (!res || a > SIZE_MAX - b)
            return 0;
        *res = a + b;
        return 1;
    }

    //=======================================================
    //                STRING VALIDATOR IMPLEMENTATION
    //=======================================================

    static bool fds_str_utf8_sequence(const u8 *p, usize *out_size)
    {
        if (!p || !out_size)
            return false;

        u8 c0 = p[0];
        if (c0 < 0x80)
        {
            *out_size = 1;
            return true;
        }

        // Reject continuation bytes as leading bytes, overlong encodings,
        // UTF-16 surrogates, and code points above U+10FFFF.
        if (c0 >= 0xC2 && c0 <= 0xDF)
        {
            if (p[1] == 0 || (p[1] & 0xC0) != 0x80)
                return false;
            *out_size = 2;
            return true;
        }

        if (c0 >= 0xE0 && c0 <= 0xEF)
        {
            u8 c1 = p[1];
            if (c1 == 0)
                return false;
            u8 c2 = p[2];
            if ((c2 & 0xC0) != 0x80)
                return false;
            if (c0 == 0xE0)
            {
                if (c1 < 0xA0 || c1 > 0xBF)
                    return false;
            }
            else if (c0 == 0xED)
            {
                if (c1 < 0x80 || c1 > 0x9F)
                    return false;
            }
            else if ((c1 & 0xC0) != 0x80)
            {
                return false;
            }
            *out_size = 3;
            return true;
        }

        if (c0 >= 0xF0 && c0 <= 0xF4)
        {
            u8 c1 = p[1];
            if (c1 == 0)
                return false;
            u8 c2 = p[2];
            if (c2 == 0)
                return false;
            u8 c3 = p[3];
            if ((c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80)
                return false;
            if (c0 == 0xF0)
            {
                if (c1 < 0x90 || c1 > 0xBF)
                    return false;
            }
            else if (c0 == 0xF4)
            {
                if (c1 < 0x80 || c1 > 0x8F)
                    return false;
            }
            else if ((c1 & 0xC0) != 0x80)
            {
                return false;
            }
            *out_size = 4;
            return true;
        }

        return false;
    }

    bool fds_str_validator_init(FdsStrValidator *validator,
                                const FdsStrRule *rules, usize rules_count,
                                usize min_length, usize max_length,
                                bool allow_utf8)
    {
        if (!validator)
            return false;

        validator->initialized = false;

        if ((rules_count != 0 && !rules) ||
            (max_length != 0 && min_length > max_length))
        {
            return false;
        }

        FdsStrValidator tmp = zero;
        tmp.min_length = min_length;
        tmp.max_length = max_length;
        tmp.allow_utf8 = allow_utf8;

        for (usize i = 0; i < rules_count; ++i)
        {
            const FdsStrRule *rule = &rules[i];
            if (!rule->chars ||
                (rule->mode != FDS_STR_ALLOW && rule->mode != FDS_STR_DENY))
            {
                return false;
            }

            u8 flag;
            if (rule->mode == FDS_STR_ALLOW)
            {
                flag = FDS_STR_CHAR_ALLOW;
                tmp.has_allow = true;
            }
            else
            {
                flag = FDS_STR_CHAR_DENY;
            }

            const u8 *p = (const u8 *)rule->chars;
            for (; *p; ++p)
            {
                if (*p >= 0x80)
                    return false;
                tmp.chars[*p] |= flag;
            }
        }

        tmp.initialized = true;
        *validator = tmp;
        return true;
    }

    FdsStrResult fds_str_validate(const char *str,
                                  const FdsStrValidator *validator)
    {
        if (!str || !validator || !validator->initialized ||
            (validator->max_length != 0 &&
             validator->min_length > validator->max_length))
        {
            return FDS_STR_INVALID_ARGUMENT;
        }

        const u8 *p = (const u8 *)str;
        usize length = 0;

        while (*p)
        {
            if (validator->max_length != 0 && length >= validator->max_length)
                return FDS_STR_TOO_LONG;

            usize sequence_size = 1;
            if (*p >= 0x80)
            {
                if (!validator->allow_utf8)
                    return FDS_STR_UTF8_NOT_ALLOWED;
                if (!fds_str_utf8_sequence(p, &sequence_size))
                    return FDS_STR_INVALID_UTF8;
            }
            else
            {
                u8 flags = validator->chars[*p];
                if ((flags & FDS_STR_CHAR_DENY) != 0 ||
                    (validator->has_allow &&
                     (flags & FDS_STR_CHAR_ALLOW) == 0))
                {
                    return FDS_STR_DISALLOWED_CHAR;
                }
            }

            if (validator->max_length != 0 &&
                (length > validator->max_length ||
                 sequence_size > validator->max_length - length))
            {
                return FDS_STR_TOO_LONG;
            }

            length += sequence_size;
            p += sequence_size;
        }

        if (length < validator->min_length)
            return FDS_STR_TOO_SHORT;

        return FDS_STR_VALID;
    }

    const char *fds_str_result_str(FdsStrResult result)
    {
        switch (result)
        {
        case FDS_STR_VALID: return "valid";
        case FDS_STR_INVALID_ARGUMENT: return "invalid argument";
        case FDS_STR_UTF8_NOT_ALLOWED: return "UTF-8 is not allowed";
        case FDS_STR_DISALLOWED_CHAR: return "disallowed character";
        case FDS_STR_TOO_SHORT: return "string is too short";
        case FDS_STR_TOO_LONG: return "string is too long";
        case FDS_STR_INVALID_UTF8: return "invalid UTF-8 sequence";
        }
        return "unknown string validation result";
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

    // Logging functions
    // ================================================================================================================

    static bool fds_should_use_color(FILE *stream)
    {
        return stream && FDS_ISATTY(FDS_FILENO(stream)) != 0;
    }

    static const char *fds_log_level_name(fds_log_level level)
    {
        switch (level)
        {
        case FINFO:  return "INFO";
        case FWARN:  return "WARN";
        case FERROR: return "ERROR";
        case FDEBUG: return "DEBUG";
        case FFATAL: return "FATAL";
        default:     return "UNKNOWN";
        }
    }

    static const char *fds_log_level_color(fds_log_level level)
    {
        switch (level)
        {
        case FINFO:  return "\x1b[32m";
        case FWARN:  return "\x1b[33m";
        case FERROR: return "\x1b[31m";
        case FDEBUG: return "\x1b[90m";
        case FFATAL: return "\x1b[35m";
        default:     return "";
        }
    }

    static s32 fds_log_level_rank(fds_log_level level)
    {
        switch (level)
        {
        case FDEBUG: return 0;
        case FINFO:  return 1;
        case FWARN:  return 2;
        case FERROR: return 3;
        case FFATAL: return 4;
        default:     return -1;
        }
    }

    static void fds_log_write(FILE *stream, bool use_color, fds_log_level level,
                              const char *file, s32 line, const char *func,
                              const char *fmt, va_list args,
                              const struct tm *time_info)
    {
        if (!stream || !fmt || !time_info)
            return;

        const char *name = fds_log_level_name(level);
        const char *color = use_color ? fds_log_level_color(level) : "";
        const char *reset = use_color ? "\x1b[0m" : "";
#ifndef SHORT_LOG
        const char *meta_color = use_color ? "\x1b[90m" : "";
#endif

        fprintf(stream, "%s[%s]%s [%02d:%02d:%02d] ", color, name, reset,
                time_info->tm_hour, time_info->tm_min, time_info->tm_sec);
#ifndef SHORT_LOG
        fprintf(stream, "%s%s:%d:%s:%s ", meta_color,
                file ? file : "?", line, func ? func : "?", reset);
#else
        (void)file;
        (void)line;
        (void)func;
#endif

        va_list args_copy;
        va_copy(args_copy, args);
        fds_vfprintf(stream, fmt, args_copy);
        va_end(args_copy);
        fputc('\n', stream);
        fflush(stream);
    }

    void fds_log_impl(fds_log_level level, const char *file, s32 line,
                      const char *func, const char *fmt, ...)
    {
        if (level < FINFO || level > FFATAL)
        {
            fprintf(stderr, "[ERROR] fds_log received an invalid level: %d\n", (int)level);
            fflush(stderr);
            return;
        }
        if (fds_log_level_rank(level) < fds_log_level_rank(g_state.min_level))
            return;

        if (!fmt)
        {
            fputs("[ERROR] fds_log received a NULL format string\n", stderr);
            fflush(stderr);
            if (level == FFATAL)
                exit(69);
            return;
        }

        FILE *stream = (level == FERROR || level == FFATAL || level == FDEBUG)
                           ? stderr
                           : stdout;

        time_t now = time(NULL);
        struct tm time_info = {0};
#ifdef _WIN32
        (void)localtime_s(&time_info, &now);
#else
        (void)localtime_r(&now, &time_info);
#endif

        va_list args;
        va_start(args, fmt);
        fds_log_write(stream, fds_should_use_color(stream), level,
                      file, line, func, fmt, args, &time_info);

        if (g_state.log_file)
        {
            fds_log_write(g_state.log_file, false, level,
                          file, line, func, fmt, args, &time_info);
        }
        va_end(args);

        if (level == FFATAL)
            exit(69);
    }

    void fds_log_set_level(fds_log_level level)
    {
        if (level < FINFO || level > FFATAL)
            return;
        g_state.min_level = level;
    }

    bool fds_log_set_file(const char *path)
    {
        if (path && !path[0])
            return false;

        if (!path)
        {
            if (g_state.log_file)
            {
                fclose(g_state.log_file);
                g_state.log_file = NULL;
            }
            return true;
        }

        /* Open first so a failed switch does not discard the current log file. */
        FILE *new_file = fopen(path, "w");
        if (!new_file)
        {
            fds_log(FERROR, "failed to open log file: %s", path);
            return false;
        }

        if (g_state.log_file)
            fclose(g_state.log_file);
        g_state.log_file = new_file;
        return true;
    }

    // ================================================================================================================

    // Console utility functions Start
    // ================================================================================================================

#ifdef _WIN32
    wchar_t *fds_internal_utf8_to_utf16(const char *utf8_str)
    {
        if (!utf8_str)
            return NULL;

        GrowingArena *arena = fds_internal_arena_get();
        if (!arena)
            return NULL;

        int len = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, NULL, 0);
        if (len <= 0 || (usize)len > SIZE_MAX / sizeof(wchar_t))
            return NULL;

        GrowingArenaMark mark = growing_arena_mark(arena);
        wchar_t *wstr = (wchar_t *)growing_arena_alloc_array(
            arena, (usize)len, sizeof(wchar_t));
        if (!wstr)
            return NULL;

        int converted = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, wstr, len);
        if (converted != len)
        {
            growing_arena_restore(arena, mark);
            return NULL;
        }
        return wstr;
    }

    char *fds_internal_utf16_to_utf8(const wchar_t *utf16_str)
    {
        if (!utf16_str)
            return NULL;

        GrowingArena *arena = fds_internal_arena_get();
        if (!arena)
            return NULL;

        int len = WideCharToMultiByte(CP_UTF8, 0, utf16_str, -1, NULL, 0, NULL, NULL);
        if (len <= 0)
            return NULL;

        GrowingArenaMark mark = growing_arena_mark(arena);
        char *str = (char *)growing_arena_alloc(arena, (usize)len);
        if (!str)
            return NULL;

        int converted = WideCharToMultiByte(CP_UTF8, 0, utf16_str, -1, str, len, NULL, NULL);
        if (converted != len)
        {
            growing_arena_restore(arena, mark);
            return NULL;
        }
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

#ifndef _WIN32
    /* Serialize FDS fork/pipe setup so a concurrently spawned FDS child does not
     * inherit another FDS process' pipe ends before FD_CLOEXEC takes effect. */
    static pthread_mutex_t fds_spawn_mutex = PTHREAD_MUTEX_INITIALIZER;

    static bool fds_pipe_cloexec_posix(s32 pipe_fds[2])
    {
        if (pipe(pipe_fds) != 0)
            return false;

        for (s32 i = 0; i < 2; ++i)
        {
            s32 flags = fcntl(pipe_fds[i], F_GETFD, 0);
            if (flags == -1 || fcntl(pipe_fds[i], F_SETFD, flags | FD_CLOEXEC) == -1)
            {
                close(pipe_fds[0]);
                close(pipe_fds[1]);
                pipe_fds[0] = -1;
                pipe_fds[1] = -1;
                return false;
            }
        }
        return true;
    }

    static bool fds_proc_set_nonblock_posix(s32 fd)
    {
        s32 flags = fcntl(fd, F_GETFL, 0);
        return flags != -1 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1;
    }

    /* write(2) to a closed pipe raises SIGPIPE. Keep that signal local to this
     * write and consume only the newly generated pending signal on EPIPE. */
    static ssize_t fds_write_no_sigpipe_posix(s32 fd, const void *data, usize size)
    {
        sigset_t set, old_set, pending;
        sigemptyset(&set);
        sigaddset(&set, SIGPIPE);

        s32 mask_rc = pthread_sigmask(SIG_BLOCK, &set, &old_set);
        if (mask_rc != 0)
        {
            errno = mask_rc;
            return -1;
        }

        bool was_pending = false;
        if (sigpending(&pending) == 0)
            was_pending = sigismember(&pending, SIGPIPE) == 1;

        ssize_t result;
        do
        {
            result = write(fd, data, size);
        } while (result == -1 && errno == EINTR);

        s32 saved_errno = errno;
        if (result == -1 && saved_errno == EPIPE && !was_pending)
        {
            struct timespec zero_timeout = {0, 0};
            while (sigtimedwait(&set, NULL, &zero_timeout) == -1 && errno == EINTR)
            {
            }
        }

        s32 restore_rc = pthread_sigmask(SIG_SETMASK, &old_set, NULL);
        if (restore_rc != 0 && result >= 0)
        {
            errno = restore_rc;
            return -1;
        }
        errno = saved_errno;
        return result;
    }
#endif // !_WIN32: POSIX process helpers


    bool fds_append_pipe_data(char **buffer, usize *len, usize *cap,
                              const char *chunk, usize chunk_size)
    {
        if (!buffer || !len || !cap || (chunk_size > 0 && !chunk) ||
            (*cap > 0 && !*buffer) ||
            (*buffer && (*cap == 0 || *len >= *cap)) || *len > *cap)
        {
            fds_log(FERROR, "Invalid process pipe buffer state");
            return false;
        }
        if (chunk_size == 0)
        {
            if (*buffer)
                (*buffer)[*len] = '\0';
            return true;
        }

        usize needed;
        if (!safe_add(*len, chunk_size, &needed) ||
            !safe_add(needed, 1, &needed))
        {
            fds_log(FERROR, "Process pipe output size overflow");
            return false;
        }

        if (*cap < needed)
        {
            usize new_cap = *cap ? *cap : 1024;
            while (new_cap < needed)
            {
                if (new_cap > SIZE_MAX / 2)
                {
                    new_cap = needed;
                    break;
                }
                new_cap *= 2;
            }

            char *new_buf = (char *)FDS_REALLOC(*buffer, new_cap);
            if (!new_buf)
            {
                fds_log(FERROR, "Out of memory while collecting process output");
                return false;
            }
            *buffer = new_buf;
            *cap = new_cap;
        }

        memcpy(*buffer + *len, chunk, chunk_size);
        *len += chunk_size;
        (*buffer)[*len] = '\0';
        return true;
    }

    void fds_cmd_result_free(fds_cmd_result *res)
    {
        if (!res)
            return;
        if (res->stdout_data)
            FDS_FREE(res->stdout_data);
        if (res->stderr_data)
            FDS_FREE(res->stderr_data);
        res->stdout_data = NULL;
        res->stderr_data = NULL;
        res->stderr_len = 0;
        res->stdout_len = 0;
        res->exit_code = -1;
        res->success = false;
    }

    fds_cmd_result fds_cmd_run_ext(const char *cmd_utf8)
    {
        fds_cmd_result res = zero;
        res.exit_code = -1;
        if (!cmd_utf8)
            return res;
        // Initialize the buffers with empty strings so printf calls are always safe.
        res.stdout_data = (char *)FDS_CALLOC(1, 1);
        res.stderr_data = (char *)FDS_CALLOC(1, 1);

        usize out_cap = res.stdout_data ? 1 : 0;
        usize err_cap = res.stderr_data ? 1 : 0;
        bool out_capture_ok = true;
        bool err_capture_ok = true;

#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        SECURITY_ATTRIBUTES sa = zero;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;

        HANDLE out_rd, out_wr, err_rd, err_wr;
        // Create pipes for stdout and stderr
        if (!CreatePipe(&out_rd, &out_wr, &sa, 0))
            return res;
        if (!CreatePipe(&err_rd, &err_wr, &sa, 0))
        {
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            return res;
        }
        if (!SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0))
        {
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return res;
        }

        if (!SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0))
        {
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return res;
        }

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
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
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return res;
        }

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
                    if (out_capture_ok &&
                        !fds_append_pipe_data(&res.stdout_data, &res.stdout_len,
                                              &out_cap, chunk, bytes_read))
                        out_capture_ok = false;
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
                    if (err_capture_ok &&
                        !fds_append_pipe_data(&res.stderr_data, &res.stderr_len,
                                              &err_cap, chunk, bytes_read))
                        err_capture_ok = false;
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
        s32 out_pipe[2] = {-1, -1};
        s32 err_pipe[2] = {-1, -1};
        pthread_mutex_lock(&fds_spawn_mutex);
        if (!fds_pipe_cloexec_posix(out_pipe) || !fds_pipe_cloexec_posix(err_pipe))
        {
            pthread_mutex_unlock(&fds_spawn_mutex);
            if (out_pipe[0] >= 0) close(out_pipe[0]);
            if (out_pipe[1] >= 0) close(out_pipe[1]);
            if (err_pipe[0] >= 0) close(err_pipe[0]);
            if (err_pipe[1] >= 0) close(err_pipe[1]);
            return res;
        }

        pid_t pid = fork();
        if (pid < 0)
        {
            pthread_mutex_unlock(&fds_spawn_mutex);
            close(out_pipe[0]);
            close(out_pipe[1]);
            close(err_pipe[0]);
            close(err_pipe[1]);
            return res;
        }

        if (pid == 0)
        {
            if (dup2(out_pipe[1], STDOUT_FILENO) == -1 ||
                dup2(err_pipe[1], STDERR_FILENO) == -1)
                _exit(126);
            close(out_pipe[0]);
            close(out_pipe[1]);
            close(err_pipe[0]);
            close(err_pipe[1]);
            execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
            _exit(127);
        }

        pthread_mutex_unlock(&fds_spawn_mutex);
        close(out_pipe[1]);
        close(err_pipe[1]);
        res.success = true;
        if (!fds_proc_set_nonblock_posix(out_pipe[0]) ||
            !fds_proc_set_nonblock_posix(err_pipe[0]))
        {
            kill(pid, SIGKILL);
            close(out_pipe[0]);
            close(err_pipe[0]);
            s32 status = 0;
            while (waitpid(pid, &status, 0) == -1 && errno == EINTR)
            {
            }
            res.success = false;
            return res;
        }

        struct pollfd pfd[2];
        pfd[0].fd = out_pipe[0];
        pfd[0].events = POLLIN;
        pfd[0].revents = 0;
        pfd[1].fd = err_pipe[0];
        pfd[1].events = POLLIN;
        pfd[1].revents = 0;

        while (pfd[0].fd != -1 || pfd[1].fd != -1)
        {
            s32 poll_rc = poll(pfd, 2, -1);
            if (poll_rc < 0)
            {
                if (errno == EINTR)
                    continue;
                kill(pid, SIGKILL);
                break;
            }

            char chunk[4096];
            for (s32 i = 0; i < 2; ++i)
            {
                if (pfd[i].fd == -1 ||
                    !(pfd[i].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)))
                    continue;

                for (;;)
                {
                    ssize_t bytes = read(pfd[i].fd, chunk, sizeof(chunk));
                    if (bytes > 0)
                    {
                        if (i == 0)
                        {
                            if (out_capture_ok &&
                                !fds_append_pipe_data(&res.stdout_data, &res.stdout_len,
                                                      &out_cap, chunk, (usize)bytes))
                                out_capture_ok = false;
                        }
                        else if (err_capture_ok &&
                                 !fds_append_pipe_data(&res.stderr_data, &res.stderr_len,
                                                       &err_cap, chunk, (usize)bytes))
                        {
                            err_capture_ok = false;
                        }
                        continue;
                    }
                    if (bytes == 0)
                    {
                        close(pfd[i].fd);
                        pfd[i].fd = -1;
                        break;
                    }
                    if (errno == EINTR)
                        continue;
                    if (errno == EAGAIN || errno == EWOULDBLOCK)
                    {
                        if (pfd[i].revents & (POLLHUP | POLLERR | POLLNVAL))
                        {
                            close(pfd[i].fd);
                            pfd[i].fd = -1;
                        }
                        break;
                    }
                    close(pfd[i].fd);
                    pfd[i].fd = -1;
                    break;
                }
            }
        }

        if (pfd[0].fd != -1) close(pfd[0].fd);
        if (pfd[1].fd != -1) close(pfd[1].fd);

        s32 status = 0;
        pid_t waited;
        do
        {
            waited = waitpid(pid, &status, 0);
        } while (waited == -1 && errno == EINTR);
        if (waited == pid)
        {
            if (WIFEXITED(status))
                res.exit_code = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                res.exit_code = -WTERMSIG(status);
            else
                res.exit_code = -1;
        }
        else
        {
            res.exit_code = -1;
        }
#endif

        if (!res.stdout_data)
            res.stdout_data = (char *)FDS_CALLOC(1, 1);
        if (!res.stderr_data)
            res.stderr_data = (char *)FDS_CALLOC(1, 1);
        if (!out_capture_ok || !err_capture_ok || !res.stdout_data || !res.stderr_data)
            res.success = false;

        return res;
    }
    bool fds_run_cmd(const FdsCmd *cmd, fds_cmd_result *out)
    {
        if (!cmd || !out)
            return false;

        char *line = fds_cmd_render(cmd);
        if (!line)
            return false;

        *out = fds_cmd_run_ext(line);
        FDS_FREE(line);
        return true;
    }
    s32 fds_cmd_run_Simp(const char *cmd_utf8, char **out_output)
    {
        if (out_output)
            *out_output = NULL;
        if (!cmd_utf8)
            return -1;
        FILE *pipe = NULL;

#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
            return -1;

        // "rt" - read text mode ( \r\n у \n)
        pipe = _wpopen(wcmd, L"rt");
#else
        // Coordinate with the other FDS fork paths so an in-progress FDS pipe
        // setup cannot be inherited by this popen child.
        pthread_mutex_lock(&fds_spawn_mutex);
        pipe = popen(cmd_utf8, "r");
        pthread_mutex_unlock(&fds_spawn_mutex);
#endif

        if (!pipe)
        {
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
            bool capture_ok = buffer != NULL;
            if (buffer)
                buffer[0] = '\0';

            char chunk[256];
            // Always drain the pipe, even if output allocation fails, otherwise
            // pclose() can deadlock while the child is blocked on a full pipe.
            while (fgets(chunk, sizeof(chunk), pipe) != NULL)
            {
                if (!capture_ok)
                    continue;

                usize chunk_len = strlen(chunk);
                usize needed;
                if (!safe_add(size, chunk_len, &needed) ||
                    !safe_add(needed, 1, &needed))
                {
                    capture_ok = false;
                    continue;
                }

                if (needed > capacity)
                {
                    usize new_capacity = capacity;
                    while (new_capacity < needed)
                    {
                        if (new_capacity > SIZE_MAX / 2)
                        {
                            new_capacity = needed;
                            break;
                        }
                        new_capacity *= 2;
                    }
                    char *new_buf = (char *)FDS_REALLOC(buffer, new_capacity);
                    if (!new_buf)
                    {
                        capture_ok = false;
                        continue;
                    }
                    buffer = new_buf;
                    capacity = new_capacity;
                }

                memcpy(buffer + size, chunk, chunk_len);
                size += chunk_len;
                buffer[size] = '\0';
            }

            if (capture_ok)
                *out_output = buffer;
            else
                FDS_FREE(buffer);
        }
        else
        {
            char dump[256];
            while (fgets(dump, sizeof(dump), pipe) != NULL)
            {
            }
        }
// Close pipe and return the exit code of the command. On Windows, _pclose returns the exit code directly. On POSIX, pclose returns a status that needs to be unpacked using WEXITSTATUS.
#ifdef _WIN32
        return _pclose(pipe);
#else
        // pclose на POSIX
        s32 status = pclose(pipe);
        if (status == -1)
            return -1;
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    }

    // ============================================================================
    // Async / Non-blocking FdsProc implementation
    // ============================================================================

#ifndef _WIN32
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
        if (!cmd_utf8 || !cmd_utf8[0] ||
            (io_mode != FDS_PROC_PIPE && io_mode != FDS_PROC_INHERIT))
            return proc;

#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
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
            return proc;
        }
        if (!SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0))
        {
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            return proc;
        }

        if (!CreatePipe(&out_rd, &out_wr, &sa, 0))
        {
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            return proc;
        }
        if (!SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0))
        {
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            return proc;
        }

        if (!CreatePipe(&err_rd, &err_wr, &sa, 0))
        {
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            return proc;
        }
        if (!SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0))
        {
            CloseHandle(in_rd);
            CloseHandle(in_wr);
            CloseHandle(out_rd);
            CloseHandle(out_wr);
            CloseHandle(err_rd);
            CloseHandle(err_wr);
            return proc;
        }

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
            pthread_mutex_lock(&fds_spawn_mutex);
            pid_t pid = fork();
            if (pid != 0)
                pthread_mutex_unlock(&fds_spawn_mutex);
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

        s32 in_pipe[2] = {-1, -1};
        s32 out_pipe[2] = {-1, -1};
        s32 err_pipe[2] = {-1, -1};
        pthread_mutex_lock(&fds_spawn_mutex);
        bool pipes_ok = fds_pipe_cloexec_posix(in_pipe) &&
                        fds_pipe_cloexec_posix(out_pipe) &&
                        fds_pipe_cloexec_posix(err_pipe);
        if (!pipes_ok)
        {
            pthread_mutex_unlock(&fds_spawn_mutex);
            if (in_pipe[0] >= 0) close(in_pipe[0]);
            if (in_pipe[1] >= 0) close(in_pipe[1]);
            if (out_pipe[0] >= 0) close(out_pipe[0]);
            if (out_pipe[1] >= 0) close(out_pipe[1]);
            if (err_pipe[0] >= 0) close(err_pipe[0]);
            if (err_pipe[1] >= 0) close(err_pipe[1]);
            return proc;
        }

        pid_t pid = fork();
        if (pid != 0)
            pthread_mutex_unlock(&fds_spawn_mutex);
        if (pid < 0)
        {
            close(in_pipe[0]); close(in_pipe[1]);
            close(out_pipe[0]); close(out_pipe[1]);
            close(err_pipe[0]); close(err_pipe[1]);
            return proc;
        }

        if (pid == 0)
        {
            if (dup2(in_pipe[0], STDIN_FILENO) == -1 ||
                dup2(out_pipe[1], STDOUT_FILENO) == -1 ||
                dup2(err_pipe[1], STDERR_FILENO) == -1)
                _exit(126);

            close(in_pipe[0]); close(in_pipe[1]);
            close(out_pipe[0]); close(out_pipe[1]);
            close(err_pipe[0]); close(err_pipe[1]);
            execl("/bin/sh", "sh", "-c", cmd_utf8, (char *)NULL);
            _exit(127);
        }

        close(in_pipe[0]);
        close(out_pipe[1]);
        close(err_pipe[1]);

        if (!fds_proc_set_nonblock_posix(in_pipe[1]) ||
            !fds_proc_set_nonblock_posix(out_pipe[0]) ||
            !fds_proc_set_nonblock_posix(err_pipe[0]))
        {
            kill(pid, SIGKILL);
            close(in_pipe[1]);
            close(out_pipe[0]);
            close(err_pipe[0]);
            s32 status = 0;
            while (waitpid(pid, &status, 0) == -1 && errno == EINTR)
            {
            }
            return proc;
        }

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

    FdsProc fds_proc_start_sa_ex(const FdsCmd *cmd, FdsProcIOMode io_mode)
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

    FdsProc fds_proc_start_sa(const FdsCmd *cmd)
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
        if (wait_res != WAIT_OBJECT_0)
        {
            proc->exit_code = -1;
            proc->exited = true;
            return false;
        }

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

        usize write_size = size;
#ifdef SSIZE_MAX
        if (write_size > (usize)SSIZE_MAX)
            write_size = (usize)SSIZE_MAX;
#endif
        ssize_t n = fds_write_no_sigpipe_posix(fd, data, write_size);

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
                s32 poll_rc = poll(&pfd, 1, 50);
                if (poll_rc < 0 && errno != EINTR)
                    return false;
                if (poll_rc > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)))
                {
                    fds_proc_close_stdin(proc);
                    return false;
                }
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
        if (WaitForSingleObject((HANDLE)proc->process_handle, INFINITE) != WAIT_OBJECT_0)
        {
            proc->exit_code = -1;
            return -1;
        }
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

    static bool fds_procs_reserve(FdsProcs *procs, usize needed)
    {
        if (!procs || procs->count > procs->capacity ||
            (procs->capacity == 0 && procs->items) ||
            (procs->capacity > 0 && !procs->items))
        {
            fds_log(FERROR, "Invalid FdsProcs storage");
            return false;
        }
        if (needed <= procs->capacity)
            return true;
        if (needed > SIZE_MAX / sizeof(FdsProc))
        {
            fds_log(FERROR, "FdsProcs allocation size overflow");
            return false;
        }

        usize new_cap = procs->capacity ? procs->capacity : 4;
        while (new_cap < needed)
        {
            if (new_cap > SIZE_MAX / 2)
            {
                new_cap = needed;
                break;
            }
            new_cap *= 2;
        }
        if (new_cap > SIZE_MAX / sizeof(FdsProc))
        {
            fds_log(FERROR, "FdsProcs allocation size overflow");
            return false;
        }

        FdsProc *new_items =
            (FdsProc *)FDS_REALLOC(procs->items, new_cap * sizeof(FdsProc));
        if (!new_items)
        {
            fds_log(FERROR, "Out of memory while growing FdsProcs");
            return false;
        }
        procs->items = new_items;
        procs->capacity = new_cap;
        return true;
    }

    bool fds_procs_push(FdsProcs *procs, FdsProc proc)
    {
        if (!procs || !proc.is_valid || procs->count == SIZE_MAX)
            return false;
        if (!fds_procs_reserve(procs, procs->count + 1))
            return false;

        procs->items[procs->count++] = proc;
        return true;
    }

    bool fds_procs_start_ex(FdsProcs *procs, const char *cmd_utf8,
                            FdsProcIOMode io_mode)
    {
        if (!procs || procs->count == SIZE_MAX ||
            !fds_procs_reserve(procs, procs->count + 1))
            return false;

        FdsProc proc = fds_proc_start_ex(cmd_utf8, io_mode);
        if (!proc.is_valid)
            return false;

        procs->items[procs->count++] = proc;
        return true;
    }

    bool fds_procs_start_sa_ex(FdsProcs *procs, const FdsCmd *cmd,
                               FdsProcIOMode io_mode)
    {
        if (!procs || !cmd || procs->count == SIZE_MAX ||
            !fds_procs_reserve(procs, procs->count + 1))
            return false;

        FdsProc proc = fds_proc_start_sa_ex(cmd, io_mode);
        if (!proc.is_valid)
            return false;

        procs->items[procs->count++] = proc;
        return true;
    }

    bool fds_procs_start(FdsProcs *procs, const char *cmd_utf8)
    {
        return fds_procs_start_ex(procs, cmd_utf8, FDS_PROC_PIPE);
    }

    bool fds_procs_start_sa(FdsProcs *procs, const FdsCmd *cmd)
    {
        return fds_procs_start_sa_ex(procs, cmd, FDS_PROC_PIPE);
    }

    usize fds_procs_active_count(FdsProcs *procs)
    {
        if (!procs || (procs->count > 0 && !procs->items) ||
            procs->count > procs->capacity)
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
        if (!procs || (procs->count > 0 && !procs->items) ||
            procs->count > procs->capacity)
            return false;
        if (procs->count == 0)
            return true;

        for (usize i = 0; i < procs->count; i++)
        {
            if (procs->items[i].is_valid)
                fds_proc_close_stdin(&procs->items[i]);
        }

        char chunk[4096];
        for (;;)
        {
            bool any_active = false;
            bool any_data = false;

            for (usize i = 0; i < procs->count; i++)
            {
                FdsProc *proc = &procs->items[i];
                if (!proc->is_valid)
                    continue;

                if (proc->stdout_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stdout(proc, chunk, sizeof(chunk));
                        if (n <= 0)
                            break;
                        any_data = true;
                    }
                }
                if (proc->stderr_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stderr(proc, chunk, sizeof(chunk));
                        if (n <= 0)
                            break;
                        any_data = true;
                    }
                }

                if (fds_proc_is_running(proc) || proc->stdout_open || proc->stderr_open)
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
            if (!procs->items[i].is_valid || fds_proc_wait(&procs->items[i]) != 0)
                all_ok = false;
        }
        return all_ok;
    }

    isize fds_procs_wait_any(FdsProcs *procs)
    {
        if (!procs || procs->count == 0 || !procs->items ||
            procs->count > procs->capacity)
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
        if (!procs || (procs->count > 0 && !procs->items) ||
            procs->count > procs->capacity)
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
        if (procs->items && procs->count <= procs->capacity)
        {
            for (usize i = 0; i < procs->count; i++)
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
        if (!proc || !proc->is_valid)
            return res;

        res.stdout_data = (char *)FDS_CALLOC(1, 1);
        res.stderr_data = (char *)FDS_CALLOC(1, 1);
        usize out_cap = res.stdout_data ? 1 : 0;
        usize err_cap = res.stderr_data ? 1 : 0;
        bool out_capture_ok = true;
        bool err_capture_ok = true;
        res.success = true;

        /* A child may wait for EOF on stdin (for example, `cat`). */
        fds_proc_close_stdin(proc);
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
                        if (out_capture_ok &&
                            !fds_append_pipe_data(&res.stdout_data, &res.stdout_len,
                                                  &out_cap, chunk, (usize)n))
                            out_capture_ok = false;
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
                        if (err_capture_ok &&
                            !fds_append_pipe_data(&res.stderr_data, &res.stderr_len,
                                                  &err_cap, chunk, (usize)n))
                            err_capture_ok = false;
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
        if (!res.stdout_data)
            res.stdout_data = (char *)FDS_CALLOC(1, 1);
        if (!res.stderr_data)
            res.stderr_data = (char *)FDS_CALLOC(1, 1);
        res.success = out_capture_ok && err_capture_ok &&
                      res.stdout_data && res.stderr_data;
        return res;
    }

    bool fds_procs_wait_results(FdsProcs *procs, fds_cmd_result *out_results)
    {
        if (!procs || (procs->count > 0 && !procs->items) ||
            procs->count > procs->capacity)
            return false;
        if (procs->count == 0)
            return true;
        if (!out_results)
            return fds_procs_wait(procs);

        if (procs->count > SIZE_MAX / (2 * sizeof(usize)) ||
            procs->count > SIZE_MAX / sizeof(*out_results))
        {
            fds_log(FERROR, "FdsProcs result array size overflow");
            return false;
        }

        usize caps_count = procs->count * 2;
        usize *caps = (usize *)FDS_MALLOC(caps_count * sizeof(usize));
        if (!caps)
        {
            fds_log(FERROR, "Out of memory while allocating process result capacities");
            return false;
        }
        usize *out_caps = caps;
        usize *err_caps = caps + procs->count;

        memset(out_results, 0, procs->count * sizeof(*out_results));
        for (usize i = 0; i < procs->count; i++)
            out_results[i].exit_code = -1;

        for (usize i = 0; i < procs->count; i++)
        {
            out_results[i].stdout_data = (char *)FDS_CALLOC(1, 1);
            out_results[i].stderr_data = (char *)FDS_CALLOC(1, 1);
            if (!out_results[i].stdout_data || !out_results[i].stderr_data)
            {
                for (usize j = 0; j < procs->count; j++)
                    fds_cmd_result_free(&out_results[j]);
                FDS_FREE(caps);
                fds_log(FERROR, "Out of memory while initializing process results");
                return false;
            }
            out_results[i].success = procs->items[i].is_valid;
            out_caps[i] = 1;
            err_caps[i] = 1;
        }

        for (usize i = 0; i < procs->count; i++)
        {
            if (procs->items[i].is_valid)
                fds_proc_close_stdin(&procs->items[i]);
        }

        char chunk[4096];
        for (;;)
        {
            bool any_active = false;
            bool any_data = false;

            for (usize i = 0; i < procs->count; i++)
            {
                FdsProc *proc = &procs->items[i];
                if (!proc->is_valid)
                    continue;

                if (proc->stdout_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stdout(proc, chunk, sizeof(chunk));
                        if (n <= 0)
                            break;
                        if (out_caps[i] &&
                            !fds_append_pipe_data(&out_results[i].stdout_data,
                                                  &out_results[i].stdout_len,
                                                  &out_caps[i], chunk, (usize)n))
                        {
                            out_caps[i] = 0;
                            out_results[i].success = false;
                        }
                        any_data = true;
                    }
                }

                if (proc->stderr_open)
                {
                    for (;;)
                    {
                        isize n = fds_proc_read_stderr(proc, chunk, sizeof(chunk));
                        if (n <= 0)
                            break;
                        if (err_caps[i] &&
                            !fds_append_pipe_data(&out_results[i].stderr_data,
                                                  &out_results[i].stderr_len,
                                                  &err_caps[i], chunk, (usize)n))
                        {
                            err_caps[i] = 0;
                            out_results[i].success = false;
                        }
                        any_data = true;
                    }
                }

                if (fds_proc_is_running(proc) || proc->stdout_open || proc->stderr_open)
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
            if (!out_results[i].success || out_results[i].exit_code != 0)
                all_ok = false;
        }

        FDS_FREE(caps);
        return all_ok;
    }

    static bool fds_procs_pool_valid(const FdsProcsPool *pool)
    {
        return pool && pool->max_parallel > 0 &&
               pool->count <= pool->capacity &&
               (pool->capacity == 0 ? pool->items == NULL : pool->items != NULL);
    }

    static bool fds_procs_pool_reserve(FdsProcsPool *pool, usize needed)
    {
        if (!fds_procs_pool_valid(pool) || needed < pool->count)
            return false;
        if (needed <= pool->capacity)
            return true;
        if (needed > SIZE_MAX / sizeof(*pool->items))
            return false;

        usize new_capacity = pool->capacity ? pool->capacity : 8;
        while (new_capacity < needed)
        {
            if (new_capacity > SIZE_MAX / 2)
            {
                new_capacity = needed;
                break;
            }
            new_capacity *= 2;
        }
        if (new_capacity > SIZE_MAX / sizeof(*pool->items))
            return false;

        FdsProcTask *items = (FdsProcTask *)FDS_REALLOC(
            pool->items, new_capacity * sizeof(*pool->items));
        if (!items)
            return false;
        pool->items = items;
        pool->capacity = new_capacity;
        return true;
    }

    bool fds_procs_pool_init(FdsProcsPool *pool, usize max_parallel)
    {
        if (!pool)
            return false;
        *pool = (FdsProcsPool)zero;
        if (max_parallel == 0)
        {
            s32 cpu_count = fds_cpu_count();
            max_parallel = cpu_count > 0 ? (usize)cpu_count : 1;
        }
        pool->max_parallel = max_parallel;
        return true;
    }

    static bool fds_procs_pool_submit_owned(FdsProcsPool *pool, char *command_line)
    {
        if (!command_line)
            return false;
        if (!fds_procs_pool_valid(pool) || pool->cancelled ||
            pool->count == SIZE_MAX ||
            !fds_procs_pool_reserve(pool, pool->count + 1))
        {
            FDS_FREE(command_line);
            return false;
        }

        FdsProcTask task = zero;
        task.command_line = command_line;
        task.result.exit_code = -1;
        task.state = FDS_PROC_TASK_QUEUED;
        pool->items[pool->count++] = task;
        return true;
    }

    bool fds_procs_pool_submit(FdsProcsPool *pool, const char *cmd_utf8)
    {
        if (!cmd_utf8 || !cmd_utf8[0])
            return false;
        return fds_procs_pool_submit_owned(pool, fds_strdup(cmd_utf8));
    }

    bool fds_procs_pool_submit_sa(FdsProcsPool *pool, const FdsCmd *cmd)
    {
        if (!cmd)
            return false;
        return fds_procs_pool_submit_owned(pool, fds_cmd_render(cmd));
    }

    static void fds_procs_pool_start_queued(FdsProcsPool *pool)
    {
        for (usize i = 0; i < pool->count && pool->running_count < pool->max_parallel; ++i)
        {
            FdsProcTask *task = &pool->items[i];
            if (task->state != FDS_PROC_TASK_QUEUED)
                continue;

            FdsProc proc = fds_proc_start_ex(task->command_line, FDS_PROC_PIPE);
            FDS_FREE(task->command_line);
            task->command_line = NULL;
            if (!proc.is_valid)
            {
                task->state = FDS_PROC_TASK_START_FAILED;
                task->result.exit_code = -1;
                task->result.success = false;
                pool->completed_count++;
                continue;
            }

            task->proc = proc;
            task->state = FDS_PROC_TASK_RUNNING;
            task->result.stdout_data = (char *)FDS_CALLOC(1, 1);
            task->result.stderr_data = (char *)FDS_CALLOC(1, 1);
            task->stdout_capacity = task->result.stdout_data ? 1 : 0;
            task->stderr_capacity = task->result.stderr_data ? 1 : 0;
            task->capture_ok = task->result.stdout_data && task->result.stderr_data;
            task->result.success = task->capture_ok;
            /* Pool tasks do not expose stdin; EOF prevents commands waiting forever. */
            fds_proc_close_stdin(&task->proc);
            pool->running_count++;
        }
    }

    static void fds_procs_pool_capture_stream(FdsProcTask *task, bool is_stdout,
                                              char *chunk, usize chunk_size)
    {
        char **buffer = is_stdout ? &task->result.stdout_data : &task->result.stderr_data;
        usize *length = is_stdout ? &task->result.stdout_len : &task->result.stderr_len;
        usize *capacity = is_stdout ? &task->stdout_capacity : &task->stderr_capacity;
        if (!task->capture_ok || !*buffer)
            return;
        if (!fds_append_pipe_data(buffer, length, capacity, chunk, chunk_size))
            task->capture_ok = false;
    }

    usize fds_procs_pool_update(FdsProcsPool *pool)
    {
        if (!fds_procs_pool_valid(pool))
            return 0;

        usize completed_before = pool->completed_count;
        fds_procs_pool_start_queued(pool);
        char chunk[4096];

        for (usize i = 0; i < pool->count; ++i)
        {
            FdsProcTask *task = &pool->items[i];
            if (task->state != FDS_PROC_TASK_RUNNING)
                continue;

            if (task->proc.stdout_open)
            {
                usize drained = 0;
                while (drained < 64 * KB)
                {
                    usize request = sizeof(chunk);
                    if (request > 64 * KB - drained)
                        request = 64 * KB - drained;
                    isize n = fds_proc_read_stdout(&task->proc, chunk, request);
                    if (n <= 0)
                        break;
                    fds_procs_pool_capture_stream(task, true, chunk, (usize)n);
                    drained += (usize)n;
                }
            }
            if (task->proc.stderr_open)
            {
                usize drained = 0;
                while (drained < 64 * KB)
                {
                    usize request = sizeof(chunk);
                    if (request > 64 * KB - drained)
                        request = 64 * KB - drained;
                    isize n = fds_proc_read_stderr(&task->proc, chunk, request);
                    if (n <= 0)
                        break;
                    fds_procs_pool_capture_stream(task, false, chunk, (usize)n);
                    drained += (usize)n;
                }
            }

            bool running = fds_proc_is_running(&task->proc);
            if (!running && !task->proc.stdout_open && !task->proc.stderr_open)
            {
                task->result.exit_code = task->proc.exit_code;
                task->result.success = task->capture_ok &&
                                        task->result.stdout_data &&
                                        task->result.stderr_data;
                fds_proc_close(&task->proc);
                task->state = FDS_PROC_TASK_DONE;
                pool->running_count--;
                pool->completed_count++;
            }
        }

        /* Refill slots released by tasks completed in this update. */
        fds_procs_pool_start_queued(pool);
        return pool->completed_count - completed_before;
    }

    bool fds_procs_pool_is_done(const FdsProcsPool *pool)
    {
        return fds_procs_pool_valid(pool) &&
               pool->completed_count == pool->count && pool->running_count == 0;
    }

    bool fds_procs_pool_wait(FdsProcsPool *pool)
    {
        if (!fds_procs_pool_valid(pool))
            return false;
        while (!fds_procs_pool_is_done(pool))
        {
            fds_procs_pool_update(pool);
            if (!fds_procs_pool_is_done(pool))
                fds_sleep_ms(1);
        }

        bool all_ok = !pool->cancelled;
        for (usize i = 0; i < pool->count; ++i)
        {
            const FdsProcTask *task = &pool->items[i];
            if (task->state != FDS_PROC_TASK_DONE || !task->result.success ||
                task->result.exit_code != 0)
                all_ok = false;
        }
        return all_ok;
    }

    FdsProcTaskState fds_procs_pool_task_state(const FdsProcsPool *pool,
                                               usize task_index)
    {
        if (!fds_procs_pool_valid(pool) || task_index >= pool->count)
            return FDS_PROC_TASK_INVALID;
        return pool->items[task_index].state;
    }

    const fds_cmd_result *fds_procs_pool_result(const FdsProcsPool *pool,
                                                usize task_index)
    {
        if (!fds_procs_pool_valid(pool) || task_index >= pool->count)
            return NULL;
        const FdsProcTask *task = &pool->items[task_index];
        if (task->state != FDS_PROC_TASK_DONE &&
            task->state != FDS_PROC_TASK_START_FAILED &&
            task->state != FDS_PROC_TASK_CANCELLED)
            return NULL;
        return &task->result;
    }

    void fds_procs_pool_cancel(FdsProcsPool *pool)
    {
        if (!fds_procs_pool_valid(pool) || pool->cancelled)
            return;
        pool->cancelled = true;

        for (usize i = 0; i < pool->count; ++i)
        {
            FdsProcTask *task = &pool->items[i];
            if (task->state == FDS_PROC_TASK_QUEUED)
            {
                FDS_FREE(task->command_line);
                task->command_line = NULL;
                task->state = FDS_PROC_TASK_CANCELLED;
                task->result.success = false;
                pool->completed_count++;
            }
            else if (task->state == FDS_PROC_TASK_RUNNING)
            {
                (void)fds_proc_kill(&task->proc);
                (void)fds_proc_wait(&task->proc);
                task->result.exit_code = task->proc.exit_code;
                task->result.success = false;
                fds_proc_close(&task->proc);
                task->state = FDS_PROC_TASK_CANCELLED;
                pool->running_count--;
                pool->completed_count++;
            }
        }
    }

    void fds_procs_pool_free(FdsProcsPool *pool)
    {
        if (!pool)
            return;
        if (pool->items && pool->count <= pool->capacity)
        {
            for (usize i = 0; i < pool->count; ++i)
            {
                FdsProcTask *task = &pool->items[i];
                if (task->state == FDS_PROC_TASK_RUNNING && task->proc.is_valid)
                {
                    (void)fds_proc_kill(&task->proc);
                    (void)fds_proc_wait(&task->proc);
                    fds_proc_close(&task->proc);
                }
                FDS_FREE(task->command_line);
                fds_cmd_result_free(&task->result);
            }
        }
        FDS_FREE(pool->items);
        *pool = (FdsProcsPool)zero;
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
        if (!buf || buf_size == 0)
            return;

        if (sv.count > 0 && !sv.data)
        {
            buf[0] = '\0';
            return;
        }

        usize max_copy = buf_size - 1;
        usize n = sv.count < max_copy ? sv.count : max_copy;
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
        if (sv.count == 0 || !sv.data)
            return sv_new();

        usize i = 0;
        while (i < sv.count && isspace((unsigned char)sv.data[i]))
        {
            i += 1;
        }

        return sv_from_parts(sv.data + i, sv.count - i);
    }

    SV sv_trim_right_ext(SV sv)
    {
        if (sv.count == 0 || !sv.data)
            return sv_new();

        usize i = 0;
        while (i < sv.count &&
               isspace((unsigned char)sv.data[sv.count - 1 - i]))
        {
            i += 1;
        }

        return sv_from_parts(sv.data, sv.count - i);
    }

    SV sv_trim_ext(SV sv) { return sv_trim_right_ext(sv_trim_left_ext(sv)); }

    /* Shared file reader. Returned data is owned by FDS and uses fds_free(). */
    static bool fds_file_read_alloc(const char *filepath, char **out_data,
                                    usize *out_size, bool terminate)
    {
        if (!out_data)
            return false;

        *out_data = NULL;
        if (out_size)
            *out_size = 0;
        if (!filepath)
            return false;

        FdsFile file = fds_file_open(filepath, FDS_FILE_READ);
        if (!file.is_valid)
            return false;

        s64 signed_size = fds_file_size(file);
        usize extra = terminate ? 1u : 0u;
        if (signed_size < 0 || (u64)signed_size > (u64)SIZE_MAX - extra)
        {
            fds_file_close(&file);
            return false;
        }

        usize size = (usize)signed_size;
        usize allocation_size = size + extra;
        char *buffer = allocation_size ? (char *)FDS_MALLOC(allocation_size) : NULL;
        if (allocation_size && !buffer)
        {
            fds_file_close(&file);
            return false;
        }

        usize total_read = 0;
        while (total_read < size)
        {
            usize n = fds_file_read(file, buffer + total_read, size - total_read);
            if (n == 0)
                break;
            total_read += n;
        }
        fds_file_close(&file);

        if (total_read != size)
        {
            FDS_FREE(buffer);
            return false;
        }

        if (terminate)
            buffer[size] = '\0';
        *out_data = buffer;
        if (out_size)
            *out_size = size;
        return true;
    }

    bool fds_file_read_bytes(const char *filepath, void **out_buf,
                             usize *out_size)
    {
        if (out_buf)
            *out_buf = NULL;
        if (out_size)
            *out_size = 0;
        if (!filepath || !out_buf || !out_size)
            return false;

        char *data = NULL;
        usize size = 0;
        if (!fds_file_read_alloc(filepath, &data, &size, false))
            return false;
        *out_buf = data;
        *out_size = size;
        return true;
    }

    bool fds_file_write_bytes(const char *filepath, const void *buf, usize size)
    {
        if (!filepath || (size > 0 && !buf))
            return false;

        FdsFile file = fds_file_open(filepath, FDS_FILE_WRITE | FDS_FILE_CREATE);
        if (!file.is_valid)
            return false;

        usize total_written = 0;
        while (total_written < size)
        {
            usize n = fds_file_write(file,
                                     (const unsigned char *)buf + total_written,
                                     size - total_written);
            if (n == 0)
                break;
            total_written += n;
        }
        fds_file_close(&file);
        return total_written == size;
    }

    bool fds_file_append_bytes(const char *filepath, const void *buf, usize size)
    {
        if (!filepath || (size > 0 && !buf))
            return false;
        if (size == 0)
            return true;

        FdsFile file = fds_file_open(filepath, FDS_FILE_WRITE | FDS_FILE_APPEND);
        if (!file.is_valid)
            return false;

        usize total_written = 0;
        while (total_written < size)
        {
            usize n = fds_file_write(file,
                                     (const unsigned char *)buf + total_written,
                                     size - total_written);
            if (n == 0)
                break;
            total_written += n;
        }
        fds_file_close(&file);
        return total_written == size;
    }

    bool fds_read_entire_file(const char *filepath, char **out_data,
                              usize *out_size)
    {
        if (!out_data)
            return false;
        return fds_file_read_alloc(filepath, out_data, out_size, true);
    }

    FdsFile fds_file_open(const char *path, u32 flags)
    {
        FdsFile file = {0};
        if (!path || !*path)
            return file;

        const u32 valid_flags = FDS_FILE_READ | FDS_FILE_WRITE |
                               FDS_FILE_CREATE | FDS_FILE_APPEND;
        if ((flags & ~valid_flags) != 0)
            return file;

        const bool read = (flags & FDS_FILE_READ) != 0;
        const bool write = (flags & FDS_FILE_WRITE) != 0;
        const bool create = (flags & FDS_FILE_CREATE) != 0;
        const bool append = (flags & FDS_FILE_APPEND) != 0;

#ifdef _WIN32
        const wchar_t *mode = L"rb";
#else
        const char *mode = "rb";
#endif
        if (read && write)
        {
            if (create)
#ifdef _WIN32
                mode = L"w+b";
#else
                mode = "w+b";
#endif
            else if (append)
#ifdef _WIN32
                mode = L"a+b";
#else
                mode = "a+b";
#endif
            else
#ifdef _WIN32
                mode = L"r+b";
#else
                mode = "r+b";
#endif
        }
        else if (write)
        {
            if (append)
#ifdef _WIN32
                mode = L"ab";
#else
                mode = "ab";
#endif
            else
#ifdef _WIN32
                mode = L"wb";
#else
                mode = "wb";
#endif
        }
        else if (append)
        {
#ifdef _WIN32
            mode = L"ab";
#else
            mode = "ab";
#endif
        }

#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wide_path = fds_internal_utf8_to_utf16(path);
        if (!wide_path)
            return file;
        FILE *f = _wfopen(wide_path, mode);
#else
        FILE *f = fopen(path, mode);
#endif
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

        s32 std_origin;
        switch (origin)
        {
        case FDS_SEEK_SET:
            std_origin = SEEK_SET;
            break;
        case FDS_SEEK_CUR:
            std_origin = SEEK_CUR;
            break;
        case FDS_SEEK_END:
            std_origin = SEEK_END;
            break;
        default:
            return false;
        }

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
        if (current < 0 || !fds_file_seek(file, 0, FDS_SEEK_END))
            return -1;

        s64 size = fds_file_tell(file);
        if (!fds_file_seek(file, current, FDS_SEEK_SET))
            return -1;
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
        if (!file || !file->is_valid || !magic)
            return false;

        FdsFileHeader header;
        memcpy(header.magic, magic, 4);
        header.version = version;

        usize written = fds_file_write(*file, &header, sizeof(FdsFileHeader));
        return written == sizeof(FdsFileHeader);
    }

    bool fds_file_skip(FdsFile file, s64 bytes_to_skip)
    {
        if (!file.is_valid || bytes_to_skip < 0)
            return false;
        if (bytes_to_skip == 0)
            return true;

        return fds_file_seek(file, bytes_to_skip, FDS_SEEK_CUR);
    }

    bool fds_file_check_magic(FdsFile *file, const char expected_magic[4],
                              u32 min_version)
    {
        if (!file || !file->is_valid || !expected_magic)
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
        usize string_len = strlen(str);
        if (string_len > UINT32_MAX)
            return false;
        u32 len = (u32)string_len;
        if (fds_file_write(file, &len, sizeof(len)) != sizeof(len))
            return false;
        return fds_file_write(file, str, len) == len;
    }

    // Returns a NUL-terminated string allocated with alloc_fn, or NULL on failure.
    // Read into a temporary FDS buffer first: alloc_fn may return arena memory that
    // cannot be freed when a short read or later allocation failure occurs.
    char *fds_file_read_str(FdsFile file, void *(*alloc_fn)(usize))
    {
        if (!alloc_fn)
            return NULL;

        u32 len = 0;
        if (fds_file_read(file, &len, sizeof(len)) != sizeof(len))
            return NULL;

        usize allocation_size;
        if (!safe_add((usize)len, 1, &allocation_size))
            return NULL;

        char *temporary = NULL;
        if (len > 0)
        {
            temporary = (char *)FDS_MALLOC((usize)len);
            if (!temporary)
                return NULL;
            if (fds_file_read(file, temporary, len) != len)
            {
                FDS_FREE(temporary);
                return NULL;
            }
        }

        char *result = (char *)alloc_fn(allocation_size);
        if (!result)
        {
            FDS_FREE(temporary);
            return NULL;
        }
        if (len > 0)
            memcpy(result, temporary, len);
        result[len] = '\0';
        FDS_FREE(temporary);
        return result;
    }

    // FIleIO functions End
    // ================================================================================================================

    // String Array functions Start
    // ================================================================================================================

    static fds_allocator *sa_get_allocator(StringArray *sa);

    static bool sa_state_valid(const StringArray *sa)
    {
        return sa && sa->size <= sa->capacity &&
               ((sa->capacity == 0 && sa->data == NULL) ||
                (sa->capacity > 0 && sa->data != NULL));
    }

    bool sa_pushf(StringArray *sa, const char *fmt, ...)
    {
        if (!sa_state_valid(sa) || !fmt)
            return false;

        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        SB sb = sb_new_a(alloc);
        va_list args;
        va_start(args, fmt);
        fds_sb_vappendf(&sb, fmt, args);
        va_end(args);

        usize len = sb.count;
        usize capacity;
        if (!safe_add(len, 1, &capacity))
        {
            sb_free(&sb);
            return false;
        }
        char *buf = (char *)fds_alloc_a(alloc, capacity);
        if (!buf)
        {
            sb_free(&sb);
            return false;
        }
        if (len > 0 && sb.items)
            memcpy(buf, sb.items, len);
        buf[len] = '\0';
        sb_free(&sb);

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
        if (!sa_state_valid(sa) || (sv.count > 0 && !sv.data))
            return false;

        usize allocation_size;
        if (!safe_add(sv.count, 1, &allocation_size))
            return false;
        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        char *copy = (char *)fds_alloc_a(alloc, allocation_size);
        if (!copy)
            return false;
        if (sa->size == sa->capacity && !sa_grow(sa))
        {
            FDS_FREE(copy);
            return false;
        }
        if (sv.count)
            memcpy(copy, sv.data, sv.count);
        copy[sv.count] = '\0';
        sa->data[sa->size++] = copy;
        return true;
    }
    // Reverse array of pointers in place
    void sa_reverse(StringArray *sa)
    {
        if (!sa_state_valid(sa) || sa->size < 2)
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
        if (!sa_state_valid(sa))
            return;
        for (usize i = 0; i < sa->size; i++)
        {
            if (!sa->data[i])
                continue;
            for (char *p = sa->data[i]; *p; ++p)
                *p = (char)toupper((unsigned char)*p);
        }
    }

    void sa_to_lower(StringArray *sa)
    {
        if (!sa_state_valid(sa))
            return;
        for (usize i = 0; i < sa->size; i++)
        {
            if (!sa->data[i])
                continue;
            for (char *p = sa->data[i]; *p; ++p)
                *p = (char)tolower((unsigned char)*p);
        }
    }

    // Search with a custom comparator
    usize sa_find_custom(const StringArray *sa, const char *needle,
                         s32 (*cmp)(const char *, const char *))
    {
        if (!sa_state_valid(sa) || !needle)
            return SIZE_MAX;
        if (!cmp)
            cmp = strcmp;
        for (usize i = 0; i < sa->size; i++)
        {
            if (sa->data[i] && cmp(sa->data[i], needle) == 0)
                return i;
        }
        return (usize)-1; // or SIZE_MAX
    }

    bool sa_copy(StringArray *dst, const StringArray *src)
    {
        if (!sa_state_valid(dst) || !sa_state_valid(src))
            return false;
        if (dst == src)
            return true;

        // The initial capacity is the same as that of the source, but at least 1
        usize cap = src->size > 0 ? src->size : 1;
        StringArray copy = {0};
        fds_allocator *alloc = dst->allocator ? dst->allocator : fds_allocator_current();
        if (!sa_new_a(&copy, cap, alloc))
            return false;

        for (usize i = 0; i < src->size; i++)
        {
            if (!sa_push(&copy, src->data[i]))
            {
                sa_free(&copy);
                return false;
            }
        }

        /* dst must be zero-initialized or a valid StringArray. Build the copy first,
         * then replace dst atomically with respect to allocation failures. */
        sa_free(dst);
        *dst = copy;
        return true;
    }

    // ------------------------------------------------------------
    // Add all lines from src to dst (dst is already initialized)
    // ------------------------------------------------------------
    bool sa_append_array(StringArray *dst, const StringArray *src)
    {
        if (!sa_state_valid(dst) || !sa_state_valid(src))
            return false;

        /* Capture the original count: dst == src is a valid self-append. */
        usize src_count = src->size;
        usize old_size = dst->size;
        for (usize i = 0; i < src_count; i++)
        {
            if (!sa_push(dst, src->data[i]))
            {
                while (dst->size > old_size)
                    FDS_FREE(dst->data[--dst->size]);
                return false;
            }
        }
        return true;
    }

    // ------------------------------------------------------------
    // Internal function: Creates a new string without trailing spaces
    // ------------------------------------------------------------
    static char *trim_whitespace(fds_allocator *alloc, const char *s)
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
        usize allocation_size;
        if (!safe_add(len, 1, &allocation_size))
            return NULL;
        char *trimmed = (char *)fds_alloc_a(alloc, allocation_size);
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
        if (!sa_state_valid(sa) || idx >= sa->size || !sa->data[idx])
            return false;

        char *trimmed = trim_whitespace(sa_get_allocator(sa), sa->data[idx]);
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
        if (!sa_state_valid(sa))
            return;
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
        return sa_find(sa, str) != SIZE_MAX;
    }
    bool sa_init_from_strings(StringArray *sa, const char *first, ...)
    {
        if (!sa || !sa_new(sa, 4))
            return false;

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
        if (!sa_state_valid(sa))
            return false;
        if (!first)
            return true; // empty list

        usize old_size = sa->size;

        va_list args;
        va_start(args, first);

        const char *s = first;
        while (s != NULL)
        {
            if (!sa_push(sa, s))
            {
                va_end(args);
                /* Roll back only elements added by this call. Existing entries
                 * belong to the caller and must survive an append failure. */
                while (sa->size > old_size)
                    FDS_FREE(sa->data[--sa->size]);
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
        if (!sa_state_valid(sa))
            return NULL;
        if (sa->size == 0)
            return fds_strdup_a(sa->allocator, "");
        usize delim_len = delim ? strlen(delim) : 0;
        usize total = 1; // for '\0'
        for (usize i = 0; i < sa->size; i++)
        {
            if (!sa->data[i] ||
                !safe_add(total, strlen(sa->data[i]), &total) ||
                (i < sa->size - 1 && !safe_add(total, delim_len, &total)))
                return NULL;
        }
        char *result = (char *)fds_alloc_a(sa->allocator, total);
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
        if (!sa_state_valid(sa) || !str || !delim)
            return false;

        usize old_size = sa->size;
        usize delim_len = strlen(delim);
        if (delim_len == 0)
        {
            if (!skip_empty || *str != '\0')
                return sa_push(sa, str);
            return true;
        }

        /* Match strtok-style delimiter semantics: `delim` is a set of delimiter
         * characters, not one literal substring. Empty fields are controlled by
         * skip_empty. Avoid strtok's process-global state. */
        const char *part = str;
        const char *cursor = str;
        for (;; ++cursor)
        {
            if (*cursor == '\0' || strchr(delim, (unsigned char)*cursor))
            {
                usize part_len = (usize)(cursor - part);
                if ((!skip_empty || part_len > 0) &&
                    !sa_push_sv(sa, sv_from_parts(part, part_len)))
                {
                    while (sa->size > old_size)
                        FDS_FREE(sa->data[--sa->size]);
                    return false;
                }
                if (*cursor == '\0')
                    break;
                part = cursor + 1;
            }
        }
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
        if (!sa_state_valid(sa) || sa->size < 2)
            return;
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
        if (!sa_state_valid(sa) || !str)
            return SIZE_MAX;
        for (usize i = 0; i < sa->size; i++)
        {
            if (sa->data[i] && strcmp(sa->data[i], str) == 0)
                return i;
        }
        return (usize)-1;
    }
    // Just print each line on a new line
    void sa_print(const StringArray *sa)
    {
        if (!sa_state_valid(sa))
            return;
        for (usize i = 0; i < sa->size; i++)
        {
            printf("%s\n", sa->data[i]);
        }
    }

    // Print each line with the index in square brackets
    void sa_print_lines(const StringArray *sa)
    {
        if (!sa_state_valid(sa))
            return;
        for (usize i = 0; i < sa->size; i++)
        {
            printf("  [%zu] %s\n", i, sa->data[i]);
        }
    }

    // If output to a file is required
    void sa_fprint(FILE *stream, const StringArray *sa)
    {
        if (!stream || !sa_state_valid(sa))
            return;
        for (usize i = 0; i < sa->size; i++)
        {
            fprintf(stream, "%s\n", sa->data[i]);
        }
    }
    // --- Internal: duplicate a string safely ---
    char *fds_strdup_a(fds_allocator *alloc, const char *s)
    {
        if (!s)
            return NULL;
        usize len = strlen(s);
        usize size;
        if (!safe_add(len, 1, &size))
            return NULL;
        char *copy = (char *)fds_alloc_a(alloc, size);
        if (copy)
            memcpy(copy, s, len + 1);
        return copy;
    }

    char *fds_strdup(const char *s)
    {
        return fds_strdup_a(NULL, s);
    }

    static fds_allocator *sa_get_allocator(StringArray *sa)
    {
        if (!sa)
            return NULL;
        if (!sa->allocator)
            sa->allocator = fds_allocator_current();
        return sa->allocator;
    }

    // --- Internal: grow the data array ---
    bool sa_grow(StringArray *sa)
    {
        if (!sa_state_valid(sa))
            return false;

        usize new_cap;
        if (sa->capacity == 0)
        {
            new_cap = 4;
        }
        else
        {
            if (sa->capacity > SIZE_MAX / 2)
                return false;
            new_cap = sa->capacity * 2;
        }

        if (new_cap > SIZE_MAX / sizeof(*sa->data))
            return false;

        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        char **tmp = (char **)fds_realloc_a(alloc, sa->data,
                                            new_cap * sizeof(*sa->data));
        if (!tmp)
            return false;
        sa->data = tmp;
        sa->capacity = new_cap;
        return true;
    }

    bool sa_new_a(StringArray *sa, usize initial_cap, fds_allocator *alloc)
    {
        if (!sa)
            return false;

        sa->data = NULL;
        sa->size = 0;
        sa->capacity = 0;
        sa->allocator = alloc ? alloc : fds_allocator_current();
        if (!sa->allocator)
            return false;

        if (initial_cap > 0)
        {
            if (initial_cap > SIZE_MAX / sizeof(*sa->data))
            {
                sa->allocator = NULL;
                return false;
            }

            char **data = (char **)fds_alloc_a(sa->allocator,
                                               initial_cap * sizeof(*sa->data));
            if (!data)
            {
                sa->allocator = NULL;
                return false;
            }

            sa->data = data;
            sa->capacity = initial_cap;
        }
        return true;
    }

    bool sa_new(StringArray *sa, usize initial_cap)
    {
        return sa_new_a(sa, initial_cap, fds_allocator_current());
    }

    void sa_free(StringArray *sa)
    {
        if (!sa)
            return;
        sa_clear(sa);
        FDS_FREE(sa->data);
        sa->data = NULL;
        sa->capacity = 0;
        sa->allocator = NULL;
    }

    bool sa_push(StringArray *sa, const char *str)
    {
        if (!sa_state_valid(sa) || !str)
            return false;

        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        char *copy = fds_strdup_a(alloc, str);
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
        if (!sa_state_valid(sa) || sa->size == 0)
            return NULL;
        return sa->data[--sa->size];
    }

    bool sa_insert(StringArray *sa, usize idx, const char *str)
    {
        if (!sa_state_valid(sa) || !str)
            return false;
        if (idx > sa->size)
            return false;
        if (sa->size == sa->capacity && !sa_grow(sa))
            return false;
        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        char *copy = fds_strdup_a(alloc, str);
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
        if (!sa_state_valid(sa) || idx >= sa->size)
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
        return (sa_state_valid(sa) && idx < sa->size) ? sa->data[idx] : NULL;
    }

    bool sa_set(StringArray *sa, usize idx, const char *str)
    {
        if (!sa_state_valid(sa) || !str)
            return false;
        if (idx >= sa->size)
            return false;
        fds_allocator *alloc = sa_get_allocator(sa);
        if (!alloc)
            return false;
        char *copy = fds_strdup_a(alloc, str);
        if (!copy)
            return false;
        FDS_FREE(sa->data[idx]);
        sa->data[idx] = copy;
        return true;
    }

    usize sa_len(StringArray *sa) { return sa_state_valid(sa) ? sa->size : 0; }

    void sa_clear(StringArray *sa)
    {
        if (!sa_state_valid(sa))
        {
            if (sa)
                fds_log(FERROR, "Invalid StringArray state in sa_clear");
            return;
        }
        if (sa->data)
        {
            for (usize i = 0; i < sa->size; i++)
                FDS_FREE(sa->data[i]);
        }
        sa->size = 0;
    }

    // String Array functions End
    // ================================================================================================================

    // String view functions Start
    // ================================================================================================================

    s32 sv_next_line(SV *text, SV *out_line)
    {
        if (!text || !out_line || text->count == 0 || !text->data)
            return 1;

        usize i = 0;
        while (i < text->count && text->data[i] != '\n')
            ++i;

        *out_line = sv_from_parts(text->data, i);
        if (out_line->count > 0 && out_line->data[out_line->count - 1] == '\r')
            --out_line->count;

        usize advance = (i < text->count) ? i + 1 : i;
        sv_remove_prefix(text, advance);
        return 0;
    }

    void sv_remove_prefix(SV *sv, usize count)
    {
        if (!sv)
            return;
        if (sv->count > 0 && !sv->data)
        {
            *sv = sv_new();
            return;
        }
        if (count > sv->count)
            count = sv->count;
        if (count > 0)
            sv->data += count;
        sv->count -= count;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    char *sv_to_cstr(SV sv)
    {
        usize size;
        if (!safe_add(sv.count, 1, &size) || (sv.count > 0 && !sv.data))
        {
            fds_log(FERROR, "Invalid or oversized StringView");
            return NULL;
        }

        char *cstr = (char *)FDS_MALLOC(size);
        if (!cstr)
        {
            fds_log(FERROR, "Out of memory while converting StringView");
            return NULL;
        }
        if (sv.count > 0)
            memcpy(cstr, sv.data, sv.count);
        cstr[sv.count] = '\0';
        return cstr;
    }

    char *sv_to_cstr_arena(SV sv, FixedArena *arena)
    {
        usize size;
        if (!safe_add(sv.count, 1, &size) || (sv.count > 0 && !sv.data) || !arena)
        {
            fds_log(FERROR, "Invalid StringView or FixedArena");
            return NULL;
        }

        char *cstr = (char *)fixed_arena_alloc(arena, size);
        if (!cstr)
        {
            fds_log(FERROR, "Out of memory while converting StringView in arena");
            return NULL;
        }
        if (sv.count > 0)
            memcpy(cstr, sv.data, sv.count);
        cstr[sv.count] = '\0';
        return cstr;
    }

    char sv_at(SV sv, usize index)
    {
        if (index >= sv.count || !sv.data)
        {
            fds_log(FERROR, "StringView index out of range");
            return '\0';
        }
        return sv.data[index];
    }

    SV sv_new(void)
    {
        SV sv;
        sv.count = 0;
        sv.data = EMPTY_STR;
        return sv;
    }

    SV sv_from_cstr(const char *str)
    {
        if (!str)
            return sv_new();
        SV sv;
        sv.count = strlen(str);
        sv.data = sv.count ? str : EMPTY_STR;
        return sv;
    }

    SV sv_from_sb(const SB *sb)
    {
        if (!sb || (sb->count > 0 && !sb->items))
            return sv_new();
        SV sv;
        sv.count = sb->count;
        sv.data = sb->count ? sb->items : EMPTY_STR;
        return sv;
    }

    SV sv_from_parts(const char *str, usize len)
    {
        if (len > 0 && !str)
            return sv_new();
        SV sv;
        sv.count = len;
        sv.data = len > 0 ? str : EMPTY_STR;
        return sv;
    }

    s32 sv_eq(SV sv1, SV sv2)
    {
        if (sv1.count != sv2.count)
            return 0;
        if (sv1.count == 0)
            return 1;
        if (!sv1.data || !sv2.data)
            return 0;
        return memcmp(sv1.data, sv2.data, sv1.count) == 0;
    }

    s32 sv_eq_cstr(SV sv1, const char *str)
    {
        if (!str || (sv1.count > 0 && !sv1.data))
            return 0;
        usize len = strlen(str);
        if (sv1.count != len)
            return 0;
        if (sv1.count == 0)
            return 1;
        return memcmp(sv1.data, str, sv1.count) == 0;
    }

    void sv_trim_left(SV *sv)
    {
        if (!sv)
            return;
        if (sv->count > 0 && !sv->data)
        {
            *sv = sv_new();
            return;
        }
        while (sv->count && isspace((unsigned char)*sv->data))
        {
            ++sv->data;
            --sv->count;
        }
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    void sv_trim_right(SV *sv)
    {
        if (!sv)
            return;
        if (sv->count > 0 && !sv->data)
        {
            *sv = sv_new();
            return;
        }
        while (sv->count && isspace((unsigned char)sv->data[sv->count - 1]))
            --sv->count;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    void sv_trim(SV *sv)
    {
        sv_trim_left(sv);
        sv_trim_right(sv);
    }

    void sv_slice(SV *sv, usize begin, usize end)
    {
        if (!sv)
            return;
        if (sv->count > 0 && !sv->data)
        {
            *sv = sv_new();
            return;
        }
        if (end > sv->count)
            end = sv->count;
        if (begin > end)
            begin = end;
        if (begin > 0)
            sv->data += begin;
        sv->count = end - begin;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
    }

    void sv_remove_suffix(SV *sv, usize count)
    {
        if (!sv)
            return;
        if (sv->count > 0 && !sv->data)
        {
            *sv = sv_new();
            return;
        }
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
        if (suffix.count > sv.count || !sv.data || !suffix.data)
            return 0;
        return memcmp(sv.data + sv.count - suffix.count, suffix.data, suffix.count) == 0;
    }

    s32 sv_starts_with(SV sv, SV prefix)
    {
        if (prefix.count == 0)
            return 1;
        if (prefix.count > sv.count || !sv.data || !prefix.data)
            return 0;
        return memcmp(sv.data, prefix.data, prefix.count) == 0;
    }

    s32 sv_starts_with_char(SV sv, char c)
    {
        return sv.count > 0 && sv.data && sv.data[0] == c;
    }

    s32 sv_ends_with_char(SV sv, char c)
    {
        return sv.count > 0 && sv.data && sv.data[sv.count - 1] == c;
    }

    SV sv_split_left(SV *sv, char c)
    {
        if (!sv || (sv->count > 0 && !sv->data))
            return sv_new();
        usize pos = sv_find_char(*sv, c);
        if (pos == SIZE_MAX)
        {
            SV out = *sv;
            *sv = sv_new();
            return out;
        }
        SV out = sv_from_parts(sv->data, pos);
        sv_remove_prefix(sv, pos + 1);
        return out;
    }

    SV sv_split_right(SV *sv, char c)
    {
        if (!sv || (sv->count > 0 && !sv->data))
            return sv_new();
        usize pos = sv_rfind_char(*sv, c);
        if (pos == SIZE_MAX)
            return sv_new();
        SV out = sv_from_parts(sv->data + pos + 1, sv->count - pos - 1);
        sv->count = pos;
        if (sv->count == 0)
            sv->data = EMPTY_STR;
        return out;
    }

    usize sv_find_char(SV sv, char c)
    {
        if (sv.count > 0 && !sv.data)
            return SIZE_MAX;
        for (usize i = 0; i < sv.count; ++i)
            if (sv.data[i] == c)
                return i;
        return SIZE_MAX;
    }

    usize sv_rfind_char(SV sv, char c)
    {
        if (sv.count > 0 && !sv.data)
            return SIZE_MAX;
        for (usize i = sv.count; i > 0; --i)
            if (sv.data[i - 1] == c)
                return i - 1;
        return SIZE_MAX;
    }

    s32 sv_consume_char(SV *sv, char c)
    {
        if (!sv || (sv->count > 0 && !sv->data) || sv->count == 0 || sv->data[0] != c)
            return 0;
        sv_remove_prefix(sv, 1);
        return 1;
    }

    s32 sv_consume(SV *sv, SV prefix)
    {
        if (!sv || !sv_starts_with(*sv, prefix))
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

    /* Returns true when src points into initialized SB storage (including the NUL
     * terminator). The offset remains valid if a later realloc moves the buffer. */
    static bool sb_source_offset(const SB *sb, const char *src, usize len,
                                 usize *out_offset)
    {
        if (!sb || !sb->items || !src || !out_offset || sb->count >= sb->capacity)
            return false;

        uintptr_t base = (uintptr_t)sb->items;
        uintptr_t address = (uintptr_t)src;
        if (address < base)
            return false;

        uintptr_t diff = address - base;
        usize initialized = sb->count + 1; /* includes the NUL at items[count] */
        if (diff > initialized || len > initialized - (usize)diff)
            return false;

        *out_offset = (usize)diff;
        return true;
    }

    /* Sentinel marking SB storage that belongs to the caller's stack. */
#define FDS_SB_EXTERNAL_MARKER ((fds_allocator *)(uintptr_t)1)

    static void sb_init_external_storage(SB *sb, char *storage, usize capacity)
    {
        if (!sb || !storage || capacity == 0)
            return;
        *sb = (SB)zero;
        sb->items = storage;
        sb->capacity = capacity;
        sb->allocator = FDS_SB_EXTERNAL_MARKER;
        storage[0] = '\0';
    }

    static fds_allocator *sb_get_allocator(SB *sb)
    {
        if (!sb)
            return NULL;
        if (!sb->allocator)
            sb->allocator = fds_allocator_current();
        return sb->allocator;
    }

    /* Reserve at least `capacity` bytes without losing the old buffer on failure. */
    static bool sb_reserve_capacity(SB *sb, usize capacity)
    {
        if (!sb)
            return false;
        if (capacity <= sb->capacity)
            return sb->items != NULL || capacity == 0;

        if (sb->allocator == FDS_SB_EXTERNAL_MARKER)
        {
            fds_allocator *alloc = fds_allocator_current();
            if (!alloc)
                return false;
            char *new_items = (char *)fds_alloc_a(alloc, capacity);
            if (!new_items)
            {
                fds_log(FERROR, "Out of memory while growing external StringBuilder");
                return false;
            }
            if (sb->count)
                memcpy(new_items, sb->items, sb->count);
            new_items[sb->count] = '\0';
            sb->items = new_items;
            sb->capacity = capacity;
            sb->allocator = alloc;
            return true;
        }

        fds_allocator *alloc = sb_get_allocator(sb);
        if (!alloc)
            return false;
        char *new_items = (char *)fds_realloc_a(alloc, sb->items, capacity);
        if (!new_items)
        {
            fds_log(FERROR, "Out of memory while growing StringBuilder");
            return false;
        }
        sb->items = new_items;
        sb->capacity = capacity;
        return true;
    }

    /* SV -> SB deep copy (memory allocation). */
    SB sv_to_sb_a(SV sv, fds_allocator *alloc)
    {
        SB sb = zero;
        usize needed;
        if (!safe_add(sv.count, 1, &needed) || (sv.count > 0 && !sv.data))
        {
            fds_log(FERROR, "Invalid or oversized StringView");
            return sb;
        }

        sb.allocator = alloc ? alloc : fds_allocator_current();
        if (!sb.allocator)
            return (SB)zero;
        sb.capacity = needed > SB_INITIAL_CAPACITY ? needed : SB_INITIAL_CAPACITY;
        sb.items = (char *)fds_alloc_a(sb.allocator, sb.capacity);
        if (!sb.items)
        {
            fds_log(FERROR, "Out of memory while creating StringBuilder");
            return (SB)zero;
        }

        if (sv.count > 0)
            memcpy(sb.items, sv.data, sv.count);
        sb.count = sv.count;
        sb.items[sb.count] = '\0';
        return sb;
    }

    SB sv_to_sb(SV sv)
    {
        return sv_to_sb_a(sv, fds_allocator_current());
    }

    /* Ensure capacity for `size` appended bytes plus a trailing NUL. */
    static bool sb_grow(SB *sb, usize size)
    {
        if (!sb || sb->count > sb->capacity || (sb->capacity > 0 && !sb->items))
        {
            fds_log(FERROR, "Invalid StringBuilder state");
            return false;
        }

        usize needed;
        if (!safe_add(sb->count, size, &needed) || !safe_add(needed, 1, &needed))
        {
            fds_log(FERROR, "StringBuilder size overflow");
            return false;
        }
        if (needed <= sb->capacity && sb->items)
            return true;

        usize new_cap = sb->capacity ? sb->capacity : SB_INITIAL_CAPACITY;
        if (new_cap == 0)
            new_cap = 1;
        while (new_cap < needed)
        {
            if (new_cap > SIZE_MAX / 2)
            {
                new_cap = needed;
                break;
            }
            new_cap *= 2;
        }
        return sb_reserve_capacity(sb, new_cap);
    }

    void sb_append_sv(SB *sb, SV sv)
    {
        if (!sb || sv.count == 0)
            return;
        if (!sv.data)
        {
            fds_log(FERROR, "Invalid StringView passed to sb_append_sv");
            return;
        }

        usize source_offset = 0;
        bool source_is_internal = sb_source_offset(sb, sv.data, sv.count,
                                                   &source_offset);
        if (!sb_grow(sb, sv.count))
            return;

        const char *source = source_is_internal ? sb->items + source_offset : sv.data;
        memmove(sb->items + sb->count, source, sv.count);
        sb->count += sv.count;
        sb->items[sb->count] = '\0';
    }

    SB sb_from_cstr_a(const char *str, fds_allocator *alloc)
    {
        if (!str)
            return (SB)zero;
        usize len = strlen(str);
        usize capacity;
        if (!safe_add(len, 1, &capacity))
            return (SB)zero;

        SB sb = zero;
        sb.allocator = alloc ? alloc : fds_allocator_current();
        if (!sb.allocator)
            return (SB)zero;
        sb.items = (char *)fds_alloc_a(sb.allocator, capacity);
        if (!sb.items)
        {
            fds_log(FERROR, "Out of memory while creating StringBuilder");
            return (SB)zero;
        }
        memcpy(sb.items, str, capacity);
        sb.count = len;
        sb.capacity = capacity;
        return sb;
    }

    SB sb_from_cstr(const char *str)
    {
        return sb_from_cstr_a(str, fds_allocator_current());
    }

    SB sb_new_a(fds_allocator *alloc)
    {
        SB sb = zero;
        sb.allocator = alloc ? alloc : fds_allocator_current();
        if (!sb.allocator)
            return (SB)zero;
        sb.capacity = SB_INITIAL_CAPACITY ? SB_INITIAL_CAPACITY : 1;
        sb.items = (char *)fds_alloc_a(sb.allocator, sb.capacity);
        if (!sb.items)
        {
            fds_log(FERROR, "Out of memory while creating StringBuilder");
            return (SB)zero;
        }
        sb.items[0] = '\0';
        return sb;
    }

    SB sb_new(void)
    {
        return sb_new_a(fds_allocator_current());
    }

    void sb_free(SB *sb)
    {
        if (!sb)
            return;
        if (sb->allocator != FDS_SB_EXTERNAL_MARKER)
            FDS_FREE(sb->items);
        sb->items = NULL;
        sb->count = 0;
        sb->capacity = 0;
        sb->allocator = NULL;
    }

    void sb_append(SB *sb, const char *str)
    {
        if (!sb || !str)
            return;
        usize len = strlen(str);
        usize source_offset = 0;
        bool source_is_internal = sb_source_offset(sb, str, len, &source_offset);
        if (!sb_grow(sb, len))
            return;

        const char *source = source_is_internal ? sb->items + source_offset : str;
        memmove(sb->items + sb->count, source, len);
        sb->count += len;
        sb->items[sb->count] = '\0';
    }
    bool sb_eq(const SB *a, const SB *b)
    {
        return a->count == b->count && memcmp(a->items, b->items, a->count) == 0;
    }
    void sb_append_n(SB *sb, const char *str, usize len)
    {
        if (!sb || len == 0)
            return;
        if (!str)
        {
            fds_log(FERROR, "NULL source passed to sb_append_n");
            return;
        }

        usize source_offset = 0;
        bool source_is_internal = sb_source_offset(sb, str, len, &source_offset);
        if (!sb_grow(sb, len))
            return;

        const char *source = source_is_internal ? sb->items + source_offset : str;
        memmove(sb->items + sb->count, source, len);
        sb->count += len;
        sb->items[sb->count] = '\0';
    }

    void sb_reserve(SB *sb, usize capacity)
    {
        if (!sb || capacity <= sb->capacity)
            return;
        if (capacity <= sb->count)
        {
            fds_log(FERROR, "StringBuilder reserve must include space for NUL");
            return;
        }
        (void)sb_reserve_capacity(sb, capacity);
    }

    void sb_reserve_extra(SB *sb, usize extra)
    {
        if (!sb || extra == 0)
            return;
        usize new_cap;
        if (!safe_add(sb->capacity, extra, &new_cap))
        {
            fds_log(FERROR, "StringBuilder capacity overflow");
            return;
        }
        usize min_capacity;
        if (!safe_add(sb->count, 1, &min_capacity))
        {
            fds_log(FERROR, "StringBuilder size overflow");
            return;
        }
        if (new_cap < min_capacity)
            new_cap = min_capacity;
        (void)sb_reserve_capacity(sb, new_cap);
    }


    char *sb_to_temp_cstr(const SB *sb)
    {
        if (!sb || sb->count > sb->capacity || (sb->count > 0 && !sb->items))
        {
            fds_log(FERROR, "Invalid StringBuilder state");
            return NULL;
        }

        usize size;
        if (!safe_add(sb->count, 1, &size))
        {
            fds_log(FERROR, "StringBuilder size overflow");
            return NULL;
        }

        FixedArena *arena = temp_arena_get();
        if (!arena)
            return NULL;

        char *cstr = (char *)fixed_arena_alloc(arena, size);
        if (!cstr)
        {
            fds_log(FERROR, "Out of memory while converting StringBuilder in temp arena");
            return NULL;
        }

        if (sb->count > 0)
            memcpy(cstr, sb->items, sb->count);
        cstr[sb->count] = '\0';
        return cstr;
    }

    char *sb_to_cstr_alloc(const SB *sb)
    {
        if (!sb || sb->count > sb->capacity || (sb->count > 0 && !sb->items))
        {
            fds_log(FERROR, "Invalid StringBuilder state");
            return NULL;
        }

        usize size;
        if (!safe_add(sb->count, 1, &size))
        {
            fds_log(FERROR, "StringBuilder size overflow");
            return NULL;
        }

        char *cstr = (char *)fds_alloc(size);
        if (!cstr)
        {
            fds_log(FERROR, "Out of memory while converting StringBuilder");
            return NULL;
        }

        if (sb->count > 0)
            memcpy(cstr, sb->items, sb->count);
        cstr[sb->count] = '\0';
        return cstr;
    }

    char *sb_to_cstr(SB *sb)
    {
        if (!sb || !sb_grow(sb, 0))
            return NULL;
        sb->items[sb->count] = '\0';
        return sb->items;
    }

    void sb_append_null(SB *sb)
    {
        if (!sb || !sb_grow(sb, 0))
            return;
        sb->items[sb->count] = '\0';
    }

    void sb_append_char(SB *sb, char c)
    {
        if (!sb || !sb_grow(sb, 1))
            return;
        sb->items[sb->count++] = c;
        sb->items[sb->count] = '\0';
    }

    void sb_append_json_string(SB *sb, SV value)
    {
        if (!sb || (value.count > 0 && !value.data))
            return;

        static const char hex[] = "0123456789abcdef";
        usize source_offset = 0;
        bool source_is_internal = sb_source_offset(sb, value.data, value.count,
                                                   &source_offset);

        /* Calculate the exact output size so the append needs at most one growth. */
        usize output_size = 2; /* opening and closing quotes */
        for (usize i = 0; i < value.count; ++i)
        {
            u8 c = (u8)value.data[i];
            usize encoded_size = 1;
            switch (c)
            {
            case '"': case '\\': case '\b': case '\f':
            case '\n': case '\r': case '\t':
                encoded_size = 2;
                break;
            default:
                if (c < 0x20)
                    encoded_size = 6;
                break;
            }
            if (!safe_add(output_size, encoded_size, &output_size))
            {
                fds_log(FERROR, "JSON string output size overflow");
                return;
            }
        }

        if (!sb_grow(sb, output_size))
            return;

        const char *source = source_is_internal ? sb->items + source_offset : value.data;
        char *dst = sb->items + sb->count;
        *dst++ = '"';

        for (usize i = 0; i < value.count; ++i)
        {
            u8 c = (u8)source[i];
            switch (c)
            {
            case '"': *dst++ = '\\'; *dst++ = '"'; break;
            case '\\': *dst++ = '\\'; *dst++ = '\\'; break;
            case '\b': *dst++ = '\\'; *dst++ = 'b'; break;
            case '\f': *dst++ = '\\'; *dst++ = 'f'; break;
            case '\n': *dst++ = '\\'; *dst++ = 'n'; break;
            case '\r': *dst++ = '\\'; *dst++ = 'r'; break;
            case '\t': *dst++ = '\\'; *dst++ = 't'; break;
            default:
                if (c < 0x20)
                {
                    *dst++ = '\\';
                    *dst++ = 'u';
                    *dst++ = '0';
                    *dst++ = '0';
                    *dst++ = hex[c >> 4];
                    *dst++ = hex[c & 0x0f];
                }
                else
                {
                    *dst++ = (char)c;
                }
                break;
            }
        }

        *dst++ = '"';
        sb->count = (usize)(dst - sb->items);
        *dst = '\0';
    }

    SB sb_clone(const SB *sb)
    {
        if (!sb || sb->count > sb->capacity || (sb->count > 0 && !sb->items))
            return (SB)zero;
        usize capacity;
        if (!safe_add(sb->count, 1, &capacity))
            return (SB)zero;

        SB copy = zero;
        copy.allocator = sb->allocator ? sb->allocator : fds_allocator_current();
        if (!copy.allocator)
            return (SB)zero;
        copy.items = (char *)fds_alloc_a(copy.allocator, capacity);
        if (!copy.items)
        {
            fds_log(FERROR, "Out of memory while cloning StringBuilder");
            return (SB)zero;
        }
        if (sb->count > 0)
            memcpy(copy.items, sb->items, sb->count);
        copy.count = sb->count;
        copy.capacity = capacity;
        copy.items[copy.count] = '\0';
        return copy;
    }

    void sb_appendf(SB *sb, const char *fmt, ...)
    {
        if (!sb || !fmt)
            return;

        va_list args;
        va_start(args, fmt);
        fds_sb_vappendf(sb, fmt, args);
        va_end(args);
    }

    // String builder functions End
    // ================================================================================================================
    
        
    // String buffer functions Start
    // ================================================================================================================

    StrBuf strbuf_init(char *buf, usize capacity)
    {
        StrBuf sb = zero;
        if (buf && capacity > 0)
        {
            sb.data = buf;
            sb.count = 0;
            sb.capacity = capacity;
            sb.data[0] = '\0';
        }
        return sb;
    }

    bool strbuf_is_valid(const StrBuf *sb)
    {
        return sb && sb->data && sb->capacity > 0 && sb->count < sb->capacity;
    }

    usize strbuf_remaining(const StrBuf *sb)
    {
        if (!strbuf_is_valid(sb))
            return 0;
        return sb->capacity - sb->count - 1;
    }

    SV strbuf_to_sv(const StrBuf *sb)
    {
        return strbuf_is_valid(sb) ? sv_from_parts(sb->data, sb->count) : sv_new();
    }

    const char *strbuf_cstr(const StrBuf *sb)
    {
        return strbuf_is_valid(sb) ? sb->data : EMPTY_STR;
    }

    bool strbuf_set_n(StrBuf *sb, const char *str, usize len)
    {
        if (!strbuf_is_valid(sb) || (len > 0 && !str))
            return false;

        usize avail = sb->capacity - 1;
        usize to_copy = len <= avail ? len : avail;
        if (to_copy > 0)
            memmove(sb->data, str, to_copy);
        sb->count = to_copy;
        sb->data[sb->count] = '\0';
        return to_copy == len;
    }

    bool strbuf_set(StrBuf *sb, const char *cstr)
    {
        if (!strbuf_is_valid(sb) || !cstr)
            return false;
        return strbuf_set_n(sb, cstr, strlen(cstr));
    }

    bool strbuf_set_sv(StrBuf *sb, SV sv)
    {
        return strbuf_set_n(sb, sv.data, sv.count);
    }

    bool strbuf_set_sb(StrBuf *sb, const SB *src)
    {
        if (!src || (src->count > 0 && !src->items))
            return false;
        return strbuf_set_n(sb, src->items, src->count);
    }

    bool strbuf_append_n(StrBuf *sb, const char *str, usize len)
    {
        if (!strbuf_is_valid(sb) || (len > 0 && !str))
            return false;

        usize avail = sb->capacity - sb->count - 1;
        usize to_copy = len <= avail ? len : avail;
        if (to_copy > 0)
        {
            memmove(sb->data + sb->count, str, to_copy);
            sb->count += to_copy;
        }
        sb->data[sb->count] = '\0';
        return to_copy == len;
    }

    bool strbuf_append(StrBuf *sb, const char *cstr)
    {
        if (!strbuf_is_valid(sb) || !cstr)
            return false;
        return strbuf_append_n(sb, cstr, strlen(cstr));
    }

    bool strbuf_append_sv(StrBuf *sb, SV sv)
    {
        return strbuf_append_n(sb, sv.data, sv.count);
    }

    bool strbuf_append_sb(StrBuf *sb, const SB *src)
    {
        if (!src || (src->count > 0 && !src->items))
            return false;
        return strbuf_append_n(sb, src->items, src->count);
    }

    bool strbuf_append_char(StrBuf *sb, char c)
    {
        return strbuf_append_n(sb, &c, 1);
    }

    bool strbuf_appendf(StrBuf *sb, const char *fmt, ...)
    {
        if (!strbuf_is_valid(sb) || !fmt)
            return false;

        usize avail = sb->capacity - sb->count;
        va_list ap;
        va_start(ap, fmt);
        s32 written = fds_vsnprintf(sb->data + sb->count, avail, fmt, ap);
        va_end(ap);

        if (written < 0)
        {
            sb->data[sb->count] = '\0';
            return false;
        }

        if ((usize)written >= avail)
        {
            sb->count += avail - 1;
            sb->data[sb->count] = '\0';
            return false;
        }

        sb->count += (usize)written;
        sb->data[sb->count] = '\0';
        return true;
    }

    bool strbuf_eq(const StrBuf *a, const StrBuf *b)
    {
        if (!strbuf_is_valid(a) || !strbuf_is_valid(b))
            return false;
        return a->count == b->count &&
               (a->count == 0 || memcmp(a->data, b->data, a->count) == 0);
    }

    bool strbuf_eq_cstr(const StrBuf *sb, const char *cstr)
    {
        if (!strbuf_is_valid(sb) || !cstr)
            return false;
        return sv_eq_cstr(strbuf_to_sv(sb), cstr) != 0;
    }

    bool strbuf_eq_sv(const StrBuf *sb, SV sv)
    {
        if (!strbuf_is_valid(sb))
            return false;
        return sv_eq(strbuf_to_sv(sb), sv) != 0;
    }

    bool strbuf_eq_sb(const StrBuf *sb, const SB *other)
    {
        if (!strbuf_is_valid(sb) || !other)
            return false;
        return sv_eq(strbuf_to_sv(sb), sb_to_sv(other)) != 0;
    }

    bool strbuf_starts_with(const StrBuf *sb, SV prefix)
    {
        return strbuf_is_valid(sb) && sv_starts_with(strbuf_to_sv(sb), prefix) != 0;
    }

    bool strbuf_ends_with(const StrBuf *sb, SV suffix)
    {
        return strbuf_is_valid(sb) && sv_ends_with(strbuf_to_sv(sb), suffix) != 0;
    }

    void strbuf_clear(StrBuf *sb)
    {
        if (!strbuf_is_valid(sb))
            return;
        sb->count = 0;
        sb->data[0] = '\0';
    }

    void strbuf_truncate(StrBuf *sb, usize new_len)
    {
        if (!strbuf_is_valid(sb) || new_len >= sb->count)
            return;
        sb->count = new_len;
        sb->data[sb->count] = '\0';
    }

    void strbuf_remove_prefix(StrBuf *sb, usize n)
    {
        if (!strbuf_is_valid(sb) || n == 0)
            return;
        if (n >= sb->count)
        {
            strbuf_clear(sb);
            return;
        }
        usize remaining = sb->count - n;
        memmove(sb->data, sb->data + n, remaining);
        sb->count = remaining;
        sb->data[sb->count] = '\0';
    }

    void strbuf_remove_suffix(StrBuf *sb, usize n)
    {
        if (!strbuf_is_valid(sb) || n == 0)
            return;
        if (n >= sb->count)
        {
            strbuf_clear(sb);
            return;
        }
        sb->count -= n;
        sb->data[sb->count] = '\0';
    }

    void strbuf_trim_left(StrBuf *sb)
    {
        if (!strbuf_is_valid(sb))
            return;
        usize i = 0;
        while (i < sb->count && isspace((unsigned char)sb->data[i]))
            ++i;
        strbuf_remove_prefix(sb, i);
    }

    void strbuf_trim_right(StrBuf *sb)
    {
        if (!strbuf_is_valid(sb))
            return;
        while (sb->count > 0 && isspace((unsigned char)sb->data[sb->count - 1]))
            --sb->count;
        sb->data[sb->count] = '\0';
    }

    void strbuf_trim(StrBuf *sb)
    {
        strbuf_trim_left(sb);
        strbuf_trim_right(sb);
    }

    // String buffer functions End
    // ================================================================================================================






    // Dynamic arrays macros Start
    // ================================================================================================================

#define da_realloc(da, new_cap)                                                   \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_realloc_target = (da);                                \
        usize _new_cap = (usize)(new_cap);                                        \
        if (!FDS_DA_VALID(_da_realloc_target))                                     \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_realloc");        \
            break;                                                                \
        }                                                                         \
        if (_new_cap < _da_realloc_target->count)                                  \
        {                                                                         \
            fds_log(FFATAL, "Cannot shrink dynamic array below its count");      \
            break;                                                                \
        }                                                                         \
        if (_new_cap == _da_realloc_target->capacity)                              \
            break;                                                                \
        if (_new_cap == 0)                                                        \
        {                                                                         \
            if (_da_realloc_target->count != 0)                                                  \
            {                                                                     \
                fds_log(FFATAL, "Cannot clear capacity of a nonempty array");    \
                break;                                                            \
            }                                                                     \
            FDS_FREE(_da_realloc_target->items);                                                 \
            _da_realloc_target->items = NULL;                                                    \
            _da_realloc_target->capacity = 0;                                                   \
        }                                                                         \
        else if (_new_cap > SIZE_MAX / sizeof(*_da_realloc_target->items))                       \
        {                                                                         \
            fds_log(FFATAL, "Dynamic array size overflow");                      \
            break;                                                                \
        }                                                                         \
        else                                                                      \
        {                                                                         \
            void *_p = FDS_REALLOC(_da_realloc_target->items, _new_cap * sizeof(*_da_realloc_target->items));    \
            if (!_p)                                                              \
            {                                                                     \
                fds_log(FFATAL, "Out of memory");                                \
                break;                                                            \
            }                                                                     \
            else                                                                  \
            {                                                                     \
                _da_realloc_target->items = (__typeof__(_da_realloc_target->items))_p;                          \
                _da_realloc_target->capacity = _new_cap;                                        \
            }                                                                     \
        }                                                                         \
    } while (0)

/* Allocator-aware dynamic array operations. These require DA_FIELDS and an
 * array initialized with da_a_init(). Do not mix da_a_* and da_* operations. */
#define da_a_init(da, alloc_arg)                                                  \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_a_init_target = (da);                                  \
        fds_allocator *_da_a_init_allocator = (alloc_arg);                        \
        if (_da_a_init_target)                                                    \
        {                                                                         \
            _da_a_init_target->count = 0;                                         \
            _da_a_init_target->capacity = 0;                                      \
            _da_a_init_target->items = NULL;                                     \
            _da_a_init_target->allocator = _da_a_init_allocator                  \
                ? _da_a_init_allocator : fds_allocator_current();                \
        }                                                                         \
    } while (0)

#define da_a_realloc(da, new_cap)                                                 \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_a_realloc_target = (da);                               \
        usize _da_a_new_cap = (usize)(new_cap);                                   \
        if (!FDS_DA_VALID(_da_a_realloc_target))                                  \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_realloc");     \
            break;                                                                \
        }                                                                         \
        if (_da_a_new_cap < _da_a_realloc_target->count)                          \
        {                                                                         \
            fds_log(FFATAL, "Cannot shrink dynamic array below its count");     \
            break;                                                                \
        }                                                                         \
        if (_da_a_new_cap == _da_a_realloc_target->capacity)                      \
            break;                                                                \
        if (_da_a_new_cap == 0)                                                   \
        {                                                                         \
            if (_da_a_realloc_target->count != 0)                                 \
            {                                                                     \
                fds_log(FFATAL, "Cannot clear capacity of a nonempty array");   \
                break;                                                            \
            }                                                                     \
            fds_free_a(_da_a_realloc_target->allocator,                           \
                       _da_a_realloc_target->items);                              \
            _da_a_realloc_target->items = NULL;                                  \
            _da_a_realloc_target->capacity = 0;                                  \
        }                                                                         \
        else if (_da_a_new_cap > SIZE_MAX / sizeof(*_da_a_realloc_target->items))\
        {                                                                         \
            fds_log(FFATAL, "Dynamic array size overflow");                     \
            break;                                                                \
        }                                                                         \
        else                                                                      \
        {                                                                         \
            void *_da_a_ptr = fds_realloc_a(                                      \
                _da_a_realloc_target->allocator, _da_a_realloc_target->items,     \
                _da_a_new_cap * sizeof(*_da_a_realloc_target->items));            \
            if (!_da_a_ptr)                                                       \
            {                                                                     \
                fds_log(FFATAL, "Out of memory");                               \
                break;                                                            \
            }                                                                     \
            _da_a_realloc_target->items =                                        \
                (__typeof__(_da_a_realloc_target->items))_da_a_ptr;              \
            _da_a_realloc_target->capacity = _da_a_new_cap;                      \
        }                                                                         \
    } while (0)

#define da_a_reserve(da, cap)                                                     \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_a_reserve_target = (da);                               \
        usize _da_a_reserve_capacity = (usize)(cap);                              \
        if (!FDS_DA_VALID(_da_a_reserve_target))                                  \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_reserve");     \
            break;                                                                \
        }                                                                         \
        if (_da_a_reserve_capacity > _da_a_reserve_target->capacity)              \
        {                                                                         \
            da_a_realloc(_da_a_reserve_target, _da_a_reserve_capacity);           \
            if (_da_a_reserve_target->capacity < _da_a_reserve_capacity)          \
                break;                                                            \
        }                                                                         \
    } while (0)

/* Compatibility helper retained from the earlier explicit-allocator API. */
#define da_reserve_a(da, cap, alloc_arg)                                         \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_reserve_a = (da);                                      \
        fds_allocator *_da_reserve_a_allocator = (alloc_arg);                     \
        usize _da_reserve_a_capacity = (usize)(cap);                              \
        if (!_da_reserve_a)                                                       \
            break;                                                                \
        if (!_da_reserve_a_allocator)                                             \
            _da_reserve_a_allocator = fds_allocator_current();                    \
        if (!FDS_DA_VALID(_da_reserve_a) ||                                       \
            _da_reserve_a_capacity < _da_reserve_a->count)                        \
        {                                                                         \
            fds_log(FERROR, "Invalid dynamic array reserve request");           \
            break;                                                                \
        }                                                                         \
        if (_da_reserve_a->allocator != _da_reserve_a_allocator)                  \
        {                                                                         \
            usize _da_reserve_a_new_cap = _da_reserve_a_capacity;                 \
            if (_da_reserve_a_new_cap < _da_reserve_a->capacity)                  \
                _da_reserve_a_new_cap = _da_reserve_a->capacity;                  \
            if (_da_reserve_a_new_cap > SIZE_MAX / sizeof(*_da_reserve_a->items)) \
            {                                                                     \
                fds_log(FERROR, "Dynamic array reserve size overflow");         \
                break;                                                            \
            }                                                                     \
            void *_da_reserve_a_new_items = NULL;                                 \
            if (_da_reserve_a_new_cap > 0)                                        \
            {                                                                     \
                _da_reserve_a_new_items = fds_alloc_a(                           \
                    _da_reserve_a_allocator,                                      \
                    _da_reserve_a_new_cap * sizeof(*_da_reserve_a->items));       \
                if (!_da_reserve_a_new_items)                                     \
                {                                                                 \
                    fds_log(FERROR, "Out of memory reserving dynamic array");   \
                    break;                                                        \
                }                                                                 \
                if (_da_reserve_a->count > 0)                                     \
                    memcpy(_da_reserve_a_new_items, _da_reserve_a->items,         \
                           _da_reserve_a->count * sizeof(*_da_reserve_a->items)); \
            }                                                                     \
            fds_free_a(_da_reserve_a->allocator, _da_reserve_a->items);           \
            _da_reserve_a->items =                                                \
                (__typeof__(_da_reserve_a->items))_da_reserve_a_new_items;        \
            _da_reserve_a->capacity = _da_reserve_a_new_cap;                      \
            _da_reserve_a->allocator = _da_reserve_a_allocator;                   \
        }                                                                         \
        else if (_da_reserve_a_capacity > _da_reserve_a->capacity)                \
        {                                                                         \
            da_a_reserve(_da_reserve_a, _da_reserve_a_capacity);                  \
        }                                                                         \
    } while (0)

#define da_a_free(da)                                                             \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_a = (da);                                              \
        if (_da_a)                                                                \
        {                                                                         \
            fds_free_a(_da_a->allocator, _da_a->items);                           \
            _da_a->items = NULL;                                                  \
            _da_a->count = 0;                                                     \
            _da_a->capacity = 0;                                                  \
        }                                                                         \
    } while (0)

#define da_a_clear(da) ((da)->count = 0)
#define da_a_empty(da) ((da)->count == 0)
#define da_a_back(da) da_back(da)
#define da_a_front(da) da_front(da)
#define da_a_at(da, index) da_at((da), (index))
#define da_a_foreach(Type, it, da) da_foreach(Type, it, da)
#define da_a_foreach_reverse(Type, it, da) da_foreach_reverse(Type, it, da)

// ============================================================
// Iterative macros
// ============================================================

// Direct pass: also safe when an empty array has items == NULL.
#define da_foreach(Type, it, da)                                                  \
    for (Type *it = (FDS_DA_VALID(da) && (da)->count > 0) ? (da)->items : NULL;   \
         it != NULL && it < (da)->items + (da)->count; ++it)

// Start at one-past-the-end and decrement before the body. This never forms
// a pointer before the array (unlike the common `it >= items; --it` idiom).
#define da_foreach_reverse(Type, it, da)                                          \
    if (FDS_DA_VALID(da) && (da)->count > 0)                                     \
        for (Type *it = (da)->items + (da)->count;                                \
             it > (da)->items && ((it)--, 1); )

// ============================================================
// Basic array operations
// ============================================================

/* The generic array layout is {items, count, capacity}. */
#define FDS_DA_VALID(da)                                                         \
    ((da) != NULL && (da)->count <= (da)->capacity &&                            \
     (((da)->capacity == 0 && (da)->items == NULL) ||                             \
      ((da)->capacity > 0 && (da)->items != NULL)))

/* Returns a pointer to an existing element, or NULL for an invalid index/array.
 * GNU/Clang statement expression keeps both arguments single-evaluation. */
#define da_at(da, index)                                                        \
    ({                                                                          \
        __typeof__(da) _da_at_array = (da);                                     \
        usize _da_at_index = (usize)(index);                                    \
        (_da_at_array &&                                                       \
         _da_at_array->count <= _da_at_array->capacity &&                      \
         ((_da_at_array->capacity == 0 && _da_at_array->items == NULL) ||       \
          (_da_at_array->capacity > 0 && _da_at_array->items != NULL)) &&      \
         _da_at_index < _da_at_array->count)                                   \
            ? &_da_at_array->items[_da_at_index]                                \
            : NULL;                                                             \
    })

#define da_free(da)                                                               \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        FDS_FREE(_da->items);                                                     \
        _da->items = NULL;                                                        \
        _da->count = 0;                                                           \
        _da->capacity = 0;                                                        \
    } while (0)

#define da_clear(da)                                                              \
    do                                                                            \
    {                                                                             \
        (da)->count = 0;                                                          \
    } while (0)

#define da_empty(da) ((da)->count == 0)
#define da_back(da) (assert(FDS_DA_VALID(da) && (da)->count > 0),               \
                     (da)->items[(da)->count - 1])
#define da_front(da) (assert(FDS_DA_VALID(da) && (da)->count > 0),              \
                      (da)->items[0])

#define da_reserve(da, cap)                                                       \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da_reserve_target = (da);                                \
        usize _reserve_capacity = (usize)(cap);                                  \
        if (!FDS_DA_VALID(_da_reserve_target))                                    \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_reserve");       \
            break;                                                                \
        }                                                                         \
        if (_reserve_capacity > _da_reserve_target->capacity)                     \
        {                                                                         \
            da_realloc(_da_reserve_target, _reserve_capacity);                                                \
            if (_da_reserve_target->capacity < _reserve_capacity)                                             \
                break;                                                            \
        }                                                                         \
    } while (0)

#define da_pop(da) (assert(FDS_DA_VALID(da) && (da)->count > 0),                \
                    (da)->items[--(da)->count])

#define da_insert(da, index, value)                                               \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        __typeof__(*_da->items) _value = (value);                                 \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_insert");         \
            break;                                                                \
        }                                                                         \
        if (_index > _da->count || _da->count == SIZE_MAX)                       \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array insert");                      \
            break;                                                                \
        }                                                                         \
        if (_da->count == _da->capacity)                                           \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            if (_cap < _da->count + 1)                                            \
                _cap = _da->count + 1;                                            \
            else if (_cap <= SIZE_MAX / 2)                                        \
                _cap *= 2;                                                        \
            else                                                                  \
                _cap = _da->count + 1;                                            \
            da_realloc(_da, _cap);                                                \
            if (_da->capacity < _da->count + 1)                                   \
                break;                                                            \
        }                                                                         \
        memmove(&_da->items[_index + 1], &_da->items[_index],                     \
                (_da->count - _index) * sizeof(*_da->items));                     \
        _da->items[_index] = _value;                                              \
        ++_da->count;                                                             \
    } while (0)

#define da_remove(da, index)                                                      \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_remove");         \
            break;                                                                \
        }                                                                         \
        if (_index >= _da->count)                                                 \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array remove");                     \
            break;                                                                \
        }                                                                         \
        memmove(&_da->items[_index], &_da->items[_index + 1],                     \
                (_da->count - _index - 1) * sizeof(*_da->items));                 \
        --_da->count;                                                             \
    } while (0)

#define da_swap_remove(da, index)                                                 \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_swap_remove");    \
            break;                                                                \
        }                                                                         \
        if (_index >= _da->count)                                                 \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array swap-remove");                \
            break;                                                                \
        }                                                                         \
        _da->items[_index] = _da->items[_da->count - 1];                          \
        --_da->count;                                                             \
    } while (0)

#define da_clone(dst, src)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(dst) _dst = (dst);                                             \
        __typeof__(src) _src = (src);                                             \
        if (!FDS_DA_VALID(_dst) || !FDS_DA_VALID(_src))                            \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_clone");          \
            break;                                                                \
        }                                                                         \
        if (_dst != _src)                                                         \
        {                                                                         \
            usize _count = _src->count;                                           \
            da_reserve(_dst, _count);                                             \
            if (_dst->capacity < _count)                                          \
                break;                                                            \
            if (_count > 0)                                                       \
                memmove(_dst->items, _src->items,                                \
                        _count * sizeof(*_src->items));                          \
            _dst->count = _count;                                                 \
        }                                                                         \
    } while (0)

#define da_append(da, ptr, cnt)                                                   \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        const __typeof__(*_da->items) *_src = (ptr);                              \
        usize _cnt = (usize)(cnt);                                                \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_append");         \
            break;                                                                \
        }                                                                         \
        if (_cnt > 0)                                                             \
        {                                                                         \
            usize _new_count;                                                     \
            if (!_src || _cnt > SIZE_MAX / sizeof(*_da->items) ||                \
                _da->count > SIZE_MAX / sizeof(*_da->items) ||                    \
                !safe_add(_da->count, _cnt, &_new_count))                         \
            {                                                                     \
                fds_log(FFATAL, "Invalid or oversized dynamic array append");    \
                break;                                                            \
            }                                                                     \
            bool _self = false;                                                   \
            usize _offset = 0;                                                    \
            if (_da->items)                                                       \
            {                                                                     \
                uintptr_t _base = (uintptr_t)_da->items;                          \
                uintptr_t _address = (uintptr_t)_src;                            \
                if (_address >= _base &&                                          \
                    _address - _base <= _da->count * sizeof(*_da->items))        \
                {                                                                 \
                    uintptr_t _diff = _address - _base;                          \
                    if (_diff % sizeof(*_da->items) != 0)                        \
                    {                                                             \
                        fds_log(FFATAL, "Misaligned dynamic array append source"); \
                        break;                                                    \
                    }                                                             \
                    _offset = (usize)(_diff / sizeof(*_da->items));               \
                    if (_offset > _da->count || _cnt > _da->count - _offset)      \
                    {                                                             \
                        fds_log(FFATAL, "Invalid dynamic array append range");   \
                        break;                                                    \
                    }                                                             \
                    _self = true;                                                 \
                }                                                                 \
            }                                                                     \
            da_reserve(_da, _new_count);                                          \
            if (_da->capacity < _new_count)                                       \
                break;                                                            \
            if (_self)                                                            \
                _src = _da->items + _offset;                                      \
            memmove(_da->items + _da->count, _src,                                \
                    _cnt * sizeof(*_da->items));                                  \
            _da->count = _new_count;                                              \
        }                                                                         \
    } while (0)

#define da_push(da, value)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        __typeof__(*_da->items) _value = (value);                                 \
        usize _need;                                                              \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_push");           \
            break;                                                                \
        }                                                                         \
        if (!safe_add(_da->count, 1, &_need))                                    \
        {                                                                         \
            fds_log(FFATAL, "Dynamic array count overflow");                     \
            break;                                                                \
        }                                                                         \
        if (_need > _da->capacity)                                                \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            while (_cap < _need)                                                  \
            {                                                                     \
                if (_cap > SIZE_MAX / 2)                                          \
                {                                                                 \
                    _cap = _need;                                                 \
                    break;                                                        \
                }                                                                 \
                _cap *= 2;                                                        \
            }                                                                     \
            da_realloc(_da, _cap);                                                \
            if (_da->capacity < _need)                                            \
                break;                                                            \
        }                                                                         \
        _da->items[_da->count++] = _value;                                        \
    } while (0)

#define da_grow(da, extra)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _extra = (usize)(extra);                                            \
        usize _need;                                                              \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_grow");           \
            break;                                                                \
        }                                                                         \
        if (!safe_add(_da->count, _extra, &_need))                               \
        {                                                                         \
            fds_log(FFATAL, "Dynamic array count overflow");                     \
            break;                                                                \
        }                                                                         \
        if (_need > _da->capacity)                                                \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            while (_cap < _need)                                                  \
            {                                                                     \
                if (_cap > SIZE_MAX / 2)                                          \
                {                                                                 \
                    _cap = _need;                                                 \
                    break;                                                        \
                }                                                                 \
                _cap *= 2;                                                        \
            }                                                                     \
            da_realloc(_da, _cap);                                                \
            if (_da->capacity < _need)                                            \
                break;                                                            \
        }                                                                         \
    } while (0)

#define da_resize(da, size)                                                      \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _new_size = (usize)(size);                                          \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_resize");         \
            break;                                                                \
        }                                                                         \
        usize _old_count = _da->count;                                            \
        da_reserve(_da, _new_size);                                               \
        if (_da->capacity < _new_size)                                            \
            break;                                                                \
        _da->count = _new_size;                                                   \
        if (_new_size > _old_count)                                               \
            memset(_da->items + _old_count, 0,                                    \
                   (_new_size - _old_count) * sizeof(*_da->items));               \
    } while (0)


/* Allocator-aware counterparts of the remaining da_* operations. */
#define da_a_pop(da) (assert(FDS_DA_VALID(da) && (da)->count > 0),                \
                    (da)->items[--(da)->count])

#define da_a_insert(da, index, value)                                               \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        __typeof__(*_da->items) _value = (value);                                 \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_insert");         \
            break;                                                                \
        }                                                                         \
        if (_index > _da->count || _da->count == SIZE_MAX)                       \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array insert");                      \
            break;                                                                \
        }                                                                         \
        if (_da->count == _da->capacity)                                           \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            if (_cap < _da->count + 1)                                            \
                _cap = _da->count + 1;                                            \
            else if (_cap <= SIZE_MAX / 2)                                        \
                _cap *= 2;                                                        \
            else                                                                  \
                _cap = _da->count + 1;                                            \
            da_a_realloc(_da, _cap);                                                \
            if (_da->capacity < _da->count + 1)                                   \
                break;                                                            \
        }                                                                         \
        memmove(&_da->items[_index + 1], &_da->items[_index],                     \
                (_da->count - _index) * sizeof(*_da->items));                     \
        _da->items[_index] = _value;                                              \
        ++_da->count;                                                             \
    } while (0)

#define da_a_remove(da, index)                                                      \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_remove");         \
            break;                                                                \
        }                                                                         \
        if (_index >= _da->count)                                                 \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array remove");                     \
            break;                                                                \
        }                                                                         \
        memmove(&_da->items[_index], &_da->items[_index + 1],                     \
                (_da->count - _index - 1) * sizeof(*_da->items));                 \
        --_da->count;                                                             \
    } while (0)

#define da_a_swap_remove(da, index)                                                 \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _index = (usize)(index);                                            \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_swap_remove");    \
            break;                                                                \
        }                                                                         \
        if (_index >= _da->count)                                                 \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array swap-remove");                \
            break;                                                                \
        }                                                                         \
        _da->items[_index] = _da->items[_da->count - 1];                          \
        --_da->count;                                                             \
    } while (0)

#define da_a_clone(dst, src)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(dst) _dst = (dst);                                             \
        __typeof__(src) _src = (src);                                             \
        if (!FDS_DA_VALID(_dst) || !FDS_DA_VALID(_src))                            \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_clone");          \
            break;                                                                \
        }                                                                         \
        if (_dst != _src)                                                         \
        {                                                                         \
            usize _count = _src->count;                                           \
            da_a_reserve(_dst, _count);                                             \
            if (_dst->capacity < _count)                                          \
                break;                                                            \
            if (_count > 0)                                                       \
                memmove(_dst->items, _src->items,                                \
                        _count * sizeof(*_src->items));                          \
            _dst->count = _count;                                                 \
        }                                                                         \
    } while (0)

#define da_a_append(da, ptr, cnt)                                                   \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        const __typeof__(*_da->items) *_src = (ptr);                              \
        usize _cnt = (usize)(cnt);                                                \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_append");         \
            break;                                                                \
        }                                                                         \
        if (_cnt > 0)                                                             \
        {                                                                         \
            usize _new_count;                                                     \
            if (!_src || _cnt > SIZE_MAX / sizeof(*_da->items) ||                \
                _da->count > SIZE_MAX / sizeof(*_da->items) ||                    \
                !safe_add(_da->count, _cnt, &_new_count))                         \
            {                                                                     \
                fds_log(FFATAL, "Invalid or oversized dynamic array append");    \
                break;                                                            \
            }                                                                     \
            bool _self = false;                                                   \
            usize _offset = 0;                                                    \
            if (_da->items)                                                       \
            {                                                                     \
                uintptr_t _base = (uintptr_t)_da->items;                          \
                uintptr_t _address = (uintptr_t)_src;                            \
                if (_address >= _base &&                                          \
                    _address - _base <= _da->count * sizeof(*_da->items))        \
                {                                                                 \
                    uintptr_t _diff = _address - _base;                          \
                    if (_diff % sizeof(*_da->items) != 0)                        \
                    {                                                             \
                        fds_log(FFATAL, "Misaligned dynamic array append source"); \
                        break;                                                    \
                    }                                                             \
                    _offset = (usize)(_diff / sizeof(*_da->items));               \
                    if (_offset > _da->count || _cnt > _da->count - _offset)      \
                    {                                                             \
                        fds_log(FFATAL, "Invalid dynamic array append range");   \
                        break;                                                    \
                    }                                                             \
                    _self = true;                                                 \
                }                                                                 \
            }                                                                     \
            da_a_reserve(_da, _new_count);                                          \
            if (_da->capacity < _new_count)                                       \
                break;                                                            \
            if (_self)                                                            \
                _src = _da->items + _offset;                                      \
            memmove(_da->items + _da->count, _src,                                \
                    _cnt * sizeof(*_da->items));                                  \
            _da->count = _new_count;                                              \
        }                                                                         \
    } while (0)

#define da_a_push(da, value)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        __typeof__(*_da->items) _value = (value);                                 \
        usize _need;                                                              \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_push");           \
            break;                                                                \
        }                                                                         \
        if (!safe_add(_da->count, 1, &_need))                                    \
        {                                                                         \
            fds_log(FFATAL, "Dynamic array count overflow");                     \
            break;                                                                \
        }                                                                         \
        if (_need > _da->capacity)                                                \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            while (_cap < _need)                                                  \
            {                                                                     \
                if (_cap > SIZE_MAX / 2)                                          \
                {                                                                 \
                    _cap = _need;                                                 \
                    break;                                                        \
                }                                                                 \
                _cap *= 2;                                                        \
            }                                                                     \
            da_a_realloc(_da, _cap);                                                \
            if (_da->capacity < _need)                                            \
                break;                                                            \
        }                                                                         \
        _da->items[_da->count++] = _value;                                        \
    } while (0)

#define da_a_grow(da, extra)                                                        \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _extra = (usize)(extra);                                            \
        usize _need;                                                              \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_grow");           \
            break;                                                                \
        }                                                                         \
        if (!safe_add(_da->count, _extra, &_need))                               \
        {                                                                         \
            fds_log(FFATAL, "Dynamic array count overflow");                     \
            break;                                                                \
        }                                                                         \
        if (_need > _da->capacity)                                                \
        {                                                                         \
            usize _cap = _da->capacity ? _da->capacity : 4;                       \
            while (_cap < _need)                                                  \
            {                                                                     \
                if (_cap > SIZE_MAX / 2)                                          \
                {                                                                 \
                    _cap = _need;                                                 \
                    break;                                                        \
                }                                                                 \
                _cap *= 2;                                                        \
            }                                                                     \
            da_a_realloc(_da, _cap);                                                \
            if (_da->capacity < _need)                                            \
                break;                                                            \
        }                                                                         \
    } while (0)

#define da_a_resize(da, size)                                                      \
    do                                                                            \
    {                                                                             \
        __typeof__(da) _da = (da);                                                \
        usize _new_size = (usize)(size);                                          \
        if (!FDS_DA_VALID(_da))                                                   \
        {                                                                         \
            fds_log(FFATAL, "Invalid dynamic array state in da_a_resize");         \
            break;                                                                \
        }                                                                         \
        usize _old_count = _da->count;                                            \
        da_a_reserve(_da, _new_size);                                               \
        if (_da->capacity < _new_size)                                            \
            break;                                                                \
        _da->count = _new_size;                                                   \
        if (_new_size > _old_count)                                               \
            memset(_da->items + _old_count, 0,                                    \
                   (_new_size - _old_count) * sizeof(*_da->items));               \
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

    static bool flag_parse_bool_sv(SV val, bool *out)
    {
        if (val.count == 0 || sv_eq_cstr(val, "true"))
        {
            if (out) *out = true;
            return true;
        }
        if (sv_eq_cstr(val, "false"))
        {
            if (out) *out = false;
            return true;
        }
        return false;
    }

    static bool flag_parse_int_sv(SV val, s32 *out)
    {
        if (!val.count)
            return false;
        char buf[64];
        if (val.count >= sizeof(buf))
            return false;
        memcpy(buf, val.data, val.count);
        buf[val.count] = '\0';
        char *end = NULL;
        errno = 0;
        long v = strtol(buf, &end, 10);
        if (errno != 0 || end == buf || *end != '\0' ||
            v < INT32_MIN || v > INT32_MAX)
            return false;
        if (out) *out = (s32)v;
        return true;
    }

    static bool flag_parse_float_sv(SV val, f32 *out)
    {
        if (!val.count)
            return false;
        char buf[64];
        if (val.count >= sizeof(buf))
            return false;
        memcpy(buf, val.data, val.count);
        buf[val.count] = '\0';
        char *end = NULL;
        errno = 0;
        float v = strtof(buf, &end);
        if (errno != 0 || end == buf || *end != '\0')
            return false;
        if (out) *out = v;
        return true;
    }

    Flag *find_flag(FlagSet *fs, SV name)
    {
        for (usize i = 0; i < fs->count; i++)
            if (sv_eq_cstr(name, fs->items[i].name))
                return &fs->items[i];
        return NULL;
    }

    /* -------------------------------------------------------------------
     *  Validate a single flag value without mutating state
     * ------------------------------------------------------------------- */

    bool validate_flag_value(const Flag *f, SV val)
    {
        if (!f)
            return false;
        switch (f->type)
        {
        case FLAG_BOOL:
            return flag_parse_bool_sv(val, NULL);
        case FLAG_STRING:
        case FLAG_STRING_LIST:
        case FLAG_STRING_ARRAY:
            return true;
        case FLAG_INT:
        case FLAG_INT_LIST:
            return flag_parse_int_sv(val, NULL);
        case FLAG_FLOAT:
        case FLAG_FLOAT_LIST:
            return flag_parse_float_sv(val, NULL);
        default:
            return false;
        }
    }

    /* -------------------------------------------------------------------
     *  Set a single flag value (strictly validated; caller owns buffers)
     * ------------------------------------------------------------------- */

    bool set_flag_value(Flag *f, SV val)
    {
        if (!f || !f->ptr)
            return false;

        switch (f->type)
        {
        case FLAG_BOOL:
        {
            bool b = false;
            if (!flag_parse_bool_sv(val, &b))
            {
                fds_log(FERROR, "invalid boolean value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
                return false;
            }
            *(bool *)f->ptr = b;
            break;
        }
        case FLAG_STRING:
        {
            char **str = (char **)f->ptr;
            *str = sv_to_cstr(val);
            if (!*str)
            {
                fds_log(FERROR, "Out of memory setting flag -%s", f->name);
                return false;
            }
            break;
        }
        case FLAG_INT:
        {
            s32 v = 0;
            if (!flag_parse_int_sv(val, &v))
            {
                fds_log(FERROR, "invalid integer value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
                return false;
            }
            *(s32 *)f->ptr = v;
            break;
        }
        case FLAG_FLOAT:
        {
            f32 v = 0.0f;
            if (!flag_parse_float_sv(val, &v))
            {
                fds_log(FERROR, "invalid float value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
                return false;
            }
            *(f32 *)f->ptr = v;
            break;
        }
        case FLAG_STRING_LIST:
            da_push((da_SV *)f->ptr, val);
            break;
        case FLAG_STRING_ARRAY:
            if (!sa_push_sv((StringArray *)f->ptr, val))
            {
                fds_log(FERROR, "Out of memory appending to StringArray flag -%s",
                        f->name);
                return false;
            }
            break;
        case FLAG_INT_LIST:
        {
            s32 v = 0;
            if (!flag_parse_int_sv(val, &v))
            {
                fds_log(FERROR, "invalid integer value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
                return false;
            }
            da_push((da_int *)f->ptr, v);
            break;
        }
        case FLAG_FLOAT_LIST:
        {
            f32 v = 0.0f;
            if (!flag_parse_float_sv(val, &v))
            {
                fds_log(FERROR, "invalid float value for -%s: " SV_FMT, f->name,
                        SV_ARGS(val));
                return false;
            }
            da_push((da_float *)f->ptr, v);
            break;
        }
        default:
            return false;
        }
        f->set = true;
        return true;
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

        // Caller owns FLAG_STRING values and list buffers (da_SV, StringArray,
        // da_int, da_float) and must free them separately.
        for (usize i = 0; i < fs->count; i++)
        {
            FDS_FREE(fs->items[i].name);
            FDS_FREE(fs->items[i].defval);
            FDS_FREE(fs->items[i].usage);
        }

        if (fs->items)
        {
            FDS_FREE(fs->items);
        }

        if (fs->args)
        {
            FDS_FREE(fs->args);
        }

        FDS_FREE(fs);
    }

    void flagset_var(FlagSet *fs, FlagType type, void *ptr, const char *name,
                     const char *defval, const char *usage)
    {
        if (!fs || !ptr || !name)
        {
            fds_log(FERROR, "Invalid arguments passed to flagset_var");
            return;
        }

        const char *safe_defval = defval ? defval : "";
        const char *safe_usage = usage ? usage : "";

        Flag f;
        usize name_len = strlen(name) + 1;
        f.name = (char *)FDS_MALLOC(name_len);
        f.defval = fds_strdup(safe_defval);
        f.usage = fds_strdup(safe_usage);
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

        // For non-list types, set the default value without marking f.set = true.
        if (type == FLAG_STRING)
        {
            char **str = (char **)f.ptr;
            *str = defval ? fds_strdup(defval) : NULL;
        }
        else if (type != FLAG_STRING_LIST && type != FLAG_STRING_ARRAY &&
                 type != FLAG_INT_LIST && type != FLAG_FLOAT_LIST)
        {
            SV def_sv = sv_from_cstr(f.defval);
            if (!set_flag_value(&f, def_sv))
            {
                fds_log(FERROR, "Invalid default value for flag -%s: %s",
                        f.name, f.defval);
            }
            f.set = false;
        }

        da_push(fs, f);
    }

    void flagset_required(FlagSet *fs)
    {
        if (fs && fs->count > 0)
        {
            fs->items[fs->count - 1].required = true;
        }
    }

    FlagParseStatus flagset_parse_ex(FlagSet *fs, s32 argc, char **argv)
    {
        if (!fs || argc < 0 || (argc > 0 && !argv))
        {
            fds_log(FERROR, "Invalid arguments passed to flagset_parse_ex");
            return FLAG_PARSE_ERROR;
        }
        fs->name = argc > 0 ? argv[0] : NULL;

        /* Re-parsing replaces the previous positional-argument buffer. */
        FDS_FREE(fs->args);
        fs->args = NULL;
        fs->args_count = 0;
        fs->args_cap = 0;

        usize args_max = (usize)argc;
        if (args_max > SIZE_MAX / sizeof(SV))
        {
            fds_log(FERROR, "FlagSet argument array size overflow");
            return FLAG_PARSE_ERROR;
        }
        if (args_max > 0)
        {
            fs->args = (SV *)FDS_MALLOC(args_max * sizeof(SV));
            if (!fs->args)
            {
                fds_log(FERROR, "Out of memory while allocating FlagSet arguments");
                return FLAG_PARSE_ERROR;
            }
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

            // Treat negative numbers like -5 or -.5 as positional arguments.
            bool is_neg_number = (arg.count >= 2 && arg.data[0] == '-' &&
                                  (isdigit((unsigned char)arg.data[1]) ||
                                   (arg.data[1] == '.' && arg.count >= 3 &&
                                    isdigit((unsigned char)arg.data[2]))));

            if (!end_of_flags && !is_neg_number && sv_starts_with_char(arg, '-') && arg.count > 1)
            {
                SV rest = arg;

                while (sv_starts_with_char(rest, '-'))
                {
                    sv_consume_char(&rest, '-');
                }

                // Escaped flag syntax: -/flag or --/flag.
                // Validates syntax and value type, then ignores without applying.
                bool escaped = false;
                if (sv_starts_with_char(rest, '/'))
                {
                    escaped = true;
                    sv_consume_char(&rest, '/');
                }

                if (!escaped && (sv_eq_cstr(rest, "help") || sv_eq_cstr(rest, "h")))
                {
                    flagset_usage(fs);
                    return FLAG_PARSE_HELP;
                }

                SV name_sv, value_sv;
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
                    fds_log(FERROR, "flag provided but not defined: -%.*s",
                            (s32)name_sv.count, name_sv.data);
                    return FLAG_PARSE_ERROR;
                }

                if (f->type == FLAG_BOOL && eq_pos == SV_NPOS)
                {
                    value_sv = sv_new(); // empty means true
                }
                else if (eq_pos == SV_NPOS)
                {
                    i++;
                    if (i >= argc)
                    {
                        fds_log(FERROR, "flag needs an argument: -%s", f->name);
                        return FLAG_PARSE_ERROR;
                    }
                    value_sv = sv_from_cstr(argv[i]);
                }

                if (escaped)
                {
                    if (!validate_flag_value(f, value_sv))
                    {
                        fds_log(FERROR, "invalid value for escaped flag -/%s: " SV_FMT,
                                f->name, SV_ARGS(value_sv));
                        return FLAG_PARSE_ERROR;
                    }
                }
                else
                {
                    if (!set_flag_value(f, value_sv))
                    {
                        return FLAG_PARSE_ERROR;
                    }
                }
            }
            else
            {
                if (fs->args_count >= fs->args_cap)
                {
                    usize new_cap = fs->args_cap ? fs->args_cap : 4;
                    if (fs->args_cap && fs->args_cap > SIZE_MAX / 2)
                    {
                        fds_log(FERROR, "FlagSet argument capacity overflow");
                        return FLAG_PARSE_ERROR;
                    }
                    if (fs->args_cap)
                        new_cap *= 2;
                    if (new_cap > SIZE_MAX / sizeof(SV))
                    {
                        fds_log(FERROR, "FlagSet argument allocation size overflow");
                        return FLAG_PARSE_ERROR;
                    }
                    SV *new_args =
                        (SV *)FDS_REALLOC(fs->args, new_cap * sizeof(SV));
                    if (!new_args)
                    {
                        fds_log(FERROR, "Out of memory while growing FlagSet arguments");
                        return FLAG_PARSE_ERROR;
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
                fds_log(FERROR, "Error: required flag -%s not provided", f->name);
                return FLAG_PARSE_ERROR;
            }
        }

        return FLAG_PARSE_OK;
    }

    FlagParseStatus flagset_parse_sa(FlagSet *fs, const StringArray *args)
    {
        if (!fs || !args)
        {
            fds_log(FERROR, "Invalid arguments passed to flagset_parse_sa");
            return FLAG_PARSE_ERROR;
        }
        if (args->size > (usize)INT32_MAX)
        {
            fds_log(FERROR, "Too many arguments passed to flagset_parse_sa");
            return FLAG_PARSE_ERROR;
        }
        return flagset_parse_ex(fs, (s32)args->size, args->data);
    }

    void flagset_parse(FlagSet *fs, s32 argc, char **argv)
    {
        FlagParseStatus status = flagset_parse_ex(fs, argc, argv);
        if (status == FLAG_PARSE_HELP)
        {
            exit(0);
        }
        if (status == FLAG_PARSE_ERROR)
        {
            flagset_usage(fs);
            exit(2);
        }
    }

    usize flagset_narg(FlagSet *fs) { return fs ? fs->args_count : 0; }

    SV flagset_arg(FlagSet *fs, usize i)
    {
        if (!fs || i >= fs->args_count)
            return sv_new();
        return fs->args[i];
    }

    void flagset_usage(FlagSet *fs)
    {
        if (!fs)
            return;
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
            else if (f->type == FLAG_STRING_LIST || f->type == FLAG_STRING_ARRAY ||
                     f->type == FLAG_INT_LIST || f->type == FLAG_FLOAT_LIST)
                printf(" <value> (repeatable)");
            if (f->required)
                printf(" [required]");
            printf("\n\t%s (default: %s)\n", f->usage, f->defval);
        }
        printf("  -/flag [value]\n\tvalidate flag and value without applying it\n");
        printf("  -h, --help\n\tshow this help message\n");
    }

    // Flag parser fuctions End
    // ================================================================================================================

    // Fixed arena fuctions Start
    // ================================================================================================================

    FixedArena fixed_arena_create(usize capacity)
    {
        FixedArena arena = zero;
        if (capacity == 0)
            return arena;

        arena.data = (unsigned char *)FDS_MALLOC(capacity);
        if (!arena.data)
        {
            fds_log(FERROR, "Failed to create FixedArena (%zu bytes)", capacity);
            return (FixedArena)zero;
        }
        arena.capacity = capacity;
        return arena;
    }

    FixedArena fixed_arena_create_zero(usize capacity)
    {
        FixedArena arena = zero;
        if (capacity == 0)
            return arena;

        arena.data = (unsigned char *)FDS_CALLOC(1, capacity);
        if (!arena.data)
        {
            fds_log(FERROR, "Failed to create zeroed FixedArena (%zu bytes)", capacity);
            return (FixedArena)zero;
        }
        arena.capacity = capacity;
        return arena;
    }

    void fixed_arena_free(FixedArena *arena)
    {
        if (!arena)
            return;
        FDS_FREE(arena->data);
        arena->data = NULL;
        arena->offset = 0;
        arena->capacity = 0;
    }

    void fixed_arena_reset(FixedArena *arena)
    {
        if (arena)
            arena->offset = 0;
    }

    // Status information. Empty/uninitialized arenas report zero values.
    usize fixed_arena_used(const FixedArena *arena)
    {
        return arena ? arena->offset : 0;
    }

    usize fixed_arena_available(const FixedArena *arena)
    {
        if (!arena || arena->offset > arena->capacity)
            return 0;
        return arena->capacity - arena->offset;
    }

    s32 fixed_arena_is_empty(const FixedArena *arena)
    {
        return !arena || arena->offset == 0;
    }

    s32 fixed_arena_contains(const FixedArena *arena, const void *ptr)
    {
        if (!arena || !arena->data || !ptr || arena->offset > arena->capacity)
            return 0;

        uintptr_t begin = (uintptr_t)arena->data;
        uintptr_t address = (uintptr_t)ptr;
        if (arena->offset > UINTPTR_MAX - begin)
            return 0;
        return address >= begin && address < begin + arena->offset;
    }

    FixedArenaMark fixed_arena_mark(const FixedArena *arena)
    {
        return arena ? arena->offset : 0;
    }

    void fixed_arena_restore(FixedArena *arena, FixedArenaMark mark)
    {
        if (!arena || mark > arena->offset || mark > arena->capacity)
        {
            fds_log(FERROR, "Invalid FixedArena restore mark");
            return;
        }
        arena->offset = mark;
    }

    // Main allocator. Alignment must be a non-zero power of two.
    void *fixed_arena_alloc_align(FixedArena *arena, usize size, usize alignment)
    {
        if (!arena || !arena->data || arena->offset > arena->capacity ||
            size == 0 || alignment == 0 ||
            (alignment & (alignment - 1)) != 0)
        {
            fds_log(FERROR, "Invalid FixedArena allocation request");
            return NULL;
        }

        uintptr_t base = (uintptr_t)arena->data;
        if (arena->offset > UINTPTR_MAX - base)
        {
            fds_log(FERROR, "FixedArena address overflow");
            return NULL;
        }
        uintptr_t ptr = base + arena->offset;
        if (ptr > UINTPTR_MAX - (alignment - 1))
        {
            fds_log(FERROR, "FixedArena alignment overflow");
            return NULL;
        }
        uintptr_t aligned = (ptr + alignment - 1) & ~(uintptr_t)(alignment - 1);
        usize padding = (usize)(aligned - ptr);
        usize available = arena->capacity - arena->offset;
        if (padding > available || size > available - padding)
        {
            fds_log(FERROR, "FixedArena out of memory (capacity %zu, needed %zu)",
                    arena->capacity, size);
            return NULL;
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
        if (!ptr)
            return NULL;
        memset(ptr, 0, size);
        return ptr;
    }

    void *fixed_arena_alloc_array(FixedArena *arena, usize count,
                                  usize element_size)
    {
        if (count == 0 || element_size == 0)
            return NULL;
        if (element_size > SIZE_MAX / count)
        {
            fds_log(FERROR, "FixedArena array size overflow");
            return NULL;
        }
        return fixed_arena_alloc(arena, count * element_size);
    }

    void *fixed_arena_memdup(FixedArena *arena, const void *src, usize size)
    {
        if (size == 0)
            return NULL;
        if (!src)
        {
            fds_log(FERROR, "NULL source passed to fixed_arena_memdup");
            return NULL;
        }
        void *dst = fixed_arena_alloc(arena, size);
        if (!dst)
            return NULL;
        memcpy(dst, src, size);
        return dst;
    }

    char *fixed_arena_strndup(FixedArena *arena, const char *str, usize len)
    {
        usize size;
        if (!safe_add(len, 1, &size) || (len > 0 && !str))
        {
            fds_log(FERROR, "Invalid or oversized FixedArena string");
            return NULL;
        }

        char *dst = (char *)fixed_arena_alloc(arena, size);
        if (!dst)
            return NULL;
        if (len > 0)
            memcpy(dst, str, len);
        dst[len] = '\0';
        return dst;
    }

    char *fixed_arena_strdup(FixedArena *arena, const char *str)
    {
        if (!str)
            return NULL;
        return fixed_arena_strndup(arena, str, strlen(str));
    }

    // Fixed arena fuctions End
    // ================================================================================================================

    // Growing arena fuctions Start
    // ==============================================================================================================

    static GrowingArenaBlock *growing_arena_block_create(size_t capacity)
    {
        if (capacity == 0)
            capacity = 1;
        GrowingArenaBlock *block = (GrowingArenaBlock *)FDS_MALLOC(sizeof(*block));
        if (!block)
            return NULL;

        block->data = (unsigned char *)FDS_MALLOC(capacity);
        if (!block->data)
        {
            FDS_FREE(block);
            fds_log(FERROR, "GrowingArena: failed to allocate block data (%zu bytes)",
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
            if (block->offset > UINTPTR_MAX - begin)
                continue;
            uintptr_t end = begin + block->offset;
            if (address >= begin && address < end)
                return block;
        }

        return NULL;
    }

    GrowingArena growing_arena_create(size_t initial_capacity)
    {
        GrowingArena arena = zero;
        if (initial_capacity == 0)
            initial_capacity = 1;
        GrowingArenaBlock *block = growing_arena_block_create(initial_capacity);
        if (!block)
        {
            fds_log(FERROR, "Failed to create GrowingArena");
            return arena;
        }
        arena.first = block;
        arena.current = block;
        arena.initial_capacity = initial_capacity;
        return arena;
    }

    void growing_arena_free(GrowingArena *arena)
    {
        if (!arena)
            return;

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
        if (!arena)
            return;

        /* Keep all blocks for reuse. alloc_align() must walk this chain after
         * reset; replacing first->next would orphan the old blocks. */
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
            block->offset = 0;

        arena->current = arena->first;
    }

    size_t growing_arena_used(const GrowingArena *arena)
    {
        if (!arena)
            return 0;
        size_t total = 0;
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
        {
            if (total > SIZE_MAX - block->offset)
            {
                fds_log(FERROR, "GrowingArena used size overflow");
                return SIZE_MAX;
            }
            total += block->offset;
        }
        return total;
    }

    size_t growing_arena_capacity(const GrowingArena *arena)
    {
        if (!arena)
            return 0;
        size_t total = 0;
        for (GrowingArenaBlock *block = arena->first; block; block = block->next)
        {
            if (total > SIZE_MAX - block->capacity)
            {
                fds_log(FERROR, "GrowingArena capacity overflow");
                return SIZE_MAX;
            }
            total += block->capacity;
        }
        return total;
    }

    size_t growing_arena_available(const GrowingArena *arena)
    {
        size_t capacity = growing_arena_capacity(arena);
        size_t used = growing_arena_used(arena);
        return used > capacity ? 0 : capacity - used;
    }

    int growing_arena_is_empty(const GrowingArena *arena)
    {
        if (!arena)
            return 1;
        for (const GrowingArenaBlock *block = arena->first; block;
             block = block->next)
        {
            if (block->offset != 0)
                return 0;
        }
        return 1;
    }

    int growing_arena_contains(const GrowingArena *arena, const void *ptr)
    {
        return growing_arena_find_block(arena, ptr) != NULL;
    }

    GrowingArenaMark growing_arena_mark(const GrowingArena *arena)
    {
        GrowingArenaMark mark = zero;
        if (!arena || !arena->current)
            return mark;
        mark.block = arena->current;
        mark.offset = arena->current->offset;
        return mark;
    }

    void growing_arena_restore(GrowingArena *arena, GrowingArenaMark mark)
    {
        if (!arena || !mark.block)
        {
            fds_log(FERROR, "Invalid GrowingArena restore mark");
            return;
        }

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

        if (!found || mark.offset > mark.block->offset ||
            mark.offset > mark.block->capacity)
        {
            fds_log(FERROR, "GrowingArena restore mark does not belong to this arena");
            return;
        }

        mark.block->offset = mark.offset;
        for (block = mark.block->next; block; block = block->next)
            block->offset = 0;

        arena->current = mark.block;
    }

    void *growing_arena_alloc_align(GrowingArena *arena, size_t size,
                                    size_t alignment)
    {
        if (!arena || !arena->first || !arena->current || size == 0 ||
            alignment == 0 || (alignment & (alignment - 1)) != 0)
        {
            fds_log(FERROR, "Invalid GrowingArena allocation request");
            return NULL;
        }

        /* Reuse blocks already owned by the arena after reset() / restore(). */
        GrowingArenaBlock *block = arena->current;
        while (block)
        {
            if (!block->data || block->offset > block->capacity)
            {
                fds_log(FERROR, "Invalid GrowingArena block state");
                return NULL;
            }
            uintptr_t ptr = (uintptr_t)(block->data + block->offset);
            if (ptr > UINTPTR_MAX - (alignment - 1))
            {
                fds_log(FERROR, "GrowingArena alignment overflow");
                return NULL;
            }

            uintptr_t aligned =
                (ptr + alignment - 1) & ~(uintptr_t)(alignment - 1);
            size_t padding = (size_t)(aligned - ptr);
            size_t available = block->capacity - block->offset;

            if (padding <= available && size <= available - padding)
            {
                block->offset += padding;
                void *result = block->data + block->offset;
                block->offset += size;
                arena->current = block;
                return result;
            }
            if (!block->next)
                break;
            block = block->next;
        }

        /* Append at the actual tail; never discard an existing next-chain. */
        if (size > SIZE_MAX - (alignment - 1))
        {
            fds_log(FERROR, "GrowingArena allocation size overflow");
            return NULL;
        }
        size_t required = size + alignment - 1;
        size_t new_capacity = block->capacity > SIZE_MAX / 2
            ? required : block->capacity * 2;
        if (new_capacity < arena->initial_capacity)
            new_capacity = arena->initial_capacity;
        if (new_capacity < required)
            new_capacity = required;

        GrowingArenaBlock *new_block = growing_arena_block_create(new_capacity);
        if (!new_block)
            return NULL;
        block->next = new_block;
        arena->current = new_block;

        uintptr_t new_ptr = (uintptr_t)new_block->data;
        if (new_ptr > UINTPTR_MAX - (alignment - 1))
        {
            fds_log(FERROR, "GrowingArena alignment overflow");
            return NULL;
        }
        uintptr_t new_aligned =
            (new_ptr + alignment - 1) & ~(uintptr_t)(alignment - 1);
        size_t new_padding = (size_t)(new_aligned - new_ptr);
        if (new_padding > new_block->capacity ||
            size > new_block->capacity - new_padding)
        {
            fds_log(FERROR, "GrowingArena internal allocation size error");
            return NULL;
        }
        new_block->offset = new_padding + size;
        return new_block->data + new_padding;
    }

    void *growing_arena_alloc(GrowingArena *arena, size_t size)
    {
        return growing_arena_alloc_align(arena, size, sizeof(void *));
    }

    void *growing_arena_alloc_zero(GrowingArena *arena, size_t size)
    {
        if (size == 0)
            return NULL;
        void *ptr = growing_arena_alloc(arena, size);
        if (!ptr)
            return NULL;
        memset(ptr, 0, size);
        return ptr;
    }

    void *growing_arena_alloc_array(GrowingArena *arena, size_t count,
                                    size_t element_size)
    {
        if (count == 0)
            return NULL;
        if (element_size == 0)
            return NULL;
        if (element_size > SIZE_MAX / count)
        {
            fds_log(FERROR, "GrowingArena array size overflow");
            return NULL;
        }

        return growing_arena_alloc(arena, count * element_size);
    }

    void *growing_arena_memdup(GrowingArena *arena, const void *src, size_t size)
    {
        if (size == 0)
            return NULL;
        FDS_ASSERT(src != NULL, "src != NULL when size > 0");
        void *dst = growing_arena_alloc(arena, size);
        if (!dst)
            return NULL;
        memcpy(dst, src, size);
        return dst;
    }

    char *growing_arena_strndup(GrowingArena *arena, const char *str, size_t len)
    {
        size_t size;
        if (!safe_add(len, 1, &size) || (len > 0 && !str))
        {
            fds_log(FERROR, "Invalid or oversized GrowingArena string");
            return NULL;
        }

        char *dst = (char *)growing_arena_alloc(arena, size);
        if (!dst)
            return NULL;
        if (len > 0)
            memcpy(dst, str, len);
        dst[len] = '\0';
        return dst;
    }

    char *growing_arena_strdup(GrowingArena *arena, const char *str)
    {
        if (!str)
            return NULL;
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
            FixedArena arena = fixed_arena_create(
                temp_arena_capacity ? temp_arena_capacity : TEMP_ARENA_SIZE);
            if (!arena.data)
                return &temp_arena_instance;

            temp_arena_instance = arena;
            temp_arena_initialized = 1;
        }
        return &temp_arena_instance;
    }
    void _temp_arena_thread_cleanup(s32 *dummy)
    {
        (void)dummy;
        fds_thread_cleanup();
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

    /* Release thread-local scratch arenas. Safe to call more than once. */
    void fds_thread_cleanup(void)
    {
        fds_internal_arena_destroy();
        temp_arena_destroy();
    }

    char *temp_arena_sprintf(FixedArena *arena, const char *fmt, ...)
    {
        if (!arena || !fmt)
            return NULL;

        SB sb = sb_new();
        va_list args;
        va_start(args, fmt);
        fds_sb_vappendf(&sb, fmt, args);
        va_end(args);
        char *buf = fixed_arena_strndup(arena, sb.items ? sb.items : "", sb.count);
        sb_free(&sb);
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

    static void ini_set_parse_error(IniParseError *error, IniParseStatus status,
                                    usize line, usize column)
    {
        if (!error)
            return;
        error->status = status;
        error->line = line;
        error->column = column;
    }

    static bool ini_reserve_sections(IniConfig *config, usize needed)
    {
        if (!config || !FDS_DA_VALID(config) || needed > SIZE_MAX / sizeof(*config->items))
            return false;
        if (needed > config->capacity)
            da_reserve(config, needed);
        return config->capacity >= needed && FDS_DA_VALID(config);
    }

    static bool ini_reserve_pairs(IniSection *section, usize needed)
    {
        if (!section || !FDS_DA_VALID(section) || needed > SIZE_MAX / sizeof(*section->items))
            return false;
        if (needed > section->capacity)
            da_reserve(section, needed);
        return section->capacity >= needed && FDS_DA_VALID(section);
    }

    static IniSection *ini_find_section_view(IniConfig *config, SV name)
    {
        if (!config || !FDS_DA_VALID(config))
            return NULL;
        for (usize i = 0; i < config->count; ++i)
        {
            if (sv_eq(config->items[i].name, name))
                return &config->items[i];
        }
        return NULL;
    }

    static IniKV *ini_find_pair_view(IniSection *section, SV key)
    {
        if (!section || !FDS_DA_VALID(section))
            return NULL;
        for (usize i = 0; i < section->count; ++i)
        {
            if (sv_eq(section->items[i].key, key))
                return &section->items[i];
        }
        return NULL;
    }

    static IniSection *ini_add_section(IniConfig *config, SV name)
    {
        if (!config || !ini_reserve_sections(config, config->count + 1))
            return NULL;
        IniSection section = zero;
        section.name = name;
        config->items[config->count++] = section;
        return &config->items[config->count - 1];
    }

    static bool ini_store_pair(IniSection *section, SV key, SV value)
    {
        if (!section)
            return false;
        IniKV *existing = ini_find_pair_view(section, key);
        if (existing)
        {
            // Last assignment wins while the first occurrence keeps its order.
            existing->value = value;
            existing->save_state = 0;
            return true;
        }
        if (!ini_reserve_pairs(section, section->count + 1))
            return false;
        IniKV kv = zero;
        kv.key = key;
        kv.value = value;
        section->items[section->count++] = kv;
        return true;
    }

    static bool ini_is_hspace(char c)
    {
        return c == ' ' || c == '\t';
    }

    static SV ini_trim_hspace(SV value)
    {
        while (value.count && value.data && ini_is_hspace(value.data[0]))
        {
            ++value.data;
            --value.count;
        }
        while (value.count && value.data && ini_is_hspace(value.data[value.count - 1]))
            --value.count;
        if (!value.count)
            return sv_new();
        return value;
    }

    // Handles LF, CRLF and standalone CR without allocating.
    static bool ini_next_line(SV *text, SV *line)
    {
        if (!text || !line || !text->data || text->count == 0)
            return false;
        usize i = 0;
        while (i < text->count && text->data[i] != '\n' && text->data[i] != '\r')
            ++i;
        *line = sv_from_parts(text->data, i);
        usize advance = i;
        if (advance < text->count && text->data[advance] == '\r')
        {
            ++advance;
            if (advance < text->count && text->data[advance] == '\n')
                ++advance;
        }
        else if (advance < text->count && text->data[advance] == '\n')
            ++advance;
        sv_remove_prefix(text, advance);
        return true;
    }

    static bool ini_parse_header(SV line, SV *out_name)
    {
        if (!out_name)
            return false;
        line = ini_trim_hspace(line);
        if (line.count < 2 || line.data[0] != '[')
            return false;

        usize close = 1;
        while (close < line.count && line.data[close] != ']')
            ++close;
        if (close >= line.count)
            return false;

        usize tail_start = close + 1;
        SV tail = sv_from_parts(line.data + tail_start, line.count - tail_start);
        tail = ini_trim_hspace(tail);
        bool tail_separated = tail_start < line.count &&
                              ini_is_hspace(line.data[tail_start]);
        if (tail.count &&
            (!tail_separated || (tail.data[0] != ';' && tail.data[0] != '#')))
            return false;

        SV name = sv_from_parts(line.data + 1, close - 1);
        name = ini_trim_hspace(name);
        if (!name.count)
            return false;
        for (usize i = 0; i < name.count; ++i)
        {
            unsigned char c = (unsigned char)name.data[i];
            if (c == '[' || c == ']' || c < 0x20 || c == 0x7f)
                return false;
        }
        *out_name = name;
        return true;
    }

    // Decode a value. Bare values are views into the owned source buffer;
    // quoted values are decoded into the config arena.
    static bool ini_decode_value(IniConfig *config, SV raw, SV *out_value,
                                 bool *out_oom)
    {
        if (out_oom)
            *out_oom = false;
        if (!config || !out_value || (raw.count && !raw.data))
            return false;

        bool had_leading_space = raw.count && ini_is_hspace(raw.data[0]);
        raw = ini_trim_hspace(raw);
        if (!raw.count)
        {
            *out_value = sv_new();
            return true;
        }

        if (raw.data[0] != '"' && raw.data[0] != '\'')
        {
            usize end = raw.count;
            if (had_leading_space && (raw.data[0] == ';' || raw.data[0] == '#'))
                end = 0;
            else
            {
                for (usize i = 1; i < raw.count; ++i)
                {
                    if ((raw.data[i] == ';' || raw.data[i] == '#') &&
                        ini_is_hspace(raw.data[i - 1]))
                    {
                        end = i;
                        break;
                    }
                }
            }
            SV value = ini_trim_hspace(sv_from_parts(raw.data, end));
            *out_value = value;
            return true;
        }

        char quote = raw.data[0];
        if (raw.count == SIZE_MAX)
        {
            if (out_oom)
                *out_oom = true;
            return false;
        }
        char *decoded = (char *)growing_arena_alloc(&config->arena, raw.count + 1);
        if (!decoded)
        {
            if (out_oom)
                *out_oom = true;
            return false;
        }

        usize src = 1;
        usize dst = 0;
        bool closed = false;
        while (src < raw.count)
        {
            char c = raw.data[src++];
            if (c == quote)
            {
                closed = true;
                break;
            }
            if (c == '\\')
            {
                if (src >= raw.count)
                    return false;
                char escaped = raw.data[src++];
                switch (escaped)
                {
                    case '\\': decoded[dst++] = '\\'; break;
                    case '"': decoded[dst++] = '"'; break;
                    case '\'': decoded[dst++] = '\''; break;
                    case 'n': decoded[dst++] = '\n'; break;
                    case 'r': decoded[dst++] = '\r'; break;
                    case 't': decoded[dst++] = '\t'; break;
                    default: return false;
                }
            }
            else
            {
                if (c == '\0')
                    return false;
                decoded[dst++] = c;
            }
        }
        if (!closed)
            return false;

        usize tail_start = src;
        bool tail_separated = tail_start < raw.count &&
                              ini_is_hspace(raw.data[tail_start]);
        SV tail = ini_trim_hspace(sv_from_parts(raw.data + tail_start,
                                                raw.count - tail_start));
        if (tail.count &&
            (!tail_separated || (tail.data[0] != ';' && tail.data[0] != '#')))
            return false;

        decoded[dst] = '\0';
        *out_value = sv_from_parts(decoded, dst);
        return true;
    }

    static bool ini_parse_content(IniConfig *config, SV content,
                                  IniParseError *error)
    {
        if (!config || (!content.data && content.count))
        {
            ini_set_parse_error(error, INI_PARSE_INVALID_ARGUMENT, 0, 0);
            return false;
        }
        if (content.count)
        {
            const char *nul = (const char *)memchr(content.data, '\0', content.count);
            if (nul)
            {
                usize offset = (usize)(nul - content.data);
                usize line = 1;
                usize column = 1;
                for (usize i = 0; i < offset; ++i)
                {
                    if (content.data[i] == '\r')
                    {
                        ++line;
                        column = 1;
                        if (i + 1 < offset && content.data[i + 1] == '\n')
                            ++i;
                    }
                    else if (content.data[i] == '\n')
                    {
                        ++line;
                        column = 1;
                    }
                    else
                        ++column;
                }
                ini_set_parse_error(error, INI_PARSE_EMBEDDED_NUL, line, column);
                return false;
            }
        }

        IniSection *current = ini_add_section(config, sv_from_cstr("GLOBAL"));
        if (!current)
        {
            ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY, 0, 0);
            return false;
        }

        // UTF-8 BOM is accepted only at the beginning of the document.
        if (content.count >= 3 &&
            (u8)content.data[0] == 0xEF && (u8)content.data[1] == 0xBB &&
            (u8)content.data[2] == 0xBF)
            sv_remove_prefix(&content, 3);

        usize line_number = 0;
        SV raw_line;
        while (ini_next_line(&content, &raw_line))
        {
            ++line_number;
            usize indentation = 0;
            while (indentation < raw_line.count &&
                   ini_is_hspace(raw_line.data[indentation]))
                ++indentation;
            SV line = ini_trim_hspace(sv_from_parts(raw_line.data + indentation,
                                                    raw_line.count - indentation));
            if (!line.count || line.data[0] == ';' || line.data[0] == '#')
                continue;

            if (line.data[0] == '[')
            {
                SV section_name;
                if (!ini_parse_header(line, &section_name))
                {
                    ini_set_parse_error(error, INI_PARSE_INVALID_SECTION,
                                        line_number, indentation + 1);
                    return false;
                }
                current = ini_find_section_view(config, section_name);
                if (!current)
                    current = ini_add_section(config, section_name);
                if (!current)
                {
                    ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY,
                                        line_number, indentation + 1);
                    return false;
                }
                continue;
            }

            usize equal = 0;
            while (equal < line.count && line.data[equal] != '=')
                ++equal;
            if (equal == line.count)
            {
                ini_set_parse_error(error, INI_PARSE_UNEXPECTED_TOKEN,
                                    line_number, indentation + 1);
                return false;
            }

            SV key = ini_trim_hspace(sv_from_parts(line.data, equal));
            if (!key.count)
            {
                ini_set_parse_error(error, INI_PARSE_INVALID_KEY,
                                    line_number, indentation + 1);
                return false;
            }
            for (usize i = 0; i < key.count; ++i)
            {
                unsigned char c = (unsigned char)key.data[i];
                if (c == '[' || c == ']' || c < 0x20 || c == 0x7f)
                {
                    ini_set_parse_error(error, INI_PARSE_INVALID_KEY,
                                        line_number, indentation + i + 1);
                    return false;
                }
            }

            SV raw_value = sv_from_parts(line.data + equal + 1,
                                         line.count - equal - 1);
            SV value;
            bool oom = false;
            if (!ini_decode_value(config, raw_value, &value, &oom))
            {
                ini_set_parse_error(error,
                                    oom ? INI_PARSE_OUT_OF_MEMORY : INI_PARSE_INVALID_VALUE,
                                    line_number, indentation + equal + 2);
                return false;
            }

            if (!ini_store_pair(current, key, value))
            {
                ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY,
                                    line_number, indentation + 1);
                return false;
            }
        }
        ini_set_parse_error(error, INI_PARSE_OK, 0, 0);
        return true;
    }

    bool ini_parse_sv_ex(SV content, IniConfig *out_config,
                         IniParseError *error)
    {
        if (error)
            *error = (IniParseError){INI_PARSE_OK, 0, 0};
        if (!out_config)
        {
            ini_set_parse_error(error, INI_PARSE_INVALID_ARGUMENT, 0, 0);
            return false;
        }
        *out_config = (IniConfig)zero;
        if ((!content.data && content.count) || content.count == SIZE_MAX)
        {
            ini_set_parse_error(error, INI_PARSE_INVALID_ARGUMENT, 0, 0);
            return false;
        }
        out_config->arena = growing_arena_create(content.count + 1);
        if (!out_config->arena.first)
        {
            ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY, 0, 0);
            return false;
        }

        char *copy = (char *)growing_arena_alloc(&out_config->arena, content.count + 1);
        if (!copy)
        {
            ini_free(out_config);
            ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY, 0, 0);
            return false;
        }
        if (content.count)
            memcpy(copy, content.data, content.count);
        copy[content.count] = '\0';

        if (!ini_parse_content(out_config,
                               sv_from_parts(copy, content.count), error))
        {
            ini_free(out_config);
            return false;
        }
        return true;
    }

    bool ini_parse_sb_ex(const SB *content, IniConfig *out_config,
                         IniParseError *error)
    {
        if (!content || content->count > content->capacity ||
            (content->count && !content->items))
        {
            if (out_config)
                *out_config = (IniConfig)zero;
            ini_set_parse_error(error, INI_PARSE_INVALID_ARGUMENT, 0, 0);
            return false;
        }
        return ini_parse_sv_ex(sb_to_sv(content), out_config, error);
    }

    bool ini_parse_ex(const char *filepath, IniConfig *out_config,
                      IniParseError *error)
    {
        if (!out_config || !filepath || !filepath[0])
        {
            if (out_config)
                *out_config = (IniConfig)zero;
            ini_set_parse_error(error, INI_PARSE_INVALID_ARGUMENT, 0, 0);
            return false;
        }
        if (error)
            *error = (IniParseError){INI_PARSE_OK, 0, 0};

        *out_config = (IniConfig)zero;
        out_config->arena = growing_arena_create(4 * KB);
        if (!out_config->arena.first)
        {
            ini_set_parse_error(error, INI_PARSE_OUT_OF_MEMORY, 0, 0);
            return false;
        }

        SV content;
        if (fds_file_read_to_growing_arena(filepath, &out_config->arena, &content) != 0)
        {
            ini_free(out_config);
            ini_set_parse_error(error, INI_PARSE_IO_ERROR, 0, 0);
            return false;
        }
        if (!ini_parse_content(out_config, content, error))
        {
            ini_free(out_config);
            return false;
        }
        return true;
    }

    const char *ini_parse_status_str(IniParseStatus status)
    {
        switch (status)
        {
            case INI_PARSE_OK: return "success";
            case INI_PARSE_INVALID_ARGUMENT: return "invalid argument";
            case INI_PARSE_IO_ERROR: return "file I/O error";
            case INI_PARSE_OUT_OF_MEMORY: return "out of memory";
            case INI_PARSE_EMBEDDED_NUL: return "embedded NUL byte";
            case INI_PARSE_INVALID_SECTION: return "invalid section header";
            case INI_PARSE_INVALID_KEY: return "invalid key";
            case INI_PARSE_INVALID_VALUE: return "invalid value";
            case INI_PARSE_UNEXPECTED_TOKEN: return "unexpected token";
            default: return "unknown INI parse error";
        }
    }

    IniConfig ini_parse_sv(SV content)
    {
        IniConfig config = zero;
        (void)ini_parse_sv_ex(content, &config, NULL);
        return config;
    }

    IniConfig ini_parse_sb(const SB *content)
    {
        IniConfig config = zero;
        (void)ini_parse_sb_ex(content, &config, NULL);
        return config;
    }

    IniConfig ini_parse(const char *filepath)
    {
        IniConfig config = zero;
        (void)ini_parse_ex(filepath, &config, NULL);
        return config;
    }

    // Memory release function (we use a direct loop) INI
    void ini_free(IniConfig *config)
    {
        if (!config)
            return;
        if (FDS_DA_VALID(config))
        {
            for (usize i = 0; i < config->count; ++i)
                da_free(&config->items[i]);
        }
        da_free(config);
        growing_arena_free(&config->arena);
    }

    // Helper function for debugging INI output
    void ini_print(const IniConfig *config)
    {
        if (!config || !FDS_DA_VALID(config))
            return;
        da_foreach(IniSection, sec, config)
        {
            if (sv_eq_cstr(sec->name, "GLOBAL") && sec->count == 0)
                continue;
            printf("[" SV_FMT "]\n", SV_ARGS(sec->name));
            da_foreach(IniKV, kv, sec)
                printf("  " SV_FMT " = " SV_FMT "\n", SV_ARGS(kv->key),
                       SV_ARGS(kv->value));
        }
    }

    static const char *ini_section_name(const char *section);

    // Get value from config return SV
    SV ini_get(const IniConfig *config, const char *section, const char *key)
    {
        if (!config || !FDS_DA_VALID(config) || !key)
            return sv_new();
        SV target_sec = sv_from_cstr(ini_section_name(section));
        SV target_key = sv_from_cstr(key);
        for (usize i = 0; i < config->count; ++i)
        {
            const IniSection *sec = &config->items[i];
            if (!sv_eq(sec->name, target_sec))
                continue;
            for (usize j = 0; j < sec->count; ++j)
                if (sv_eq(sec->items[j].key, target_key))
                    return sec->items[j].value;
        }
        return sv_new();
    }

    SV ini_get_sv(const IniConfig *config, const char *section, const char *key,
                  const char *default_val)
    {
        SV value = ini_get(config, section, key);
        if (!value.count)
        {
            // Empty values are valid; distinguish them from missing keys.
            if (config && FDS_DA_VALID(config) && key)
            {
                SV wanted_section = sv_from_cstr(ini_section_name(section));
                SV wanted_key = sv_from_cstr(key);
                IniSection *sec = ini_find_section_view((IniConfig *)config, wanted_section);
                if (sec && ini_find_pair_view(sec, wanted_key))
                    return value;
            }
            return default_val ? sv_from_cstr(default_val) : sv_new();
        }
        return value;
    }

    // 2. Obtaining an integer (s32) INI. Invalid or out-of-range values use default_val.
    s32 ini_get_int(const IniConfig *config, const char *section, const char *key,
                    s32 default_val)
    {
        if (!key)
            return default_val;
        SV val = ini_get_sv(config, section, key, NULL);
        if (!val.data || val.count == 0)
            return default_val;
        usize begin = 0, end = val.count;
        while (begin < end && isspace((unsigned char)val.data[begin])) ++begin;
        while (end > begin && isspace((unsigned char)val.data[end - 1])) --end;
        if (begin == end) return default_val;
        bool negative = false;
        if (val.data[begin] == '+' || val.data[begin] == '-')
        {
            negative = val.data[begin] == '-';
            ++begin;
        }
        if (begin == end) return default_val;
        const u64 positive_limit = (u64)INT32_MAX;
        const u64 limit = negative ? positive_limit + 1u : positive_limit;
        u64 number = 0;
        for (usize i = begin; i < end; ++i)
        {
            unsigned char c = (unsigned char)val.data[i];
            if (c < '0' || c > '9') return default_val;
            u32 digit = (u32)(c - '0');
            if (number > (limit - digit) / 10u) return default_val;
            number = number * 10u + digit;
        }
        if (negative)
            return number == positive_limit + 1u ? INT32_MIN : -(s32)number;
        return (s32)number;
    }

    f32 ini_get_float(const IniConfig *config, const char *section, const char *key,
                      f32 default_val)
    {
        SV val = ini_get_sv(config, section, key, NULL);
        if (!val.data || val.count == 0 || val.count == SIZE_MAX)
            return default_val;
        char local[128];
        char *buffer = val.count < sizeof(local) ? local :
                       (char *)FDS_MALLOC(val.count + 1);
        if (!buffer) return default_val;
        memcpy(buffer, val.data, val.count);
        buffer[val.count] = '\0';
        errno = 0;
        char *end = NULL;
        f32 parsed = strtof(buffer, &end);
        while (end && *end && isspace((unsigned char)*end)) ++end;
        bool valid = errno != ERANGE && end != buffer && end && *end == '\0';
        if (buffer != local) FDS_FREE(buffer);
        return valid ? parsed : default_val;
    }

    s32 ini_get_bool(const IniConfig *config, const char *section, const char *key,
                     s32 default_val)
    {
        SV val = ini_get_sv(config, section, key, NULL);
        if (!val.data || !val.count) return default_val;
        val = sv_trim_ext(val);
        if (sv_eq_cstr(val, "1") || sv_eq_cstr(val, "true") ||
            sv_eq_cstr(val, "yes") || sv_eq_cstr(val, "on")) return 1;
        if (sv_eq_cstr(val, "0") || sv_eq_cstr(val, "false") ||
            sv_eq_cstr(val, "no") || sv_eq_cstr(val, "off")) return 0;
        // ASCII case-insensitive retry.
        static const char *truthy[] = {"TRUE", "YES", "ON"};
        static const char *falsy[] = {"FALSE", "NO", "OFF"};
        for (usize i = 0; i < (sizeof(truthy) / sizeof(truthy[0])); ++i)
        {
            SV candidate = sv_from_cstr(truthy[i]);
            if (val.count == candidate.count)
            {
                bool equal = true;
                for (usize j = 0; j < val.count; ++j)
                    if (toupper((unsigned char)val.data[j]) != candidate.data[j]) { equal = false; break; }
                if (equal) return 1;
            }
        }
        for (usize i = 0; i < (sizeof(falsy) / sizeof(falsy[0])); ++i)
        {
            SV candidate = sv_from_cstr(falsy[i]);
            if (val.count == candidate.count)
            {
                bool equal = true;
                for (usize j = 0; j < val.count; ++j)
                    if (toupper((unsigned char)val.data[j]) != candidate.data[j]) { equal = false; break; }
                if (equal) return 0;
            }
        }
        return default_val;
    }

    char *ini_get_temp_cstr(const IniConfig *config, const char *section,
                            const char *key, const char *default_val)
    {
        SV val = ini_get_sv(config, section, key, default_val);
        if (!val.count) return NULL;
        return fixed_arena_strndup(temp_arena_get(), val.data, val.count);
    }

    static IniKV *ini_find(IniConfig *config, SV section, SV key)
    {
        IniSection *sec = ini_find_section_view(config, section);
        return ini_find_pair_view(sec, key);
    }

    static const char *ini_section_name(const char *section)
    {
        return (section && section[0]) ? section : "GLOBAL";
    }

    static bool ini_copy(IniConfig *config, const char *str, SV *out)
    {
        if (!config || !str || !out)
            return false;
        if (!config->arena.first)
            config->arena = growing_arena_create(256);
        if (!config->arena.first)
            return false;
        usize len = strlen(str);
        if (len == SIZE_MAX)
            return false;
        char *copy = (char *)growing_arena_alloc(&config->arena, len + 1);
        if (!copy)
            return false;
        memcpy(copy, str, len + 1);
        *out = sv_from_parts(copy, len);
        return true;
    }

    bool ini_set(IniConfig *config, const char *section, const char *key,
                 const char *value)
    {
        if (!config || !key || !value || !FDS_DA_VALID(config))
            return false;
        section = ini_section_name(section);
        usize key_len = strlen(key);
        usize section_len = strlen(section);
        if (!key_len || strpbrk(key, "[]=\r\n") || strpbrk(section, "[]\r\n") ||
            isspace((unsigned char)key[0]) || isspace((unsigned char)key[key_len - 1]) ||
            (section_len && (isspace((unsigned char)section[0]) ||
                             isspace((unsigned char)section[section_len - 1]))))
            return false;
        for (usize i = 0; i < key_len; ++i)
            if ((unsigned char)key[i] < 0x20 || (unsigned char)key[i] == 0x7f)
                return false;
        for (usize i = 0; i < section_len; ++i)
            if ((unsigned char)section[i] < 0x20 || (unsigned char)section[i] == 0x7f)
                return false;
        if (!config->arena.first)
            config->arena = growing_arena_create(256);
        if (!config->arena.first)
            return false;

        if (config->count == 0 && !ini_add_section(config, sv_from_cstr("GLOBAL")))
            return false;

        SV section_sv = sv_from_cstr(section);
        SV key_sv = sv_from_cstr(key);
        IniSection *target = ini_find_section_view(config, section_sv);
        IniKV *existing = target ? ini_find_pair_view(target, key_sv) : NULL;
        if (existing && sv_eq_cstr(existing->value, value))
            return true;

        // Allocate first; the existing configuration remains untouched on OOM.
        SV copied_key = key_sv;
        SV copied_value;
        if (!existing && !ini_copy(config, key, &copied_key))
            return false;
        if (!ini_copy(config, value, &copied_value))
            return false;

        if (!target)
        {
            SV copied_section;
            if (!ini_copy(config, section, &copied_section))
                return false;
            target = ini_add_section(config, copied_section);
            if (!target)
                return false;
        }
        if (existing)
        {
            existing->value = copied_value;
            existing->save_state = 0;
            return true;
        }
        return ini_store_pair(target, copied_key, copied_value);
    }

    bool ini_set_int(IniConfig *config, const char *section, const char *key,
                     s32 value)
    {
        char buf[32];
        fds_snprintf(buf, sizeof(buf), "%d", (int)value);
        return ini_set(config, section, key, buf);
    }

    bool ini_set_float(IniConfig *config, const char *section, const char *key,
                       f32 value)
    {
        char buf[64];
        for (int digits = 6; digits <= 9; ++digits)
        {
            fds_snprintf(buf, sizeof(buf), "%.*g", digits, (double)value);
            if (strtof(buf, NULL) == value) break;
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
        if (!config || !key || !FDS_DA_VALID(config)) return false;
        IniSection *sec = ini_find_section_view(config,
                                sv_from_cstr(ini_section_name(section)));
        if (!sec) return false;
        bool removed = false;
        for (usize i = 0; i < sec->count;)
        {
            if (sv_eq_cstr(sec->items[i].key, key))
            {
                da_remove(sec, i);
                removed = true;
            }
            else ++i;
        }
        return removed;
    }

    static bool ini_sb_ensure(SB *sb, usize extra)
    {
        if (!sb || !FDS_DA_VALID(sb))
            return false;
        usize needed;
        if (!safe_add(sb->count, extra, &needed) ||
            !safe_add(needed, 1, &needed))
            return false;
        if (needed > sb->capacity)
            sb_reserve(sb, needed);
        return sb->capacity >= needed && sb->items != NULL;
    }

    static bool ini_sb_append_n(SB *sb, const char *data, usize size)
    {
        if (!sb || !FDS_DA_VALID(sb) || (size && !data))
            return false;
        if (size == 0)
            return true;
        if (!ini_sb_ensure(sb, size))
            return false;
        if (size)
        {
            memcpy(sb->items + sb->count, data, size);
            sb->count += size;
            sb->items[sb->count] = '\0';
        }
        return true;
    }

    static bool ini_sb_append_sv(SB *sb, SV value)
    {
        return ini_sb_append_n(sb, value.data, value.count);
    }

    static bool ini_sb_append_cstr(SB *sb, const char *value)
    {
        return value && ini_sb_append_n(sb, value, strlen(value));
    }

    static bool ini_sb_append_char(SB *sb, char value)
    {
        return ini_sb_append_n(sb, &value, 1);
    }

    static bool ini_is_valid_array_literal(SV value);

    // Append a decoded value in a representation that round-trips through the parser.
    static bool ini_append_value(SB *out, SV value)
    {
        if (!out || (value.count && !value.data)) return false;
        if (ini_is_valid_array_literal(value))
            return ini_sb_append_sv(out, value);

        bool quote = value.count == 0 ||
                     ini_is_hspace(value.data[0]) ||
                     ini_is_hspace(value.data[value.count - 1]) ||
                     value.data[0] == ';' || value.data[0] == '#' ||
                     value.data[0] == '"' || value.data[0] == '\'';
        for (usize i = 0; !quote && i < value.count; ++i)
        {
            char c = value.data[i];
            if (c == '\\' || c == '"' || c == '\n' || c == '\r' || c == '\t' ||
                ((c == ';' || c == '#') && i > 0 && ini_is_hspace(value.data[i - 1])))
                quote = true;
        }
        usize encoded_size = quote ? 2 : 0;
        for (usize i = 0; i < value.count; ++i)
        {
            char c = value.data[i];
            bool escaped = c == '\\' || c == '"' || c == '\n' ||
                           c == '\r' || c == '\t';
            if (!safe_add(encoded_size, escaped ? 2 : 1, &encoded_size))
                return false;
        }
        if (!ini_sb_ensure(out, encoded_size)) return false;

        usize original_count = out->count;
        char *dst = out->items + original_count;
        usize pos = 0;
        if (quote) dst[pos++] = '"';
        for (usize i = 0; i < value.count; ++i)
        {
            char c = value.data[i];
            switch (c)
            {
                case '\\': dst[pos++] = '\\'; dst[pos++] = '\\'; break;
                case '"': dst[pos++] = '\\'; dst[pos++] = '"'; break;
                case '\n': dst[pos++] = '\\'; dst[pos++] = 'n'; break;
                case '\r': dst[pos++] = '\\'; dst[pos++] = 'r'; break;
                case '\t': dst[pos++] = '\\'; dst[pos++] = 't'; break;
                default: dst[pos++] = c; break;
            }
        }
        if (quote) dst[pos++] = '"';
        out->count += pos;
        out->items[out->count] = '\0';
        return true;
    }

    static bool ini_emit_new(SB *out, IniConfig *config, SV section,
                             const char *eol)
    {
        for (usize i = 0; i < config->count; ++i)
        {
            IniSection *sec = &config->items[i];
            if (!sv_eq(sec->name, section)) continue;
            for (usize j = 0; j < sec->count; ++j)
            {
                IniKV *kv = &sec->items[j];
                if (kv->save_state != 0) continue;
                if (out->count > 0 && out->items[out->count - 1] != '\n' &&
                    out->items[out->count - 1] != '\r' &&
                    !ini_sb_append_cstr(out, eol))
                    return false;
                if (!ini_sb_append_sv(out, kv->key) ||
                    !ini_sb_append_cstr(out, " = ") ||
                    !ini_append_value(out, kv->value) ||
                    !ini_sb_append_cstr(out, eol))
                    return false;
                kv->save_state = 2;
            }
        }
        return true;
    }

    // Takes a complete line, including its line ending, and strips only the ending.
    static bool ini_next_raw(SV *text, SV *full, SV *line)
    {
        if (!text || !full || !line || !text->count || !text->data)
            return false;
        usize i = 0;
        while (i < text->count && text->data[i] != '\n' && text->data[i] != '\r') ++i;
        usize advance = i;
        if (advance < text->count && text->data[advance] == '\r')
        {
            ++advance;
            if (advance < text->count && text->data[advance] == '\n') ++advance;
        }
        else if (advance < text->count && text->data[advance] == '\n') ++advance;
        *full = sv_from_parts(text->data, advance);
        usize line_size = i;
        *line = sv_from_parts(text->data, line_size);
        sv_remove_prefix(text, advance);
        return true;
    }

    static bool ini_is_kv(SV line)
    {
        line = ini_trim_hspace(line);
        return line.count && line.data[0] != ';' && line.data[0] != '#' &&
               line.data[0] != '[' && sv_find_char(line, '=') != SIZE_MAX;
    }

    // Compare source text to a decoded value without allocating.
    static bool ini_raw_value_equals(SV raw, SV expected)
    {
        raw = ini_trim_hspace(raw);
        if (!raw.count)
            return expected.count == 0;
        if (raw.data[0] != '"' && raw.data[0] != '\'')
        {
            usize end = raw.count;
            for (usize i = 1; i < raw.count; ++i)
                if ((raw.data[i] == ';' || raw.data[i] == '#') &&
                    ini_is_hspace(raw.data[i - 1])) { end = i; break; }
            SV plain = ini_trim_hspace(sv_from_parts(raw.data, end));
            return sv_eq(plain, expected);
        }
        char quote = raw.data[0];
        usize src = 1, dst = 0;
        bool closed = false;
        while (src < raw.count)
        {
            char c = raw.data[src++];
            if (c == quote) { closed = true; break; }
            if (c == '\\')
            {
                if (src >= raw.count) return false;
                char e = raw.data[src++];
                switch (e)
                {
                    case '\\': c = '\\'; break;
                    case '"': c = '"'; break;
                    case '\'': c = '\''; break;
                    case 'n': c = '\n'; break;
                    case 'r': c = '\r'; break;
                    case 't': c = '\t'; break;
                    default: return false;
                }
            }
            if (dst >= expected.count || !expected.data || expected.data[dst] != c)
                return false;
            ++dst;
        }
        if (!closed || dst != expected.count) return false;
        SV tail = ini_trim_hspace(sv_from_parts(raw.data + src, raw.count - src));
        return !tail.count || tail.data[0] == ';' || tail.data[0] == '#';
    }

    // Find the source value span; leading/trailing spacing and comments remain outside it.
    static void ini_value_span(SV line, usize equal, usize *out_start, usize *out_end)
    {
        usize start = equal + 1;
        while (start < line.count && ini_is_hspace(line.data[start])) ++start;
        usize end = line.count;
        if (start < line.count && (line.data[start] == '"' || line.data[start] == '\''))
        {
            char quote = line.data[start];
            usize i = start + 1;
            while (i < line.count)
            {
                if (line.data[i] == '\\' && i + 1 < line.count) { i += 2; continue; }
                if (line.data[i++] == quote) { end = i; break; }
            }
        }
        else
        {
            if (start > equal + 1 && start < line.count &&
                (line.data[start] == ';' || line.data[start] == '#'))
                end = start;
            else
            {
                for (usize i = start + 1; i < line.count; ++i)
                    if ((line.data[i] == ';' || line.data[i] == '#') &&
                        ini_is_hspace(line.data[i - 1])) { end = i; break; }
                while (end > start && ini_is_hspace(line.data[end - 1])) --end;
            }
        }
        *out_start = start;
        *out_end = end;
    }

    bool ini_save(IniConfig *config, const char *filepath)
    {
        if (!config || !filepath || !FDS_DA_VALID(config)) return false;

        SB src = zero;
        if (fds_file_exists(filepath) == 0 && fds_file_read_to_sb(filepath, &src) != 0)
        {
            sb_free(&src);
            return false;
        }
        SV original = sb_to_sv(&src);
        if (original.count && (!original.data || memchr(original.data, '\0', original.count)))
        {
            sb_free(&src);
            return false;
        }
        const char *eol = "\n";
        for (usize i = 0; i < original.count; ++i)
        {
            if (original.data[i] == '\n')
            {
                eol = i && original.data[i - 1] == '\r' ? "\r\n" : "\n";
                break;
            }
            if (original.data[i] == '\r') { eol = "\r"; break; }
        }

        for (usize i = 0; i < config->count; ++i)
            for (usize j = 0; j < config->items[i].count; ++j)
                config->items[i].items[j].save_state = 0;

        // Pass 1: mark keys already present (duplicates are allowed in source).
        SV text = original, full, line;
        SV current = sv_from_cstr("GLOBAL");
        while (ini_next_raw(&text, &full, &line))
        {
            SV header;
            if (ini_parse_header(line, &header)) current = header;
            else if (ini_is_kv(line))
            {
                usize equal = sv_find_char(line, '=');
                SV key = ini_trim_hspace(sv_from_parts(line.data, equal));
                IniKV *kv = ini_find(config, current, key);
                if (kv) kv->save_state = 1;
            }
        }

        SB out = zero;
        SB held = zero;
        bool ok = true;
        text = original;
        current = sv_from_cstr("GLOBAL");
        while (ok && ini_next_raw(&text, &full, &line))
        {
            SV trimmed = ini_trim_hspace(line);
            if (!trimmed.count || trimmed.data[0] == ';' || trimmed.data[0] == '#')
            {
                ok = ini_sb_append_sv(&held, full);
                continue;
            }

            SV header;
            if (ini_parse_header(line, &header))
            {
                ok = ini_emit_new(&out, config, current, eol);
                current = header;
            }
            if (ok) ok = ini_sb_append_sv(&out, sb_to_sv(&held));
            held.count = 0;
            if (held.items) held.items[0] = '\0';
            if (!ok) break;

            if (!ini_is_kv(line))
            {
                ok = ini_sb_append_sv(&out, full);
                continue;
            }

            usize equal = sv_find_char(line, '=');
            SV key = ini_trim_hspace(sv_from_parts(line.data, equal));
            IniKV *kv = ini_find(config, current, key);
            if (!kv) continue; // removed key

            usize value_start, value_end;
            ini_value_span(line, equal, &value_start, &value_end);
            SV raw_value = sv_from_parts(line.data + value_start, value_end - value_start);
            if (ini_raw_value_equals(raw_value, kv->value))
            {
                ok = ini_sb_append_sv(&out, full);
                kv->save_state = 2;
                continue;
            }

            ok = ini_sb_append_n(&out, full.data, value_start) &&
                 ini_append_value(&out, kv->value);
            if (ok && value_start == value_end && value_end < line.count &&
                (line.data[value_end] == ';' || line.data[value_end] == '#') &&
                out.count && !ini_is_hspace(out.items[out.count - 1]))
                ok = ini_sb_append_char(&out, ' ');
            if (ok)
                ok = ini_sb_append_n(&out, full.data + value_end,
                                     full.count - value_end);
            if (ok) kv->save_state = 2;
        }

        if (ok) ok = ini_emit_new(&out, config, current, eol);
        if (ok) ok = ini_sb_append_sv(&out, sb_to_sv(&held));

        // Add missing sections and keys in config order.
        for (usize i = 0; ok && i < config->count; ++i)
        {
            IniSection *sec = &config->items[i];
            bool has_new = false;
            for (usize j = 0; j < sec->count; ++j)
                if (sec->items[j].save_state == 0) { has_new = true; break; }
            if (!has_new) continue;

            if (!sv_eq_cstr(sec->name, "GLOBAL"))
            {
                if (out.count)
                {
                    if (out.items[out.count - 1] != '\n' && out.items[out.count - 1] != '\r')
                        ok = ini_sb_append_cstr(&out, eol);
                    if (ok) ok = ini_sb_append_cstr(&out, eol);
                }
                if (ok) ok = ini_sb_append_char(&out, '[');
                if (ok) ok = ini_sb_append_sv(&out, sec->name);
                if (ok) ok = ini_sb_append_char(&out, ']');
                if (ok) ok = ini_sb_append_cstr(&out, eol);
            }
            if (ok) ok = ini_emit_new(&out, config, sec->name, eol);
        }

        SB tmp = zero;
        if (ok)
        {
            ok = ini_sb_append_cstr(&tmp, filepath) &&
                 ini_sb_append_cstr(&tmp, ".tmp") &&
                 ini_sb_ensure(&tmp, 0);
        }
        if (ok)
            ok = tmp.items != NULL && fds_file_write_sb(tmp.items, &out) == 0;
        if (ok)
        {
#ifdef _WIN32
            FDS_INTERNAL_ARENA_SCOPE();
            wchar_t *wide_tmp = fds_internal_utf8_to_utf16(tmp.items);
            wchar_t *wide_filepath = fds_internal_utf8_to_utf16(filepath);
            ok = wide_tmp && wide_filepath &&
                 MoveFileExW(wide_tmp, wide_filepath, MOVEFILE_REPLACE_EXISTING) != 0;
#else
            ok = fds_rename(tmp.items, filepath) == 0;
#endif
            if (!ok) fds_file_delete(tmp.items);
        }
        sb_free(&tmp);
        sb_free(&held);
        sb_free(&out);
        sb_free(&src);
        return ok;
    }


    // INI extended helpers (dotted sections, strict scalars, arrays)
    // ================================================================================================================

    static bool ini_next_array_elem(SV *cursor, SV *out_elem, bool *out_quoted,
                                    bool *out_done, char *out_buf, usize buf_cap)
    {
        if (out_done) *out_done = false;
        if (out_quoted) *out_quoted = false;
        *cursor = ini_trim_hspace(*cursor);
        if (!cursor->count)
        {
            if (out_done) *out_done = true;
            return true;
        }

        if (cursor->data[0] == '"' || cursor->data[0] == '\'')
        {
            char quote = cursor->data[0];
            if (out_quoted) *out_quoted = true;
            usize src = 1;
            usize dst = 0;
            bool closed = false;
            while (src < cursor->count)
            {
                char c = cursor->data[src++];
                if (c == quote)
                {
                    closed = true;
                    break;
                }
                if (c == '\\')
                {
                    if (src >= cursor->count) return false;
                    char esc = cursor->data[src++];
                    char decoded = 0;
                    switch (esc)
                    {
                        case '\\': decoded = '\\'; break;
                        case '"':  decoded = '"';  break;
                        case '\'': decoded = '\''; break;
                        case 'n':  decoded = '\n'; break;
                        case 'r':  decoded = '\r'; break;
                        case 't':  decoded = '\t'; break;
                        default: return false;
                    }
                    if (out_buf)
                    {
                        if (dst >= buf_cap) return false;
                        out_buf[dst] = decoded;
                    }
                    ++dst;
                }
                else
                {
                    if (c == '\0') return false;
                    if (out_buf)
                    {
                        if (dst >= buf_cap) return false;
                        out_buf[dst] = c;
                    }
                    ++dst;
                }
            }
            if (!closed) return false;
            if (out_elem) *out_elem = out_buf ? sv_from_parts(out_buf, dst) : sv_new();

            sv_remove_prefix(cursor, src);
            *cursor = ini_trim_hspace(*cursor);
            if (cursor->count)
            {
                if (cursor->data[0] != ',') return false;
                sv_remove_prefix(cursor, 1);
            }
            return true;
        }

        // Bare element up to next comma
        usize end = 0;
        while (end < cursor->count && cursor->data[end] != ',')
            ++end;
        SV elem = ini_trim_hspace(sv_from_parts(cursor->data, end));
        if (!elem.count) return false;
        // Reject unescaped quotes or brackets inside a bare item
        for (usize i = 0; i < elem.count; ++i)
        {
            char c = elem.data[i];
            if (c == '"' || c == '\'' || c == '[' || c == ']')
                return false;
        }
        if (out_elem) *out_elem = elem;
        if (end < cursor->count)
            sv_remove_prefix(cursor, end + 1);
        else
            *cursor = sv_new();
        return true;
    }

    static bool ini_is_valid_array_literal(SV value)
    {
        value = ini_trim_hspace(value);
        if (value.count < 2 || value.data[0] != '[' || value.data[value.count - 1] != ']')
            return false;
        SV inner = sv_from_parts(value.data + 1, value.count - 2);
        inner = ini_trim_hspace(inner);
        if (!inner.count) return true;
        while (inner.count)
        {
            bool done = false;
            if (!ini_next_array_elem(&inner, NULL, NULL, &done, NULL, 0))
                return false;
            if (done) break;
        }
        return true;
    }

    static bool ini_parse_strict_s32(SV s, s32 *out_value)
    {
        s = ini_trim_hspace(s);
        if (!s.count || !out_value) return false;
        char buf[64];
        if (s.count >= sizeof(buf)) return false;
        memcpy(buf, s.data, s.count);
        buf[s.count] = '\0';
        char *end = NULL;
        errno = 0;
        long v = strtol(buf, &end, 10);
        if (errno != 0 || end == buf || *end != '\0' || v < INT32_MIN || v > INT32_MAX)
            return false;
        *out_value = (s32)v;
        return true;
    }

    static bool ini_parse_strict_f32(SV s, f32 *out_value)
    {
        s = ini_trim_hspace(s);
        if (!s.count || !out_value) return false;
        char buf[64];
        if (s.count >= sizeof(buf)) return false;
        memcpy(buf, s.data, s.count);
        buf[s.count] = '\0';
        char *end = NULL;
        errno = 0;
        float v = strtof(buf, &end);
        if (errno != 0 || end == buf || *end != '\0')
            return false;
        *out_value = v;
        return true;
    }

    static bool ini_append_escaped_quoted(SB *sb, const char *s, usize len)
    {
        if (!ini_sb_append_char(sb, '"')) return false;
        for (usize i = 0; i < len; ++i)
        {
            char c = s[i];
            switch (c)
            {
                case '\\': if (!ini_sb_append_n(sb, "\\\\", 2)) return false; break;
                case '"':  if (!ini_sb_append_n(sb, "\\\"", 2)) return false; break;
                case '\n': if (!ini_sb_append_n(sb, "\\n", 2)) return false; break;
                case '\r': if (!ini_sb_append_n(sb, "\\r", 2)) return false; break;
                case '\t': if (!ini_sb_append_n(sb, "\\t", 2)) return false; break;
                default:   if (!ini_sb_append_char(sb, c)) return false; break;
            }
        }
        return ini_sb_append_char(sb, '"');
    }

    bool ini_has_section(const IniConfig *config, const char *section)
    {
        if (!config) return false;
        SV name = sv_from_cstr(ini_section_name(section));
        return ini_find_section_view((IniConfig *)config, name) != NULL;
    }

    bool ini_has_key(const IniConfig *config, const char *section, const char *key)
    {
        if (!config || !key) return false;
        SV sec_name = sv_from_cstr(ini_section_name(section));
        SV key_sv = sv_from_cstr(key);
        return ini_find((IniConfig *)config, sec_name, key_sv) != NULL;
    }

    bool ini_get_sections_prefix(const IniConfig *config, const char *prefix,
                                 da_SV *out_sections)
    {
        if (!config || !out_sections) return false;
        out_sections->count = 0;
        SV pref = prefix ? sv_from_cstr(prefix) : sv_new();
        for (usize i = 0; i < config->count; ++i)
        {
            SV name = config->items[i].name;
            if (!pref.count)
            {
                da_push(out_sections, name);
            }
            else if (name.count == pref.count && memcmp(name.data, pref.data, pref.count) == 0)
            {
                da_push(out_sections, name);
            }
            else if (name.count > pref.count &&
                     memcmp(name.data, pref.data, pref.count) == 0 &&
                     name.data[pref.count] == '.')
            {
                da_push(out_sections, name);
            }
        }
        return true;
    }

    bool ini_get_child_sections(const IniConfig *config, const char *prefix,
                                da_SV *out_children)
    {
        if (!config || !out_children) return false;
        out_children->count = 0;
        SV pref = prefix ? sv_from_cstr(prefix) : sv_new();
        for (usize i = 0; i < config->count; ++i)
        {
            SV name = config->items[i].name;
            SV child;
            if (!pref.count)
            {
                usize dot = sv_find_char(name, '.');
                if (dot != SV_NPOS) continue;
                child = name;
            }
            else
            {
                if (name.count <= pref.count + 1) continue;
                if (memcmp(name.data, pref.data, pref.count) != 0) continue;
                if (name.data[pref.count] != '.') continue;
                SV rest = sv_from_parts(name.data + pref.count + 1, name.count - pref.count - 1);
                usize dot = sv_find_char(rest, '.');
                child = (dot == SV_NPOS) ? rest : sv_from_parts(rest.data, dot);
            }

            bool exists = false;
            for (usize j = 0; j < out_children->count; ++j)
            {
                if (sv_eq(out_children->items[j], child))
                {
                    exists = true;
                    break;
                }
            }
            if (!exists)
                da_push(out_children, child);
        }
        return true;
    }

    bool ini_get_int_ex(const IniConfig *config, const char *section,
                        const char *key, s32 *out_value)
    {
        if (!config || !key || !out_value) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        return ini_parse_strict_s32(kv->value, out_value);
    }

    bool ini_get_float_ex(const IniConfig *config, const char *section,
                          const char *key, f32 *out_value)
    {
        if (!config || !key || !out_value) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        return ini_parse_strict_f32(kv->value, out_value);
    }

    static bool ini_sv_eq_icase_cstr(SV v, const char *lit)
    {
        usize len = strlen(lit);
        if (v.count != len) return false;
        for (usize i = 0; i < len; ++i)
        {
            if (tolower((unsigned char)v.data[i]) != tolower((unsigned char)lit[i]))
                return false;
        }
        return true;
    }

    bool ini_get_bool_ex(const IniConfig *config, const char *section,
                         const char *key, bool *out_value)
    {
        if (!config || !key || !out_value) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        SV v = ini_trim_hspace(kv->value);
        if (ini_sv_eq_icase_cstr(v, "true") || sv_eq_cstr(v, "1") ||
            ini_sv_eq_icase_cstr(v, "yes") || ini_sv_eq_icase_cstr(v, "on"))
        {
            *out_value = true;
            return true;
        }
        if (ini_sv_eq_icase_cstr(v, "false") || sv_eq_cstr(v, "0") ||
            ini_sv_eq_icase_cstr(v, "no") || ini_sv_eq_icase_cstr(v, "off"))
        {
            *out_value = false;
            return true;
        }
        return false;
    }

    bool ini_get_sa(const IniConfig *config, const char *section,
                    const char *key, StringArray *out_values)
    {
        if (!config || !key || !out_values) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        SV raw = ini_trim_hspace(kv->value);
        if (raw.count < 2 || raw.data[0] != '[' || raw.data[raw.count - 1] != ']')
            return false;

        StringArray tmp = zero;
        SV inner = ini_trim_hspace(sv_from_parts(raw.data + 1, raw.count - 2));
        usize buf_cap = inner.count ? inner.count : 1;
        char *buf = (char *)FDS_MALLOC(buf_cap);
        if (!buf) return false;

        bool ok = true;
        while (inner.count)
        {
            SV elem = sv_new();
            bool done = false;
            if (!ini_next_array_elem(&inner, &elem, NULL, &done, buf, buf_cap))
            {
                ok = false;
                break;
            }
            if (done) break;
            if (!sa_push_sv(&tmp, elem))
            {
                ok = false;
                break;
            }
        }
        FDS_FREE(buf);

        if (!ok)
        {
            sa_free(&tmp);
            return false;
        }

        sa_free(out_values);
        *out_values = tmp;
        return true;
    }

    bool ini_get_int_list(const IniConfig *config, const char *section,
                          const char *key, da_int *out_values)
    {
        if (!config || !key || !out_values) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        SV raw = ini_trim_hspace(kv->value);
        if (raw.count < 2 || raw.data[0] != '[' || raw.data[raw.count - 1] != ']')
            return false;

        da_int tmp = zero;
        SV inner = ini_trim_hspace(sv_from_parts(raw.data + 1, raw.count - 2));
        bool ok = true;
        while (inner.count)
        {
            SV elem = sv_new();
            bool quoted = false;
            bool done = false;
            if (!ini_next_array_elem(&inner, &elem, &quoted, &done, NULL, 0) || quoted)
            {
                ok = false;
                break;
            }
            if (done) break;
            s32 v = 0;
            if (!ini_parse_strict_s32(elem, &v))
            {
                ok = false;
                break;
            }
            da_push(&tmp, v);
        }

        if (!ok)
        {
            da_free(&tmp);
            return false;
        }

        da_free(out_values);
        *out_values = tmp;
        return true;
    }

    bool ini_get_float_list(const IniConfig *config, const char *section,
                            const char *key, da_float *out_values)
    {
        if (!config || !key || !out_values) return false;
        IniKV *kv = ini_find((IniConfig *)config,
                             sv_from_cstr(ini_section_name(section)),
                             sv_from_cstr(key));
        if (!kv) return false;
        SV raw = ini_trim_hspace(kv->value);
        if (raw.count < 2 || raw.data[0] != '[' || raw.data[raw.count - 1] != ']')
            return false;

        da_float tmp = zero;
        SV inner = ini_trim_hspace(sv_from_parts(raw.data + 1, raw.count - 2));
        bool ok = true;
        while (inner.count)
        {
            SV elem = sv_new();
            bool quoted = false;
            bool done = false;
            if (!ini_next_array_elem(&inner, &elem, &quoted, &done, NULL, 0) || quoted)
            {
                ok = false;
                break;
            }
            if (done) break;
            f32 v = 0.0f;
            if (!ini_parse_strict_f32(elem, &v))
            {
                ok = false;
                break;
            }
            da_push(&tmp, v);
        }

        if (!ok)
        {
            da_free(&tmp);
            return false;
        }

        da_free(out_values);
        *out_values = tmp;
        return true;
    }

    bool ini_set_sa(IniConfig *config, const char *section,
                    const char *key, const StringArray *values)
    {
        if (!config || !key || !values) return false;
        SB sb = zero;
        bool ok = ini_sb_append_char(&sb, '[');
        for (usize i = 0; ok && i < values->size; ++i)
        {
            if (i > 0) ok = ini_sb_append_n(&sb, ", ", 2);
            if (!ok) break;
            const char *s = values->data[i] ? values->data[i] : "";
            ok = ini_append_escaped_quoted(&sb, s, strlen(s));
        }
        if (ok) ok = ini_sb_append_char(&sb, ']');
        if (ok) ok = ini_set(config, section, key, sb.items ? sb.items : "[]");
        sb_free(&sb);
        return ok;
    }

    bool ini_set_int_list(IniConfig *config, const char *section,
                          const char *key, const s32 *values, usize count)
    {
        if (!config || !key || (count && !values)) return false;
        SB sb = zero;
        bool ok = ini_sb_append_char(&sb, '[');
        char num[32];
        for (usize i = 0; ok && i < count; ++i)
        {
            if (i > 0) ok = ini_sb_append_n(&sb, ", ", 2);
            if (!ok) break;
            int n = fds_snprintf(num, sizeof(num), "%d", (int)values[i]);
            if (n < 0 || (usize)n >= sizeof(num)) { ok = false; break; }
            ok = ini_sb_append_n(&sb, num, (usize)n);
        }
        if (ok) ok = ini_sb_append_char(&sb, ']');
        if (ok) ok = ini_set(config, section, key, sb.items ? sb.items : "[]");
        sb_free(&sb);
        return ok;
    }

    bool ini_set_float_list(IniConfig *config, const char *section,
                            const char *key, const f32 *values, usize count)
    {
        if (!config || !key || (count && !values)) return false;
        SB sb = zero;
        bool ok = ini_sb_append_char(&sb, '[');
        char num[64];
        for (usize i = 0; ok && i < count; ++i)
        {
            if (i > 0) ok = ini_sb_append_n(&sb, ", ", 2);
            if (!ok) break;
            int n = fds_snprintf(num, sizeof(num), "%g", (f64)values[i]);
            if (n < 0 || (usize)n >= sizeof(num)) { ok = false; break; }
            ok = ini_sb_append_n(&sb, num, (usize)n);
        }
        if (ok) ok = ini_sb_append_char(&sb, ']');
        if (ok) ok = ini_set(config, section, key, sb.items ? sb.items : "[]");
        sb_free(&sb);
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
        if (!filepath || !*filepath)
            return (usize)-1;
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wide_path = fds_internal_utf8_to_utf16(filepath);
        if (!wide_path)
            return (usize)-1;
        WIN32_FILE_ATTRIBUTE_DATA info;
        BOOL ok = GetFileAttributesExW(wide_path, GetFileExInfoStandard, &info);
        if (!ok)
            return (usize)-1;
        u64 size = ((u64)info.nFileSizeHigh << 32) | (u64)info.nFileSizeLow;
        if (size > (u64)SIZE_MAX)
            return (usize)-1;
        return (usize)size;
#else
        struct stat st;
        if (stat(filepath, &st) != 0 || st.st_size < 0 ||
            (u64)st.st_size > (u64)SIZE_MAX)
            return (usize)-1;
        return (usize)st.st_size;
#endif
    }

    s32 fds_file_read_to_arena(const char *filepath, FixedArena *arena,
                               SV *out_sv)
    {
        if (!filepath || !arena || !out_sv)
            return 1;

        FdsFile file = fds_file_open(filepath, FDS_FILE_READ);
        if (!file.is_valid)
            return 1;

        s64 signed_size = fds_file_size(file);
        if (signed_size < 0 || (u64)signed_size > (u64)SIZE_MAX - 1u)
        {
            fds_file_close(&file);
            return 1;
        }

        usize file_size = (usize)signed_size;
        FixedArenaMark mark = fixed_arena_mark(arena);
        char *buffer = (char *)fixed_arena_alloc(arena, file_size + 1u);
        if (!buffer)
        {
            fds_file_close(&file);
            fixed_arena_restore(arena, mark);
            return 1;
        }

        usize total_read = 0;
        while (total_read < file_size)
        {
            usize n = fds_file_read(file, buffer + total_read,
                                    file_size - total_read);
            if (n == 0)
                break;
            total_read += n;
        }
        fds_file_close(&file);

        if (total_read != file_size)
        {
            fixed_arena_restore(arena, mark);
            return 1;
        }

        buffer[file_size] = '\0';
        *out_sv = sv_from_parts(buffer, file_size);
        return 0;
    }

    s32 fds_file_read_to_growing_arena(const char *filepath, GrowingArena *arena,
                                       SV *out_sv)
    {
        if (!filepath || !arena || !arena->first || !out_sv)
            return 1;

        FdsFile file = fds_file_open(filepath, FDS_FILE_READ);
        if (!file.is_valid)
            return 1;

        s64 signed_size = fds_file_size(file);
        if (signed_size < 0 || (u64)signed_size > (u64)SIZE_MAX - 1)
        {
            fds_file_close(&file);
            return 1;
        }

        usize file_size = (usize)signed_size;
        GrowingArenaMark mark = growing_arena_mark(arena);
        char *buffer = (char *)growing_arena_alloc(arena, file_size + 1);
        if (!buffer)
        {
            fds_file_close(&file);
            growing_arena_restore(arena, mark);
            return 1;
        }

        usize total_read = 0;
        while (total_read < file_size)
        {
            usize n = fds_file_read(file, buffer + total_read,
                                    file_size - total_read);
            if (n == 0)
                break;
            total_read += n;
        }
        fds_file_close(&file);

        if (total_read != file_size)
        {
            growing_arena_restore(arena, mark);
            return 1;
        }

        buffer[file_size] = '\0';
        *out_sv = sv_from_parts(buffer, file_size);
        return 0;
    }

    s32 fds_file_read_to_sb(const char *filepath, SB *out_sb)
    {
        if (!filepath || !out_sb)
            return 1;

        FdsFile file = fds_file_open(filepath, FDS_FILE_READ);
        if (!file.is_valid)
            return 1;

        s64 signed_size = fds_file_size(file);
        if (signed_size < 0 || (u64)signed_size > (u64)SIZE_MAX - 1u)
        {
            fds_file_close(&file);
            return 1;
        }

        usize file_size = (usize)signed_size;
        usize old_count = out_sb->count;
        if (!sb_grow(out_sb, file_size))
        {
            fds_file_close(&file);
            return 1;
        }

        usize total_read = 0;
        while (total_read < file_size)
        {
            usize n = fds_file_read(file, out_sb->items + old_count + total_read,
                                    file_size - total_read);
            if (n == 0)
                break;
            total_read += n;
        }
        fds_file_close(&file);

        if (total_read != file_size)
        {
            out_sb->count = old_count;
            out_sb->items[old_count] = '\0';
            return 1;
        }

        out_sb->count = old_count + file_size;
        out_sb->items[out_sb->count] = '\0';
        return 0;
    }

    s32 fds_file_write_sv(const char *filepath, SV content)
    {
        if (!filepath || (content.count > 0 && !content.data))
            return 1;

        FdsFile file = fds_file_open(filepath, FDS_FILE_WRITE | FDS_FILE_CREATE);
        if (!file.is_valid)
            return 1;

        usize total_written = 0;
        while (total_written < content.count)
        {
            usize n = fds_file_write(file, content.data + total_written,
                                    content.count - total_written);
            if (n == 0)
                break;
            total_written += n;
        }
        fds_file_close(&file);
        return total_written == content.count ? 0 : 1;
    }

    s32 fds_file_append_sv(const char *filepath, SV content)
    {
        if (!filepath || (content.count > 0 && !content.data))
            return 1;
        if (content.count == 0)
            return 0;

        FdsFile file = fds_file_open(filepath, FDS_FILE_WRITE | FDS_FILE_APPEND);
        if (!file.is_valid)
            return 1;

        usize total_written = 0;
        while (total_written < content.count)
        {
            usize n = fds_file_write(file, content.data + total_written,
                                    content.count - total_written);
            if (n == 0)
                break;
            total_written += n;
        }
        fds_file_close(&file);
        return total_written == content.count ? 0 : 1;
    }

    s32 fds_file_write_sb(const char *filepath, const SB *sb)
    {
        if (!filepath || !sb)
            return 1;
        return fds_file_write_sv(filepath, sb_to_sv(sb));
    }

    s32 fds_file_append_sb(const char *filepath, const SB *sb)
    {
        if (!filepath || !sb)
            return 1;
        return fds_file_append_sv(filepath, sb_to_sv(sb));
    }

    s32 fds_path_extension(SV filepath, SV *out_ext)
    {
        if (!out_ext || !filepath.data || filepath.count == 0 ||
            memchr(filepath.data, '\0', filepath.count) != NULL)
            return 1;

        usize basename_start = 0;
        for (usize i = 0; i < filepath.count; ++i)
        {
            if (filepath.data[i] == '/' || filepath.data[i] == '\\')
                basename_start = i + 1;
        }

        usize basename_len = filepath.count - basename_start;
        bool is_dot_component =
            (basename_len == 1 && filepath.data[basename_start] == '.') ||
            (basename_len == 2 && filepath.data[basename_start] == '.' &&
             filepath.data[basename_start + 1] == '.');

        usize dot = SV_NPOS;
        if (!is_dot_component)
        {
            for (usize i = basename_start; i < filepath.count; ++i)
            {
                if (filepath.data[i] == '.')
                    dot = i;
            }
        }

        SV result = sv_new();
        if (dot != SV_NPOS && dot > basename_start)
            result = sv_from_parts(filepath.data + dot, filepath.count - dot);

        *out_ext = result;
        return 0;
    }
    // Reads file metadata without losing sub-second timestamp precision.
    s32 fds_file_stat(const char *path, FdsFileInfo *out_info)
    {
        if (!path || !*path || !out_info)
            return 1;

        FdsFileInfo info = zero;
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wide_path = fds_internal_utf8_to_utf16(path);
        if (!wide_path)
            return 1;

        WIN32_FILE_ATTRIBUTE_DATA file_info;
        BOOL ok = GetFileAttributesExW(wide_path, GetFileExInfoStandard, &file_info);
        if (!ok)
            return 1;

        ULARGE_INTEGER size;
        size.HighPart = file_info.nFileSizeHigh;
        size.LowPart = file_info.nFileSizeLow;
        info.size = (u64)size.QuadPart;
        info.is_directory = (file_info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        info.is_file = !info.is_directory;

        ULARGE_INTEGER ticks;
        ticks.LowPart = file_info.ftLastWriteTime.dwLowDateTime;
        ticks.HighPart = file_info.ftLastWriteTime.dwHighDateTime;
        const u64 epoch_offset = 116444736000000000ULL;
        const u64 ticks_per_second = 10000000ULL;
        if (ticks.QuadPart >= epoch_offset)
        {
            u64 delta = ticks.QuadPart - epoch_offset;
            info.modified_sec = (s64)(delta / ticks_per_second);
            info.modified_nsec = (u32)((delta % ticks_per_second) * 100ULL);
        }
        else
        {
            u64 delta = epoch_offset - ticks.QuadPart;
            u64 whole_seconds = delta / ticks_per_second;
            u64 remainder = delta % ticks_per_second;
            if (remainder == 0)
            {
                info.modified_sec = -(s64)whole_seconds;
                info.modified_nsec = 0;
            }
            else
            {
                info.modified_sec = -(s64)whole_seconds - 1;
                info.modified_nsec = (u32)(1000000000ULL - remainder * 100ULL);
            }
        }
#else
        struct stat st;
        if (stat(path, &st) != 0 || st.st_size < 0)
            return 1;
        info.size = (u64)st.st_size;
        info.is_file = S_ISREG(st.st_mode) != 0;
        info.is_directory = S_ISDIR(st.st_mode) != 0;
#if defined(__APPLE__)
        info.modified_sec = (s64)st.st_mtimespec.tv_sec;
        info.modified_nsec = (u32)st.st_mtimespec.tv_nsec;
#else
        info.modified_sec = (s64)st.st_mtim.tv_sec;
        info.modified_nsec = (u32)st.st_mtim.tv_nsec;
#endif
#endif
        *out_info = info;
        return 0;
    }

    // Legacy second-resolution API retained for source compatibility.
    time_t fds_get_file_mtime(const char *path)
    {
        FdsFileInfo info;
        if (fds_file_stat(path, &info) != 0)
            return (time_t)-1;
        return (time_t)info.modified_sec;
    }

#ifdef _WIN32
    s32 fds_file_delete(const char *filepath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!filepath)
            return 1;
        wchar_t *wide_path = fds_internal_utf8_to_utf16(filepath);
        if (!wide_path)
            return 1;
        BOOL ok = DeleteFileW(wide_path);
        return ok ? 0 : 1;
    }

    s32 fds_dir_delete(const char *dirpath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!dirpath)
            return 1;
        wchar_t *wide_path = fds_internal_utf8_to_utf16(dirpath);
        if (!wide_path)
            return 1;
        BOOL ok = RemoveDirectoryW(wide_path);
        return ok ? 0 : 1;
    }

    s32 fds_dir_create(const char *dirpath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!dirpath)
            return 1;
        wchar_t *wide_path = fds_internal_utf8_to_utf16(dirpath);
        if (!wide_path)
            return 1;
        BOOL ok = CreateDirectoryW(wide_path, NULL);
        return ok ? 0 : 1;
    }

    s32 fds_rename(const char *oldpath, const char *newpath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!oldpath || !newpath)
            return 1;
        wchar_t *wide_old = fds_internal_utf8_to_utf16(oldpath);
        if (!wide_old)
            return 1;
        wchar_t *wide_new = fds_internal_utf8_to_utf16(newpath);
        if (!wide_new)
        {
            return 1;
        }
        BOOL ok = MoveFileW(wide_old, wide_new);
        return ok ? 0 : 1;
    }

    s32 fds_file_exists(const char *filepath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!filepath)
            return 1;
        wchar_t *wide_path = fds_internal_utf8_to_utf16(filepath);
        if (!wide_path)
            return 1;
        DWORD attr = GetFileAttributesW(wide_path);
        if (attr == INVALID_FILE_ATTRIBUTES)
            return 1;
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
    }

    s32 fds_dir_exists(const char *dirpath)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!dirpath)
            return 1;
        wchar_t *wide_path = fds_internal_utf8_to_utf16(dirpath);
        if (!wide_path)
            return 1;
        DWORD attr = GetFileAttributesW(wide_path);
        if (attr == INVALID_FILE_ATTRIBUTES)
            return 1;
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? 0 : 1;
    }

    typedef struct
    {
        WIN32_FIND_DATAW find_data;
        char name_utf8[4 * MAX_PATH];
    } FdsWinDirIterData;

    s32 fds_dir_iter_open(const char *dirpath, FdsDirIter *iter)
    {
        FDS_INTERNAL_ARENA_SCOPE();
        if (!iter)
            return 1;
        memset(iter, 0, sizeof(*iter));
        if (!dirpath || !*dirpath)
            return 1;

        wchar_t *wide_path = fds_internal_utf8_to_utf16(dirpath);
        if (!wide_path)
            return 1;
        usize len = wcslen(wide_path);
        if (len > SIZE_MAX / sizeof(wchar_t) - 3u)
        {
            return 1;
        }
        bool needs_sep = len > 0 && wide_path[len - 1] != L'\\' &&
                         wide_path[len - 1] != L'/';
        usize search_len = len + (needs_sep ? 1u : 0u) + 2u;
        wchar_t *search_path = (wchar_t *)growing_arena_alloc_array(
            fds_internal_arena_get(), search_len, sizeof(wchar_t));
        if (!search_path)
        {
            return 1;
        }
        memcpy(search_path, wide_path, len * sizeof(wchar_t));
        usize pos = len;
        if (needs_sep)
            search_path[pos++] = L'\\';
        search_path[pos++] = L'*';
        search_path[pos] = L'\0';

        FdsWinDirIterData *data = (FdsWinDirIterData *)FDS_CALLOC(1, sizeof(*data));
        if (!data)
        {
            return 1;
        }
        HANDLE handle = FindFirstFileW(search_path, &data->find_data);
        if (handle == INVALID_HANDLE_VALUE)
        {
            FDS_FREE(data);
            return 1;
        }

        iter->internal_handle = handle;
        iter->internal_find_data = data;
        iter->is_first = 1;
        return 0;
    }

    s32 fds_dir_iter_next(FdsDirIter *iter, SV *out_name, s32 *out_is_dir)
    {
        if (!iter || !out_name || !iter->internal_handle ||
            iter->internal_handle == INVALID_HANDLE_VALUE || !iter->internal_find_data)
            return 1;
        *out_name = SV_NULL;

        HANDLE handle = (HANDLE)iter->internal_handle;
        FdsWinDirIterData *data = (FdsWinDirIterData *)iter->internal_find_data;
        for (;;)
        {
            if (!iter->is_first && !FindNextFileW(handle, &data->find_data))
                return 1;
            iter->is_first = 0;
            const wchar_t *name = data->find_data.cFileName;
            if (wcscmp(name, L".") == 0 || wcscmp(name, L"..") == 0)
                continue;

            int converted = WideCharToMultiByte(CP_UTF8, 0, name, -1,
                                                data->name_utf8,
                                                (int)sizeof(data->name_utf8),
                                                NULL, NULL);
            if (converted <= 0)
                return 1;
            *out_name = sv_from_cstr(data->name_utf8);
            if (out_is_dir)
                *out_is_dir = (data->find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
            return 0;
        }
    }

    void fds_dir_iter_close(FdsDirIter *iter)
    {
        if (!iter)
            return;
        if (iter->internal_handle && iter->internal_handle != INVALID_HANDLE_VALUE)
            FindClose((HANDLE)iter->internal_handle);
        FDS_FREE(iter->internal_find_data);
        memset(iter, 0, sizeof(*iter));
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
        return unlink(filepath) == 0 ? 0 : 1;
    }

    s32 fds_dir_delete(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        return rmdir(dirpath) == 0 ? 0 : 1;
    }

    s32 fds_dir_create(const char *dirpath)
    {
        if (!dirpath)
            return 1;
        return mkdir(dirpath, 0755) == 0 ? 0 : 1;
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
        if (!iter)
            return 1;
        memset(iter, 0, sizeof(*iter));
        if (!dirpath || !*dirpath)
            return 1;

        DIR *d = opendir(dirpath);
        if (!d)
            return 1;
        iter->internal_handle = d;
        return 0;
    }

    s32 fds_dir_iter_next(FdsDirIter *iter, SV *out_name, s32 *out_is_dir)
    {
        if (!iter || !out_name || !iter->internal_handle)
            return 1;
        *out_name = SV_NULL;

        DIR *d = (DIR *)iter->internal_handle;
        struct dirent *dir;
        while ((dir = readdir(d)) != NULL)
        {
            if (strcmp(dir->d_name, ".") == 0 || strcmp(dir->d_name, "..") == 0)
                continue;

            *out_name = sv_from_cstr(dir->d_name);
            if (out_is_dir)
            {
                s32 is_dir = (dir->d_type == DT_DIR) ? 1 : 0;
                if (dir->d_type == DT_UNKNOWN || dir->d_type == DT_LNK)
                {
                    struct stat st;
                    is_dir = (fstatat(dirfd(d), dir->d_name, &st, 0) == 0 &&
                              S_ISDIR(st.st_mode)) ? 1 : 0;
                }
                *out_is_dir = is_dir;
            }
            return 0;
        }
        return 1;
    }

    void fds_dir_iter_close(FdsDirIter *iter)
    {
        if (!iter)
            return;
        if (iter->internal_handle)
            closedir((DIR *)iter->internal_handle);
        FDS_FREE(iter->internal_find_data);
        memset(iter, 0, sizeof(*iter));
    }
#endif

    // Work on both platforms: they only call the per-platform functions above.
    s32 fds_file_delete_force(const char *filepath)
    {
        if (!filepath)
            return 1;

#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        /* We convert the path to UTF-16 so that the Cyrillic alphabet works */
        wchar_t *wpath = fds_internal_utf8_to_utf16(filepath);
        if (!wpath)
            return 1;

        /* Remove the "Read-Only" attribute.
         * This is often needed to remove files from folders like .git/ */
        SetFileAttributesW(wpath, FILE_ATTRIBUTE_NORMAL);

        s32 result = (DeleteFileW(wpath) != 0) ? 0 : 1;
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
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
#endif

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
            if (!path_cstr)
            {
                has_errors = 1;
                sb_free(&full_path);
                continue;
            }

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
        wchar_t *wdir = fds_internal_utf8_to_utf16(dirpath);
        if (!wdir)
            return 1;

        SetFileAttributesW(wdir, FILE_ATTRIBUTE_NORMAL);
        s32 dir_result = (RemoveDirectoryW(wdir) != 0) ? 0 : 1;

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

        block_header *h = (block_header *)a->tmp_free;
        while (h && h->size < size)
            h = h->next;

        if (!h)
        {
            h = raw_alloc_block(a, size);
            if (!h)
                return NULL;
        }
        else
        {
            /* Preserve the block's actual capacity for future reuse. */
            list_remove((block_header **)&a->tmp_free, h);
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

        block_header *h = (block_header *)a->tmp_free;
        while (h && h->size < size)
            h = h->next;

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
            /* Preserve the block's actual capacity for future reuse. */
            list_remove((block_header **)&a->tmp_free, h);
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

        /* Scratch blocks belong to the allocator active at arena creation. */
        if (a == fds_internal_arena_owner && alloc_owned(a))
            fds_internal_arena_destroy();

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
                tls_default_allocator = fds_allocator_create();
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
        if (tls_alloc_stack_depth >= FDS_MAX_ALLOC_STACK)
        {
            fds_log(FERROR, "Allocator context stack overflow (max %d)",
                    FDS_MAX_ALLOC_STACK);
            return;
        }
        tls_alloc_stack[tls_alloc_stack_depth++] = tls_current_allocator;
        tls_current_allocator = a;
    }

    void fds_allocator_pop(void)
    {
        if (tls_alloc_stack_depth <= 0)
        {
            fds_log(FERROR, "Allocator context stack underflow");
            return;
        }
        tls_current_allocator = tls_alloc_stack[--tls_alloc_stack_depth];
    }

    usize fds_allocator_live_blocks_count(fds_allocator *a)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a)
            return 0;
        if (alloc_owned(a))
            alloc_drain_inbox(a);
        return a->live_blocks_count;
    }

#ifdef DEBUG_MEM
    void fds_allocator_get_stats(fds_allocator *a, fds_allocator_stats *out_stats)
    {
        if (!a)
            a = fds_allocator_current();
        if (!a || !out_stats)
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

    static bool fds_cmd_size_add(usize *total, usize amount)
    {
        if (amount > SIZE_MAX - *total)
            return false;
        *total += amount;
        return true;
    }

    /* Returns the number of bytes needed for one quoted argument, excluding NUL. */
    static bool fds_cmd_quoted_size(const char *arg, usize *out_size)
    {
        if (!arg)
            arg = "";

        usize size = 2;
#ifdef _WIN32
        const char *p = arg;
        while (*p)
        {
            if (*p == '\\')
            {
                usize slashes = 0;
                while (*p == '\\')
                {
                    if (slashes == SIZE_MAX)
                        return false;
                    ++slashes;
                    ++p;
                }
                if (*p == '"')
                {
                    if (slashes > (SIZE_MAX - 2) / 2 ||
                        !fds_cmd_size_add(&size, slashes * 2 + 2))
                        return false;
                    ++p;
                }
                else if (*p == '\0')
                {
                    if (slashes > SIZE_MAX / 2 ||
                        !fds_cmd_size_add(&size, slashes * 2))
                        return false;
                }
                else
                {
                    if (!fds_cmd_size_add(&size, slashes + 1))
                        return false;
                    ++p;
                }
            }
            else if (*p == '"')
            {
                if (!fds_cmd_size_add(&size, 2))
                    return false;
                ++p;
            }
            else
            {
                if (!fds_cmd_size_add(&size, 1))
                    return false;
                ++p;
            }
        }
#else
        for (const char *p = arg; *p; ++p)
        {
            if (!fds_cmd_size_add(&size, (*p == '\'') ? 4 : 1))
                return false;
        }
#endif
        *out_size = size;
        return true;
    }

    /* Writes one quoted argument and returns the first byte after it. */
    static char *fds_cmd_write_quoted(char *out, const char *arg)
    {
        if (!arg)
            arg = "";
#ifdef _WIN32
        *out++ = '"';
        const char *p = arg;
        while (*p)
        {
            if (*p == '\\')
            {
                usize slashes = 0;
                while (*p == '\\')
                {
                    ++slashes;
                    ++p;
                }
                if (*p == '"')
                {
                    for (usize i = 0; i < slashes * 2 + 1; ++i)
                        *out++ = '\\';
                    *out++ = '"';
                    ++p;
                }
                else if (*p == '\0')
                {
                    for (usize i = 0; i < slashes * 2; ++i)
                        *out++ = '\\';
                }
                else
                {
                    for (usize i = 0; i < slashes; ++i)
                        *out++ = '\\';
                    *out++ = *p++;
                }
            }
            else if (*p == '"')
            {
                *out++ = '\\';
                *out++ = '"';
                ++p;
            }
            else
                *out++ = *p++;
        }
        *out++ = '"';
#else
        *out++ = '\'';
        for (const char *p = arg; *p; ++p)
        {
            if (*p == '\'')
            {
                memcpy(out, "'\\''", 4);
                out += 4;
            }
            else
                *out++ = *p;
        }
        *out++ = '\'';
#endif
        return out;
    }

    char *fds_cmd_render(const FdsCmd *cmd)
    {
        if (cmd && cmd->size > 0 && !cmd->data)
            return NULL;

        usize total = 0;
        if (cmd)
        {
            for (usize i = 0; i < cmd->size; ++i)
            {
                usize quoted_size;
                if (!fds_cmd_quoted_size(cmd->data[i], &quoted_size) ||
                    !fds_cmd_size_add(&total, quoted_size) ||
                    (i + 1 < cmd->size && !fds_cmd_size_add(&total, 1)))
                    return NULL;
            }
        }

        if (total == SIZE_MAX)
            return NULL;
        char *result = (char *)FDS_MALLOC(total + 1);
        if (!result)
            return NULL;

        char *out = result;
        if (cmd)
        {
            for (usize i = 0; i < cmd->size; ++i)
            {
                if (i > 0)
                    *out++ = ' ';
                out = fds_cmd_write_quoted(out, cmd->data[i]);
            }
        }
        *out = '\0';
        return result;
    }

    fds_cmd_result fds_cmd_run_sa(const FdsCmd *cmd)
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
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wcmd = fds_internal_utf8_to_utf16(cmd_utf8);
        if (!wcmd)
            return false;

        STARTUPINFOW si = zero;
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = zero;

        bool success = CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL,
                                      &si, &pi) != 0;

        if (!success)
            return false;

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
#else
        pthread_mutex_lock(&fds_spawn_mutex);
        pid_t pid = fork();
        if (pid != 0)
            pthread_mutex_unlock(&fds_spawn_mutex);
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

    static bool fds_exec_candidate_exists(const char *candidate_utf8)
    {
        if (!candidate_utf8 || !candidate_utf8[0])
            return false;
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
        wchar_t *wpath = fds_internal_utf8_to_utf16(candidate_utf8);
        if (!wpath)
            return false;
        DWORD attrs = GetFileAttributesW(wpath);
        return attrs != INVALID_FILE_ATTRIBUTES &&
               !(attrs & FILE_ATTRIBUTE_DIRECTORY);
#else
        struct stat st;
        return stat(candidate_utf8, &st) == 0 &&
               S_ISREG(st.st_mode) &&
               access(candidate_utf8, X_OK) == 0;
#endif
    }

    static bool fds_exec_probe_with_ext(const char *base_path,
                                        bool has_ext,
                                        SV pathext_sv,
                                        SB *out_path)
    {
#ifdef _WIN32
        SV exts = has_ext ? sv_new() : pathext_sv;
        for (;;)
        {
            usize esep = has_ext ? SV_NPOS : sv_find_char(exts, ';');
            SV ext = has_ext ? sv_new()
                             : ((esep == SV_NPOS) ? exts : sv_from_parts(exts.data, esep));

            if (has_ext || ext.count > 0)
            {
                SB candidate = sb_from_cstr(base_path);
                if (ext.count > 0)
                    sb_append_n(&candidate, ext.data, ext.count);
                const char *cstr = sb_to_cstr(&candidate);
                if (cstr && fds_exec_candidate_exists(cstr))
                {
                    if (out_path)
                    {
                        sb_free(out_path);
                        *out_path = candidate;
                    }
                    else
                    {
                        sb_free(&candidate);
                    }
                    return true;
                }
                sb_free(&candidate);
            }

            if (has_ext || esep == SV_NPOS)
                break;
            exts = sv_from_parts(exts.data + esep + 1, exts.count - esep - 1);
        }
        return false;
#else
        (void)has_ext;
        (void)pathext_sv;
        if (fds_exec_candidate_exists(base_path))
        {
            if (out_path)
            {
                sb_free(out_path);
                *out_path = sb_from_cstr(base_path);
            }
            return true;
        }
        return false;
#endif
    }

    bool fds_find_executable(const char *name, SB *out_path)
    {
        if (!name || !name[0])
            return false;

        bool has_sep = (strchr(name, '/') != NULL || strchr(name, '\\') != NULL);
#ifdef _WIN32
        const char *slash = strrchr(name, '/');
        const char *bslash = strrchr(name, '\\');
        const char *base = name;
        if (slash && slash + 1 > base) base = slash + 1;
        if (bslash && bslash + 1 > base) base = bslash + 1;
        bool has_ext = strchr(base, '.') != NULL;

        char *pathext_owned = has_ext ? NULL : fds_env_get("PATHEXT");
        const char *pathext_cstr =
            (pathext_owned && pathext_owned[0]) ? pathext_owned : ".COM;.EXE;.BAT;.CMD";
        SV pathext_sv = sv_from_cstr(pathext_cstr);
#else
        bool has_ext = false;
        SV pathext_sv = sv_new();
#endif

        bool found = false;
        if (has_sep)
        {
            found = fds_exec_probe_with_ext(name, has_ext, pathext_sv, out_path);
#ifdef _WIN32
            FDS_FREE(pathext_owned);
#endif
            return found;
        }

        char *path_env = fds_env_get("PATH");
        if (!path_env || !path_env[0])
        {
            FDS_FREE(path_env);
#ifdef _WIN32
            FDS_FREE(pathext_owned);
#endif
            return false;
        }

        const char list_sep = FDS_PATH_LIST_SEP[0];
        SV env = sv_from_cstr(path_env);
        while (env.count > 0)
        {
            usize sep = sv_find_char(env, list_sep);
            SV dir = (sep == SV_NPOS) ? env : sv_from_parts(env.data, sep);
            env = (sep == SV_NPOS)
                      ? sv_new()
                      : sv_from_parts(env.data + sep + 1, env.count - sep - 1);

#ifdef _WIN32
            // Strip optional surrounding quotes in Windows PATH entries.
            if (dir.count >= 2 && dir.data[0] == '"' && dir.data[dir.count - 1] == '"')
            {
                dir.data += 1;
                dir.count -= 2;
            }
#endif
            if (!dir.count)
                continue;

            SB candidate = sb_new();
            sb_append_n(&candidate, dir.data, dir.count);
            char last = candidate.count > 0 ? candidate.items[candidate.count - 1] : '\0';
#ifdef _WIN32
            if (last != '\\' && last != '/')
                sb_append_char(&candidate, '\\');
#else
            if (last != '/')
                sb_append_char(&candidate, '/');
#endif
            sb_append(&candidate, name);

            const char *cstr = sb_to_cstr(&candidate);
            if (cstr && fds_exec_probe_with_ext(cstr, has_ext, pathext_sv, out_path))
            {
                sb_free(&candidate);
                found = true;
                break;
            }
            sb_free(&candidate);
        }

        FDS_FREE(path_env);
#ifdef _WIN32
        FDS_FREE(pathext_owned);
#endif
        return found;
    }

    bool fds_has_executable(const char *name)
    {
        return fds_find_executable(name, NULL);
    }

    static bool fds_file_info_is_newer(const FdsFileInfo *a,
                                       const FdsFileInfo *b)
    {
        return a->modified_sec > b->modified_sec ||
               (a->modified_sec == b->modified_sec &&
                a->modified_nsec > b->modified_nsec);
    }

    s32 fds_needs_rebuild(const char *output_path, const char *input_path)
    {
        if (!output_path || !input_path)
            return -1;

        FdsFileInfo input_info;
        if (fds_file_stat(input_path, &input_info) != 0)
            return -1;

        FdsFileInfo output_info;
        if (fds_file_stat(output_path, &output_info) != 0)
            return 1;

        return fds_file_info_is_newer(&input_info, &output_info) ? 1 : 0;
    }

    s32 fds_needs_rebuild_many(const char *output_path, const char *const *inputs,
                               usize input_count)
    {
        if (!output_path || (input_count > 0 && !inputs))
            return -1;

        // A missing output always needs to be generated, even with no inputs.
        FdsFileInfo output_info;
        if (fds_file_stat(output_path, &output_info) != 0)
            return 1;

        for (usize i = 0; i < input_count; ++i)
        {
            if (!inputs[i])
                return -1;
            FdsFileInfo input_info;
            if (fds_file_stat(inputs[i], &input_info) != 0)
                return -1;
            if (fds_file_info_is_newer(&input_info, &output_info))
                return 1;
        }
        return 0;
    }

    s32 fds_needs_rebuild_many_sv(SV output_path, const SV *inputs,
                                  usize input_count)
    {
        if (output_path.count == 0 || !output_path.data ||
            (input_count > 0 && !inputs))
            return -1;

        char *output_cstr = sv_to_cstr(output_path);
        if (!output_cstr)
            return -1;

        s32 result = 1;
        FdsFileInfo output_info;
        if (fds_file_stat(output_cstr, &output_info) == 0)
        {
            result = 0;
            for (usize i = 0; i < input_count; ++i)
            {
                if (inputs[i].count == 0 || !inputs[i].data)
                {
                    result = -1;
                    break;
                }
                char *input_cstr = sv_to_cstr(inputs[i]);
                if (!input_cstr)
                {
                    result = -1;
                    break;
                }
                FdsFileInfo input_info;
                bool stat_ok = fds_file_stat(input_cstr, &input_info) == 0;
                FDS_FREE(input_cstr);
                if (!stat_ok)
                {
                    result = -1;
                    break;
                }
                if (fds_file_info_is_newer(&input_info, &output_info))
                {
                    result = 1;
                    break;
                }
            }
        }
        FDS_FREE(output_cstr);
        return result;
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
        fds_snprintf(out, out_sz, "%s", argv0 ? argv0 : "");
#ifdef _WIN32
        usize n = strlen(out);
        s32 has_exe = (n >= 4 && _stricmp(out + n - 4, ".exe") == 0);
        if (!has_exe)
        {
            char with_exe[1024];
            fds_snprintf(with_exe, sizeof(with_exe), "%s.exe", out);
            if (fds_file_exists(with_exe) == 0 || fds_file_exists(out) != 0)
                fds_snprintf(out, out_sz, "%s", with_exe);
        }
#endif
    }

    static void fds_restart_self(s32 argc, char **argv, const char *binary_path)
    {
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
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
        fds_snprintf(temp_binary_path, sizeof(temp_binary_path), "%s.tmp", binary_path);
        fds_snprintf(old_binary_path, sizeof(old_binary_path), "%s.old", binary_path);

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

        // Release per-thread scratch storage before cleaning up its allocator.
        fds_thread_cleanup();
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
        if (stack_size > (usize)UINT_MAX)
        {
            free(ctx);
            return false;
        }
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
        s32 rc = pthread_attr_init(&attr);
        if (rc != 0)
        {
            free(ctx);
            return false;
        }
        if (stack_size > 0)
        {
            rc = pthread_attr_setstacksize(&attr, stack_size);
            if (rc != 0)
            {
                pthread_attr_destroy(&attr);
                free(ctx);
                return false;
            }
        }
        rc = pthread_create(&t->handle, &attr, fds_thread_entry, ctx);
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
        BOOL got_code = GetExitCodeThread(h, &code);
        CloseHandle(h);
        t->is_valid = false;
        if (!got_code)
            return false;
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
        if (!CloseHandle((HANDLE)t->handle))
            return false;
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
        if (style != FDS_PATH_POSIX && style != FDS_PATH_WINDOWS)
            return FDS_PATH_ERR_BAD_KIND;

        bool win = style == FDS_PATH_WINDOWS;
        usize prefix_units = 0;
        switch (p->kind)
        {
        case FDS_PATH_RELATIVE:
            if (p->drive != 0)
                return FDS_PATH_ERR_BAD_KIND;
            break;
        case FDS_PATH_ROOTED:
            if (p->drive != 0)
                return FDS_PATH_ERR_BAD_KIND;
            prefix_units = 1;
            break;
        case FDS_PATH_DRIVE_RELATIVE:
            if (!win || p->drive < 'A' || p->drive > 'Z')
                return FDS_PATH_ERR_BAD_KIND;
            prefix_units = 2;
            break;
        case FDS_PATH_DRIVE_ABSOLUTE:
            if (!win || p->drive < 'A' || p->drive > 'Z')
                return FDS_PATH_ERR_BAD_KIND;
            prefix_units = 3;
            break;
        case FDS_PATH_UNC:
            if (!win || p->drive != 0)
                return FDS_PATH_ERR_BAD_KIND;
            if (p->parts.size < 2)
                return FDS_PATH_ERR_BAD_UNC;
            prefix_units = 2;
            break;
        default:
            return FDS_PATH_ERR_BAD_KIND;
        }

        usize total_units = prefix_units;
        for (usize i = 0; i < p->parts.size; i++)
        {
            const char *name = p->parts.data ? p->parts.data[i] : NULL;
            if (!name)
                return FDS_PATH_ERR_EMPTY;
            FdsPathError err = fds_path_validate_name(name, style);
            if (err != FDS_PATH_OK)
                return err;
            if (p->kind == FDS_PATH_UNC && i < 2 &&
                (!strcmp(name, ".") || !strcmp(name, "..")))
                return FDS_PATH_ERR_BAD_UNC;

            usize name_units = win ? fds_path_utf16_len(name) : strlen(name);
            if (name_units > SIZE_MAX - total_units)
                return FDS_PATH_ERR_TOO_LONG;
            total_units += name_units;
            if (i > 0)
            {
                if (total_units == SIZE_MAX)
                    return FDS_PATH_ERR_TOO_LONG;
                total_units++;
            }
        }

        // An empty relative path is formatted as ".". Limits include the NUL.
        if (p->parts.size == 0 && prefix_units == 0)
            total_units = 1;
        if (total_units == SIZE_MAX)
            return FDS_PATH_ERR_TOO_LONG;
        total_units++;

        usize max_units = win ? FDS_PATH_WINDOWS_MAX : FDS_PATH_POSIX_MAX;
        return total_units > max_units ? FDS_PATH_ERR_TOO_LONG : FDS_PATH_OK;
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
        if (fds_path_validate(p, style) != FDS_PATH_OK)
            return NULL;

        bool win = style == FDS_PATH_WINDOWS;
        char sep = win ? '\\' : '/';
        usize prefix_bytes = 0;
        switch (p->kind)
        {
        case FDS_PATH_RELATIVE:
            break;
        case FDS_PATH_ROOTED:
            prefix_bytes = 1;
            break;
        case FDS_PATH_DRIVE_RELATIVE:
            prefix_bytes = 2;
            break;
        case FDS_PATH_DRIVE_ABSOLUTE:
            prefix_bytes = 3;
            break;
        case FDS_PATH_UNC:
            prefix_bytes = 2;
            break;
        default:
            break;
        }

        usize total_bytes = prefix_bytes;
        for (usize i = 0; i < p->parts.size; i++)
        {
            usize len = strlen(p->parts.data[i]);
            if (len > SIZE_MAX - total_bytes)
                return NULL;
            total_bytes += len;
            if (i > 0)
            {
                if (total_bytes == SIZE_MAX)
                    return NULL;
                total_bytes++;
            }
        }
        if (p->parts.size == 0 && prefix_bytes == 0)
            total_bytes = 1; /* "." */
        if (total_bytes == SIZE_MAX)
            return NULL;
        total_bytes++; /* NUL */

        char *result = (char *)FDS_MALLOC(total_bytes);
        if (!result)
            return NULL;
        char *dst = result;
        switch (p->kind)
        {
        case FDS_PATH_RELATIVE:
            break;
        case FDS_PATH_ROOTED:
            *dst++ = sep;
            break;
        case FDS_PATH_DRIVE_RELATIVE:
            *dst++ = p->drive;
            *dst++ = ':';
            break;
        case FDS_PATH_DRIVE_ABSOLUTE:
            *dst++ = p->drive;
            *dst++ = ':';
            *dst++ = sep;
            break;
        case FDS_PATH_UNC:
            *dst++ = '\\';
            *dst++ = '\\';
            break;
        default:
            break;
        }
        if (p->parts.size == 0 && prefix_bytes == 0)
            *dst++ = '.';
        for (usize i = 0; i < p->parts.size; i++)
        {
            if (i > 0)
                *dst++ = sep;
            usize len = strlen(p->parts.data[i]);
            memcpy(dst, p->parts.data[i], len);
            dst += len;
        }
        *dst = '\0';
        return result;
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



    //=======================================================
    //                  MD5 IMPLEMENTATION
    //=======================================================

    static void fds_md5_build_table(void)
    {
        for (u32 i = 0; i < 64; ++i)
            fds_md5_k[i] = (u32)(fabs(sin((f64)(i + 1u))) * 4294967296.0);
    }

    static inline u32 fds_md5_rotl32(u32 x, u32 r)
    {
        return (x << r) | (x >> (32u - r));
    }

    static void fds_md5_write32le(u8 *dst, u32 v)
    {
        dst[0] = (u8)(v & 0xFFU);
        dst[1] = (u8)((v >> 8) & 0xFFU);
        dst[2] = (u8)((v >> 16) & 0xFFU);
        dst[3] = (u8)((v >> 24) & 0xFFU);
    }

    static void fds_md5_transform(u32 state[4], const u8 block[64])
    {
        static const u8 shift_per_round[4][4] = {
            {7, 12, 17, 22},
            {5,  9, 14, 20},
            {4, 11, 16, 23},
            {6, 10, 15, 21}
        };

        u32 w[16];
        for (u32 i = 0; i < 16; ++i)
            w[i] = fds_hash_read32le(block + i * 4);

        u32 a = state[0];
        u32 b = state[1];
        u32 c = state[2];
        u32 d = state[3];

        for (u32 i = 0; i < 64; ++i)
        {
            u32 round = i / 16u;
            u32 f, g;
            if (round == 0)
            {
                f = (b & c) | ((~b) & d);
                g = i;
            }
            else if (round == 1)
            {
                f = (d & b) | ((~d) & c);
                g = (5u * i + 1u) % 16u;
            }
            else if (round == 2)
            {
                f = b ^ c ^ d;
                g = (3u * i + 5u) % 16u;
            }
            else
            {
                f = c ^ (b | (~d));
                g = (7u * i) % 16u;
            }

            u32 s = shift_per_round[round][i % 4u];
            u32 next_a = d;
            d = c;
            c = b;
            b = b + fds_md5_rotl32(a + f + fds_md5_k[i] + w[g], s);
            a = next_a;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    }

    bool fds_md5_init(FdsMd5 *ctx)
    {
        if (!ctx)
            return false;

        fds_once(&fds_md5_table_once, fds_md5_build_table);
        ctx->state[0] = 0x67452301U;
        ctx->state[1] = 0xefcdab89U;
        ctx->state[2] = 0x98badcfeU;
        ctx->state[3] = 0x10325476U;
        ctx->byte_count = 0;
        ctx->buffer_len = 0;
        ctx->initialized = true;
        return true;
    }

    bool fds_md5_update(FdsMd5 *ctx, const void *data, usize size)
    {
        if (!ctx || !ctx->initialized || (size != 0 && !data))
            return false;
        if (size == 0)
            return true;

        const u8 *bytes = (const u8 *)data;
        ctx->byte_count += (u64)size;

        if (ctx->buffer_len > 0)
        {
            usize space = 64 - ctx->buffer_len;
            if (size < space)
            {
                memcpy(ctx->buffer + ctx->buffer_len, bytes, size);
                ctx->buffer_len += size;
                return true;
            }
            memcpy(ctx->buffer + ctx->buffer_len, bytes, space);
            fds_md5_transform(ctx->state, ctx->buffer);
            bytes += space;
            size -= space;
            ctx->buffer_len = 0;
        }

        while (size >= 64)
        {
            fds_md5_transform(ctx->state, bytes);
            bytes += 64;
            size -= 64;
        }

        if (size > 0)
        {
            memcpy(ctx->buffer, bytes, size);
            ctx->buffer_len = size;
        }
        return true;
    }

    bool fds_md5_finish(const FdsMd5 *ctx, u8 out_digest[16])
    {
        if (!ctx || !ctx->initialized || !out_digest)
            return false;

        // Work on a copy so finish() does not mutate or invalidate ctx.
        FdsMd5 copy = *ctx;
        u64 bit_count = copy.byte_count * 8ULL;

        u8 pad[64];
        memset(pad, 0, sizeof(pad));
        pad[0] = 0x80U;

        usize pad_len = (copy.buffer_len < 56) ? (56 - copy.buffer_len)
                                               : (120 - copy.buffer_len);
        fds_md5_update(&copy, pad, pad_len);

        u8 len_bytes[8];
        fds_md5_write32le(len_bytes, (u32)(bit_count & 0xFFFFFFFFULL));
        fds_md5_write32le(len_bytes + 4, (u32)((bit_count >> 32) & 0xFFFFFFFFULL));
        fds_md5_update(&copy, len_bytes, 8);

        for (u32 i = 0; i < 4; ++i)
            fds_md5_write32le(out_digest + i * 4, copy.state[i]);

        return true;
    }

    bool fds_md5_compute(const void *data, usize size, u8 out_digest[16])
    {
        if (!out_digest || (size != 0 && !data))
            return false;

        FdsMd5 ctx;
        return fds_md5_init(&ctx) &&
               fds_md5_update(&ctx, data, size) &&
               fds_md5_finish(&ctx, out_digest);
    }

    bool fds_md5_to_hex(const u8 digest[16], char out_hex[33])
    {
        if (!digest || !out_hex)
            return false;

        static const char hex[] = "0123456789abcdef";
        for (usize i = 0; i < 16; ++i)
        {
            out_hex[i * 2] = hex[(digest[i] >> 4) & 0x0FU];
            out_hex[i * 2 + 1] = hex[digest[i] & 0x0FU];
        }
        out_hex[32] = '\0';
        return true;
    }

    FdsMd5Digest fds_hash_md5_data(const void *data, usize size)
    {
        FdsMd5Digest digest = zero;
        if (size != 0 && !data)
            return digest;
        (void)fds_md5_compute(data, size, digest.bytes);
        return digest;
    }

    FdsMd5Digest fds_hash_md5_sv(SV sv)
    {
        return fds_hash_md5_data(sv.data, sv.count);
    }

    FdsMd5Digest fds_hash_md5_cstr(const char *str)
    {
        return str ? fds_hash_md5_data(str, strlen(str)) : (FdsMd5Digest)zero;
    }

    bool fds_md5_digest_eq(FdsMd5Digest a, FdsMd5Digest b)
    {
        return memcmp(a.bytes, b.bytes, sizeof(a.bytes)) == 0;
    }



    //=======================================================
    //                 SHA-1 IMPLEMENTATION
    //=======================================================

    static u32 fds_sha1_rotl32(u32 value, u32 shift)
    {
        return (value << shift) | (value >> (32u - shift));
    }

    static u32 fds_sha1_read32be(const u8 *src)
    {
        return ((u32)src[0] << 24) |
               ((u32)src[1] << 16) |
               ((u32)src[2] << 8) |
               (u32)src[3];
    }

    static void fds_sha1_write32be(u8 *dst, u32 value)
    {
        dst[0] = (u8)(value >> 24);
        dst[1] = (u8)(value >> 16);
        dst[2] = (u8)(value >> 8);
        dst[3] = (u8)value;
    }

    static void fds_sha1_write64be(u8 *dst, u64 value)
    {
        for (u32 i = 0; i < 8u; ++i)
            dst[i] = (u8)(value >> (56u - i * 8u));
    }

    static void fds_sha1_transform(u32 state[5], const u8 block[64])
    {
        u32 words[80];
        for (u32 i = 0; i < 16u; ++i)
            words[i] = fds_sha1_read32be(block + i * 4u);
        for (u32 i = 16u; i < 80u; ++i)
            words[i] = fds_sha1_rotl32(words[i - 3u] ^ words[i - 8u] ^
                                       words[i - 14u] ^ words[i - 16u], 1u);

        u32 a = state[0];
        u32 b = state[1];
        u32 c = state[2];
        u32 d = state[3];
        u32 e = state[4];

        for (u32 i = 0; i < 80u; ++i)
        {
            u32 f;
            u32 k;
            if (i < 20u)
            {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999u;
            }
            else if (i < 40u)
            {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            }
            else if (i < 60u)
            {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            }
            else
            {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }

            u32 temp = fds_sha1_rotl32(a, 5u) + f + e + k + words[i];
            e = d;
            d = c;
            c = fds_sha1_rotl32(b, 30u);
            b = a;
            a = temp;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
    }

    bool fds_sha1_init(FdsSha1 *ctx)
    {
        if (!ctx)
            return false;

        ctx->state[0] = 0x67452301u;
        ctx->state[1] = 0xEFCDAB89u;
        ctx->state[2] = 0x98BADCFEu;
        ctx->state[3] = 0x10325476u;
        ctx->state[4] = 0xC3D2E1F0u;
        ctx->byte_count = 0;
        memset(ctx->buffer, 0, sizeof(ctx->buffer));
        ctx->buffer_len = 0;
        ctx->initialized = true;
        return true;
    }

    bool fds_sha1_update(FdsSha1 *ctx, const void *data, usize size)
    {
        if (!ctx || !ctx->initialized || ctx->buffer_len >= 64u ||
            ctx->byte_count > (UINT64_MAX >> 3) || (size != 0u && !data))
            return false;
        if (size == 0u)
            return true;

        // SHA-1 encodes the message length in a 64-bit bit count. Reject input
        // that would exceed the standard's representable message length.
        u64 add_bytes = (u64)size;
        if ((usize)add_bytes != size ||
            add_bytes > (UINT64_MAX >> 3) - ctx->byte_count)
            return false;

        const u8 *bytes = (const u8 *)data;
        ctx->byte_count += add_bytes;

        if (ctx->buffer_len > 0u)
        {
            usize space = 64u - ctx->buffer_len;
            if (size < space)
            {
                memcpy(ctx->buffer + ctx->buffer_len, bytes, size);
                ctx->buffer_len += size;
                return true;
            }
            memcpy(ctx->buffer + ctx->buffer_len, bytes, space);
            fds_sha1_transform(ctx->state, ctx->buffer);
            bytes += space;
            size -= space;
            ctx->buffer_len = 0u;
        }

        while (size >= 64u)
        {
            fds_sha1_transform(ctx->state, bytes);
            bytes += 64u;
            size -= 64u;
        }

        if (size > 0u)
        {
            memcpy(ctx->buffer, bytes, size);
            ctx->buffer_len = size;
        }
        return true;
    }

    bool fds_sha1_finish(const FdsSha1 *ctx, u8 out_digest[20])
    {
        if (!ctx || !ctx->initialized || !out_digest || ctx->buffer_len >= 64u ||
            ctx->byte_count > (UINT64_MAX >> 3))
            return false;

        // Finalize a local state copy; finish() is repeatable and does not
        // invalidate the streaming context.
        u32 state[5];
        memcpy(state, ctx->state, sizeof(state));

        u8 final_blocks[128];
        usize final_size = (ctx->buffer_len < 56u) ? 64u : 128u;
        memset(final_blocks, 0, final_size);
        if (ctx->buffer_len > 0u)
            memcpy(final_blocks, ctx->buffer, ctx->buffer_len);
        final_blocks[ctx->buffer_len] = 0x80u;
        fds_sha1_write64be(final_blocks + final_size - 8u,
                           ctx->byte_count * 8u);

        for (usize offset = 0; offset < final_size; offset += 64u)
            fds_sha1_transform(state, final_blocks + offset);

        for (u32 i = 0; i < 5u; ++i)
            fds_sha1_write32be(out_digest + i * 4u, state[i]);
        return true;
    }

    bool fds_sha1_compute(const void *data, usize size, u8 out_digest[20])
    {
        if (!out_digest || (size != 0u && !data))
            return false;

        FdsSha1 ctx;
        return fds_sha1_init(&ctx) &&
               fds_sha1_update(&ctx, data, size) &&
               fds_sha1_finish(&ctx, out_digest);
    }

    bool fds_sha1_to_hex(const u8 digest[20], char out_hex[41])
    {
        if (!digest || !out_hex)
            return false;

        static const char hex[] = "0123456789abcdef";
        for (usize i = 0; i < 20u; ++i)
        {
            out_hex[i * 2u] = hex[(digest[i] >> 4) & 0x0Fu];
            out_hex[i * 2u + 1u] = hex[digest[i] & 0x0Fu];
        }
        out_hex[40] = '\0';
        return true;
    }

    FdsSha1Digest fds_hash_sha1_data(const void *data, usize size)
    {
        FdsSha1Digest digest = zero;
        if (size != 0u && !data)
            return digest;
        (void)fds_sha1_compute(data, size, digest.bytes);
        return digest;
    }

    FdsSha1Digest fds_hash_sha1_sv(SV sv)
    {
        return fds_hash_sha1_data(sv.data, sv.count);
    }

    FdsSha1Digest fds_hash_sha1_cstr(const char *str)
    {
        return str ? fds_hash_sha1_data(str, strlen(str)) : (FdsSha1Digest)zero;
    }

    bool fds_sha1_digest_eq(FdsSha1Digest a, FdsSha1Digest b)
    {
        return memcmp(a.bytes, b.bytes, sizeof(a.bytes)) == 0;
    }



    //=======================================================
    //                 CHECKSUM IMPLEMENTATION
    //=======================================================


    static void fds_checksum_build_tables(void)
    {
        for (u32 i = 0; i < 256; ++i)
        {
            u32 crc32 = i;
            u32 crc32c = i;
            for (u32 bit = 0; bit < 8; ++bit)
            {
                crc32 = (crc32 >> 1) ^
                        ((crc32 & 1U) ? FDS_CRC32_POLY : 0U);
                crc32c = (crc32c >> 1) ^
                         ((crc32c & 1U) ? FDS_CRC32C_POLY : 0U);
            }
            fds_checksum_crc32_table[i] = crc32;
            fds_checksum_crc32c_table[i] = crc32c;
        }
    }

    static u32 fds_checksum_crc_update(u32 state, const u8 *data,
                                       usize size, const u32 table[256])
    {
        for (usize i = 0; i < size; ++i)
        {
            u32 index = (state ^ data[i]) & 0xFFU;
            state = table[index] ^ (state >> 8);
        }
        return state;
    }

    bool fds_checksum_init(FdsChecksum *checksum,
                           FdsChecksumAlgorithm algorithm)
    {
        if (!checksum)
            return false;

        checksum->initialized = false;
        checksum->state = 0;
        checksum->algorithm = algorithm;

        switch (algorithm)
        {
        case FDS_CHECKSUM_CRC32:
        case FDS_CHECKSUM_CRC32C:
            fds_once(&fds_checksum_tables_once, fds_checksum_build_tables);
            checksum->state = 0xFFFFFFFFU;
            break;
        case FDS_CHECKSUM_ADLER32:
            checksum->state = 1U;
            break;
        default:
            return false;
        }

        checksum->initialized = true;
        return true;
    }

    bool fds_checksum_update(FdsChecksum *checksum,
                            const void *data, usize size)
    {
        if (!checksum || !checksum->initialized || (size != 0 && !data))
            return false;
        if (size == 0)
            return true;

        const u8 *bytes = (const u8 *)data;
        switch (checksum->algorithm)
        {
        case FDS_CHECKSUM_CRC32:
            checksum->state = fds_checksum_crc_update(
                checksum->state, bytes, size, fds_checksum_crc32_table);
            return true;
        case FDS_CHECKSUM_CRC32C:
            checksum->state = fds_checksum_crc_update(
                checksum->state, bytes, size, fds_checksum_crc32c_table);
            return true;
        case FDS_CHECKSUM_ADLER32:
        {
            u32 a = checksum->state & 0xFFFFU;
            u32 b = checksum->state >> 16;
            while (size != 0)
            {
                usize block = size > FDS_ADLER32_NMAX
                                  ? FDS_ADLER32_NMAX
                                  : size;
                size -= block;
                for (usize i = 0; i < block; ++i)
                {
                    a += bytes[i];
                    b += a;
                }
                a %= FDS_ADLER32_BASE;
                b %= FDS_ADLER32_BASE;
                bytes += block;
            }
            checksum->state = (b << 16) | a;
            return true;
        }
        default:
            return false;
        }
    }

    bool fds_checksum_finish(const FdsChecksum *checksum,
                             u32 *out_result)
    {
        if (!checksum || !checksum->initialized || !out_result)
            return false;

        switch (checksum->algorithm)
        {
        case FDS_CHECKSUM_CRC32:
        case FDS_CHECKSUM_CRC32C:
            *out_result = checksum->state ^ 0xFFFFFFFFU;
            return true;
        case FDS_CHECKSUM_ADLER32:
            *out_result = checksum->state;
            return true;
        default:
            return false;
        }
    }

    bool fds_checksum_compute(FdsChecksumAlgorithm algorithm,
                              const void *data, usize size,
                              u32 *out_result)
    {
        if (!out_result || (size != 0 && !data))
            return false;

        FdsChecksum checksum = zero;
        u32 result;
        if (!fds_checksum_init(&checksum, algorithm) ||
            !fds_checksum_update(&checksum, data, size) ||
            !fds_checksum_finish(&checksum, &result))
        {
            return false;
        }
        *out_result = result;
        return true;
    }

#undef FDS_CRC32_POLY
#undef FDS_CRC32C_POLY
#undef FDS_ADLER32_BASE
#undef FDS_ADLER32_NMAX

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
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
#endif
        if (!name || !name[0] || strchr(name, '='))
            return NULL;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        if (!wname)
            return NULL;

        SetLastError(ERROR_SUCCESS);
        DWORD needed = GetEnvironmentVariableW(wname, NULL, 0);

        if (needed == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
            return NULL;

        // The value can change between the two calls, so retry a few times.
        DWORD capacity = needed ? needed : 1;
        wchar_t *wvalue = NULL;

        for (s32 attempt = 0; attempt < 4; ++attempt)
        {
            wvalue = (wchar_t *)growing_arena_alloc_array(
                fds_internal_arena_get(), (usize)capacity, sizeof(wchar_t));
            if (!wvalue)
                break;

            wvalue[0] = L'\0';
            SetLastError(ERROR_SUCCESS);
            DWORD copied = GetEnvironmentVariableW(wname, wvalue, capacity);

            if (copied == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
            {
                wvalue = NULL;
                break;
            }
            if (copied < capacity)
                break; // success, a defined but empty variable has copied == 0

            wvalue = NULL;
            if (copied == MAXDWORD)
                break;
            capacity = copied + 1;
        }

        if (!wvalue)
            return NULL;

        char *scratch_result = fds_internal_utf16_to_utf8(wvalue);
        return scratch_result ? fds_strdup(scratch_result) : NULL;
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
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
#endif
        if (!name || !name[0] || !value || strchr(name, '='))
            return false;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        wchar_t *wvalue = fds_internal_utf8_to_utf16(value);
        BOOL ok = FALSE;

        if (wname && wvalue)
            ok = SetEnvironmentVariableW(wname, wvalue);

        return ok != 0;
#else
        return setenv(name, value, 1) == 0;
#endif
    }

    bool fds_env_unset(const char *name)
    {
#ifdef _WIN32
        FDS_INTERNAL_ARENA_SCOPE();
#endif
        if (!name || !name[0] || strchr(name, '='))
            return false;

#ifdef _WIN32
        wchar_t *wname = fds_internal_utf8_to_utf16(name);
        BOOL ok = wname ? SetEnvironmentVariableW(wname, NULL) : FALSE;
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
        FDS_INTERNAL_ARENA_SCOPE();
        DWORD capacity = MAX_PATH;

        for (s32 attempt = 0; attempt < 4; ++attempt)
        {
            wchar_t *buffer = (wchar_t *)growing_arena_alloc_array(
                fds_internal_arena_get(), (usize)capacity, sizeof(wchar_t));
            if (!buffer)
                return NULL;

            DWORD length = GetTempPathW(capacity, buffer);

            if (length == 0)
                break;

            if (length < capacity)
            {
                char *scratch_result = fds_internal_utf16_to_utf8(buffer);
                char *owned_result = scratch_result ? fds_strdup(scratch_result) : NULL;
                return owned_result ? fds_env_clean_path(owned_result) : NULL;
            }

            if (length == MAXDWORD)
                break;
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
        FDS_INTERNAL_ARENA_SCOPE();
        // fds_get_cwd uses the ANSI API; this one keeps non-ASCII folders intact.
        DWORD need = GetCurrentDirectoryW(0, NULL);
        wchar_t *wide = need ? (wchar_t *)growing_arena_alloc_array(
                                   fds_internal_arena_get(), (usize)need,
                                   sizeof(wchar_t))
                             : NULL;
        if (wide)
        {
            DWORD got = GetCurrentDirectoryW(need, wide);
            if (got > 0 && got < need)
                cwd = fds_internal_utf16_to_utf8(wide);
        }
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
#ifndef _WIN32
        FDS_FREE(cwd);
#endif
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
        if (!out)
        {
            FDS_FREE(str);
            return false;
        }
        memset(out, 0, sizeof(*out));
        if (!str)
            return false;
        bool ok = fds_path_parse(out, str, FDS_PATH_NATIVE) == FDS_PATH_OK;
        FDS_FREE(str);
        return ok;
    }

    bool fds_path_user_home(FdsPath *out)
    {
        if (!out)
            return false;
        return fds_path_from_owned(out, fds_get_user_home());
    }
    bool fds_path_user_config_dir(FdsPath *out)
    {
        if (!out)
            return false;
        return fds_path_from_owned(out, fds_get_user_config_dir());
    }
    bool fds_path_user_cache_dir(FdsPath *out)
    {
        if (!out)
            return false;
        return fds_path_from_owned(out, fds_get_user_cache_dir());
    }
    bool fds_path_temp_dir(FdsPath *out)
    {
        if (!out)
            return false;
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
    FDS_PATH_WRAP(time_t, fds_path_mtime, (time_t)-1, fds_get_file_mtime(s))
    FDS_PATH_WRAP(usize, fds_path_file_size, (usize)-1, fds_get_file_size(s))

    s32 fds_path_stat(const FdsPath *p, FdsFileInfo *out_info)
    {
        char *s = fds_path_format(p, FDS_PATH_NATIVE);
        if (!s)
            return 1;
        s32 result = fds_file_stat(s, out_info);
        FDS_FREE(s);
        return result;
    }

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


    //=======================================================
    //          Custom & Extended Formatter Implementation
    //=======================================================

    typedef struct
    {
        char *name;
        FdsFmtFn fn;
        void *user_data;
    } FdsFmtRegistryEntry;

    static FdsMutex fds_fmt_registry_mutex = FDS_MUTEX_INIT;
    static FdsFmtRegistryEntry *fds_fmt_registry = NULL;
    static usize fds_fmt_registry_count = 0;
    static usize fds_fmt_registry_cap = 0;

    bool fds_fmt_register(const char *name, FdsFmtFn fn, void *user_data)
    {
        if (!name || !name[0] || !fn)
            return false;

        for (const char *p = name; *p; ++p)
        {
            unsigned char c = (unsigned char)*p;
            if (c == '{' || c == '}' || c == ':' || c == '%' || c <= ' ')
                return false;
        }

        FDS_LOCK_SCOPE(&fds_fmt_registry_mutex);
        for (usize i = 0; i < fds_fmt_registry_count; ++i)
        {
            if (strcmp(fds_fmt_registry[i].name, name) == 0)
            {
                fds_fmt_registry[i].fn = fn;
                fds_fmt_registry[i].user_data = user_data;
                return true;
            }
        }

        if (fds_fmt_registry_count == fds_fmt_registry_cap)
        {
            usize new_cap = fds_fmt_registry_cap ? fds_fmt_registry_cap * 2 : 16;
            if (new_cap < fds_fmt_registry_cap ||
                new_cap > SIZE_MAX / sizeof(FdsFmtRegistryEntry))
                return false;

            FdsFmtRegistryEntry *new_arr = (FdsFmtRegistryEntry *)FDS_REALLOC(
                fds_fmt_registry, new_cap * sizeof(FdsFmtRegistryEntry));
            if (!new_arr)
                return false;
            fds_fmt_registry = new_arr;
            fds_fmt_registry_cap = new_cap;
        }

        usize len = strlen(name);
        if (len == SIZE_MAX)
            return false;
        char *copy = (char *)FDS_MALLOC(len + 1);
        if (!copy)
            return false;
        memcpy(copy, name, len + 1);

        fds_fmt_registry[fds_fmt_registry_count].name = copy;
        fds_fmt_registry[fds_fmt_registry_count].fn = fn;
        fds_fmt_registry[fds_fmt_registry_count].user_data = user_data;
        fds_fmt_registry_count++;
        return true;
    }

    bool fds_fmt_unregister(const char *name)
    {
        if (!name || !name[0])
            return false;

        FDS_LOCK_SCOPE(&fds_fmt_registry_mutex);
        for (usize i = 0; i < fds_fmt_registry_count; ++i)
        {
            if (strcmp(fds_fmt_registry[i].name, name) == 0)
            {
                FDS_FREE(fds_fmt_registry[i].name);
                fds_fmt_registry[i] = fds_fmt_registry[fds_fmt_registry_count - 1];
                fds_fmt_registry_count--;
                return true;
            }
        }
        return false;
    }

    void fds_fmt_clear_custom(void)
    {
        FDS_LOCK_SCOPE(&fds_fmt_registry_mutex);
        for (usize i = 0; i < fds_fmt_registry_count; ++i)
            FDS_FREE(fds_fmt_registry[i].name);
        FDS_FREE(fds_fmt_registry);
        fds_fmt_registry = NULL;
        fds_fmt_registry_count = 0;
        fds_fmt_registry_cap = 0;
    }

    static bool fds_fmt_lookup_custom(SV name, FdsFmtFn *out_fn,
                                      void **out_user_data)
    {
        if (name.count == 0 || !name.data)
            return false;

        FDS_LOCK_SCOPE(&fds_fmt_registry_mutex);
        for (usize i = 0; i < fds_fmt_registry_count; ++i)
        {
            if (sv_eq_cstr(name, fds_fmt_registry[i].name))
            {
                *out_fn = fds_fmt_registry[i].fn;
                *out_user_data = fds_fmt_registry[i].user_data;
                return true;
            }
        }
        return false;
    }

    static void fds_fmt_emit_aligned(SB *out, const char *str, usize len,
                                     const FdsFmtSpec *spec)
    {
        if (!out || (len > 0 && !str))
            return;

        s32 width = spec ? spec->width : -1;
        usize total = len;
        if (width > 0 && (usize)width > total)
            total = (usize)width;
        usize pad = total - len;
        char fill = (spec && spec->fill) ? spec->fill : ' ';
        char align = (spec && spec->align) ? spec->align : '>';

        /* Preserve views into the same SB if growing it reallocates storage. */
        usize source_offset = 0;
        bool source_is_internal = sb_source_offset(out, str, len, &source_offset);
        if (!sb_grow(out, total))
            return;

        char *dst = out->items + out->count;
        const char *src = source_is_internal ? out->items + source_offset : str;

        if (align == '<')
        {
            if (len) memmove(dst, src, len);
            if (pad) memset(dst + len, (unsigned char)fill, pad);
        }
        else if (align == '^')
        {
            usize left = pad / 2;
            usize right = pad - left;
            if (len) memmove(dst + left, src, len);
            if (left) memset(dst, (unsigned char)fill, left);
            if (right) memset(dst + left + len, (unsigned char)fill, right);
        }
        else
        {
            if (len) memmove(dst + pad, src, len);
            if (pad) memset(dst, (unsigned char)fill, pad);
        }

        out->count += total;
        out->items[out->count] = '\0';
    }

    static void fds_fmt_invoke_custom(SB *out, FdsFmtFn fn, void *user_data,
                                      const void *arg, const FdsFmtSpec *spec)
    {
        if (!fn || !out)
            return;
        if (spec && spec->width > 0)
        {
            char storage[256];
            SB tmp;
            sb_init_external_storage(&tmp, storage, sizeof(storage));
            FdsFmtSpec inner = *spec;
            inner.width = -1;
            inner.align = 0;
            inner.fill = ' ';
            inner.zero_pad = false;
            fn(&tmp, arg, &inner, user_data);
            fds_fmt_emit_aligned(out, tmp.items ? tmp.items : "", tmp.count, spec);
            sb_free(&tmp);
        }
        else
            fn(out, arg, spec, user_data);
    }

    static void fds_fmt_format_uint_impl(SB *out, u64 val, bool is_negative,
                                         bool signed_conversion, u32 base,
                                         bool upper, const FdsFmtSpec *spec)
    {
        char digits[68];
        usize dlen = 0;
        const char *alphabet = upper ? "0123456789ABCDEF" : "0123456789abcdef";

        if (val == 0)
        {
            if (!(spec && spec->precision == 0))
                digits[dlen++] = '0';
        }
        else
        {
            u64 v = val;
            if (base == 2)
            {
                while (v)
                {
                    digits[dlen++] = alphabet[v & 1u];
                    v >>= 1;
                }
            }
            else if (base == 8)
            {
                while (v)
                {
                    digits[dlen++] = alphabet[v & 7u];
                    v >>= 3;
                }
            }
            else if (base == 16)
            {
                while (v)
                {
                    digits[dlen++] = alphabet[v & 15u];
                    v >>= 4;
                }
            }
            else if (base == 10)
            {
                static const char pairs[] =
                    "0001020304050607080910111213141516171819"
                    "2021222324252627282930313233343536373839"
                    "4041424344454647484950515253545556575859"
                    "6061626364656667686970717273747576777879"
                    "8081828384858687888990919293949596979899";
                while (v >= 100)
                {
                    u32 pair = (u32)(v % 100u) * 2u;
                    v /= 100u;
                    digits[dlen++] = pairs[pair + 1u];
                    digits[dlen++] = pairs[pair];
                }
                if (v >= 10)
                {
                    u32 pair = (u32)v * 2u;
                    digits[dlen++] = pairs[pair + 1u];
                    digits[dlen++] = pairs[pair];
                }
                else
                    digits[dlen++] = (char)('0' + v);
            }
            else
            {
                while (v > 0)
                {
                    digits[dlen++] = alphabet[v % base];
                    v /= base;
                }
            }
        }

        /* Reverse digits in place */
        for (usize i = 0; i < dlen / 2; ++i)
        {
            char t = digits[i];
            digits[i] = digits[dlen - 1 - i];
            digits[dlen - 1 - i] = t;
        }

        char prefix[4] = {0};
        usize plen = 0;
        if (is_negative)
            prefix[plen++] = '-';
        else if (signed_conversion && spec && spec->sign == '+')
            prefix[plen++] = '+';
        else if (signed_conversion && spec && spec->sign == ' ')
            prefix[plen++] = ' ';

        if (spec && spec->alt)
        {
            if (base == 16 && val != 0)
            {
                prefix[plen++] = '0';
                prefix[plen++] = upper ? 'X' : 'x';
            }
            else if (base == 2 && val != 0)
            {
                prefix[plen++] = '0';
                prefix[plen++] = upper ? 'B' : 'b';
            }
            else if (base == 8)
            {
                if (!(dlen > 0 && digits[0] == '0'))
                    prefix[plen++] = '0';
            }
        }

        usize zero_prec = 0;
        if (spec && spec->precision > 0 && (usize)spec->precision > dlen)
        {
            if (base == 8 && plen > 0 && prefix[plen - 1] == '0')
                plen--;
            zero_prec = (usize)spec->precision - dlen;
        }

        usize core_len = plen + zero_prec + dlen;
        s32 width = spec ? spec->width : -1;
        usize pad = (width > 0 && (usize)width > core_len)
                        ? ((usize)width - core_len)
                        : 0;

        char align = (spec && spec->align) ? spec->align : '>';
        char fill = (spec && spec->fill) ? spec->fill : ' ';
        bool zero_pad = spec && spec->zero_pad && spec->precision < 0 &&
                        align == '>' && fill == ' ';

        /* Reserve once and write the complete field directly into SB storage. */
        usize total = core_len + pad;
        if (!sb_grow(out, total))
            return;

        char *dst = out->items + out->count;
        usize pos = 0;
        if (zero_pad)
        {
            if (plen) memcpy(dst + pos, prefix, plen);
            pos += plen;
            if (pad + zero_prec)
                memset(dst + pos, '0', pad + zero_prec);
            pos += pad + zero_prec;
            if (dlen) memcpy(dst + pos, digits, dlen);
            pos += dlen;
        }
        else if (align == '<')
        {
            if (plen) memcpy(dst + pos, prefix, plen);
            pos += plen;
            if (zero_prec) memset(dst + pos, '0', zero_prec);
            pos += zero_prec;
            if (dlen) memcpy(dst + pos, digits, dlen);
            pos += dlen;
            if (pad) memset(dst + pos, (unsigned char)fill, pad);
            pos += pad;
        }
        else if (align == '^')
        {
            usize left = pad / 2;
            usize right = pad - left;
            if (left) memset(dst + pos, (unsigned char)fill, left);
            pos += left;
            if (plen) memcpy(dst + pos, prefix, plen);
            pos += plen;
            if (zero_prec) memset(dst + pos, '0', zero_prec);
            pos += zero_prec;
            if (dlen) memcpy(dst + pos, digits, dlen);
            pos += dlen;
            if (right) memset(dst + pos, (unsigned char)fill, right);
            pos += right;
        }
        else
        {
            if (pad) memset(dst + pos, (unsigned char)fill, pad);
            pos += pad;
            if (plen) memcpy(dst + pos, prefix, plen);
            pos += plen;
            if (zero_prec) memset(dst + pos, '0', zero_prec);
            pos += zero_prec;
            if (dlen) memcpy(dst + pos, digits, dlen);
            pos += dlen;
        }

        out->count += pos;
        out->items[out->count] = '\0';
    }

    static void fds_fmt_format_uint(SB *out, u64 val, bool is_negative,
                                    u32 base, bool upper,
                                    const FdsFmtSpec *spec)
    {
        fds_fmt_format_uint_impl(out, val, is_negative, false, base, upper, spec);
    }

    static void fds_fmt_format_s64(SB *out, s64 val, const FdsFmtSpec *spec)
    {
        bool neg = val < 0;
        u64 mag = neg ? ((u64)(-(val + 1)) + 1ULL) : (u64)val;
        fds_fmt_format_uint_impl(out, mag, neg, true, 10, false, spec);
    }

    static void fds_fmt_format_cstr(SB *out, const char *s,
                                    const FdsFmtSpec *spec)
    {
        if (!s)
            s = "(null)";
        usize len = strlen(s);
        if (spec && spec->precision >= 0 && (usize)spec->precision < len)
            len = (usize)spec->precision;
        fds_fmt_emit_aligned(out, s, len, spec);
    }

    static void fds_fmt_format_sv(SB *out, SV sv, const FdsFmtSpec *spec)
    {
        const char *s = sv.data ? sv.data : "";
        usize len = sv.count;
        if (spec && spec->precision >= 0 && (usize)spec->precision < len)
            len = (usize)spec->precision;
        fds_fmt_emit_aligned(out, s, len, spec);
    }

    static void fds_fmt_format_char(SB *out, char c, const FdsFmtSpec *spec)
    {
        fds_fmt_emit_aligned(out, &c, 1, spec);
    }

    static void fds_fmt_format_bool(SB *out, bool b, const FdsFmtSpec *spec)
    {
        if (spec && spec->alt)
        {
            fds_fmt_format_cstr(out, b ? "1" : "0", spec);
            return;
        }
        bool upper = (spec && (spec->conv == 'X' ||
                               sv_eq_cstr(spec->opts, "upper")));
        const char *str = upper ? (b ? "TRUE" : "FALSE") : (b ? "true" : "false");
        fds_fmt_format_cstr(out, str, spec);
    }

    static void fds_fmt_format_time(SB *out, const FdsTime *t,
                                    const FdsFmtSpec *spec)
    {
        if (!t || !fds_time_is_valid(t))
        {
            fds_fmt_format_cstr(out, "(invalid time)", spec);
            return;
        }
        char buf[FDS_TIME_BUF_SIZE];
        int n = -1;
        if (spec && sv_eq_cstr(spec->opts, "date"))
            n = fds_time_format_date(buf, sizeof(buf), t);
        else if (spec && sv_eq_cstr(spec->opts, "iso"))
            n = fds_time_format_iso(buf, sizeof(buf), t, 0);
        else
            n = fds_time_format(buf, sizeof(buf), t);

        if (n > 0)
            fds_fmt_emit_aligned(out, buf, (usize)n, spec);
        else
            fds_fmt_format_cstr(out, "(invalid time)", spec);
    }

    static void fds_fmt_format_path(SB *out, const FdsPath *path,
                                    const FdsFmtSpec *spec)
    {
        if (!path)
        {
            fds_fmt_format_cstr(out, "(null path)", spec);
            return;
        }
        FdsPathStyle style = FDS_PATH_NATIVE;
        if (spec && sv_eq_cstr(spec->opts, "posix"))
            style = FDS_PATH_POSIX;
        else if (spec && sv_eq_cstr(spec->opts, "windows"))
            style = FDS_PATH_WINDOWS;

        char *text = fds_path_format(path, style);
        if (!text)
        {
            fds_fmt_format_cstr(out, "(invalid path)", spec);
            return;
        }
        fds_fmt_format_cstr(out, text, spec);
        FDS_FREE(text);
    }

#ifndef DBL_DECIMAL_DIG
#define DBL_DECIMAL_DIG 17
#endif
#ifndef LDBL_DECIMAL_DIG
#define LDBL_DECIMAL_DIG DECIMAL_DIG
#endif
#ifndef DECIMAL_DIG
#define DECIMAL_DIG 21
#endif
#define FDS_FMT_FLOAT_DIGITS (DECIMAL_DIG + 2)

    static void fds_fmt_append_repeat(SB *out, char ch, usize count)
    {
        if (!out || count == 0 || !sb_grow(out, count))
            return;
        memset(out->items + out->count, (unsigned char)ch, count);
        out->count += count;
        out->items[out->count] = '\0';
    }

    static usize fds_fmt_u32_digits(u32 value, char *dst, u32 min_digits)
    {
        char rev[16];
        usize n = 0;
        do
        {
            rev[n++] = (char)('0' + value % 10u);
            value /= 10u;
        } while (value && n < sizeof(rev));
        while (n < min_digits && n < sizeof(rev))
            rev[n++] = '0';
        for (usize i = 0; i < n; ++i)
            dst[i] = rev[n - 1 - i];
        return n;
    }

    static void fds_fmt_append_exponent(SB *out, char marker, int exponent,
                                        u32 min_digits)
    {
        char tmp[20];
        usize n = 0;
        tmp[n++] = marker;
        u32 magnitude;
        if (exponent < 0)
        {
            tmp[n++] = '-';
            magnitude = (u32)(-(s64)exponent);
        }
        else
        {
            tmp[n++] = '+';
            magnitude = (u32)exponent;
        }
        n += fds_fmt_u32_digits(magnitude, tmp + n, min_digits);
        if (!sb_grow(out, n))
            return;
        memcpy(out->items + out->count, tmp, n);
        out->count += n;
        out->items[out->count] = '\0';
    }

    static void fds_fmt_normalize10(long double value, long double *mantissa,
                                    int *exponent)
    {
        int e = 0;
        while (value >= 1.0e256L) { value /= 1.0e256L; e += 256; }
        while (value > 0.0L && value < 1.0e-256L) { value *= 1.0e256L; e -= 256; }
        while (value >= 1.0e64L) { value /= 1.0e64L; e += 64; }
        while (value > 0.0L && value < 1.0e-64L) { value *= 1.0e64L; e -= 64; }
        while (value >= 1.0e16L) { value /= 1.0e16L; e += 16; }
        while (value > 0.0L && value < 1.0e-16L) { value *= 1.0e16L; e -= 16; }
        while (value >= 10.0L) { value *= 0.1L; ++e; }
        while (value > 0.0L && value < 1.0L) { value *= 10.0L; --e; }
        if (value >= 10.0L) { value *= 0.1L; ++e; }
        *mantissa = value;
        *exponent = e;
    }

    static void fds_fmt_decimal_digits(long double mantissa, usize count,
                                       unsigned char *digits)
    {
        for (usize i = 0; i < count; ++i)
        {
            unsigned d = (unsigned)mantissa;
            if (d > 9u) d = 9u;
            digits[i] = (unsigned char)d;
            mantissa = (mantissa - (long double)d) * 10.0L;
            if (mantissa < 0.0L) mantissa = 0.0L;
        }
    }

    static void fds_fmt_round_decimal(unsigned char *digits, usize count,
                                      unsigned guard, int *exponent)
    {
        if (guard < 5u || count == 0)
            return;
        for (usize i = count; i > 0; --i)
        {
            if (digits[i - 1] < 9u)
            {
                ++digits[i - 1];
                for (usize j = i; j < count; ++j)
                    digits[j] = 0;
                return;
            }
            digits[i - 1] = 0;
        }
        digits[0] = 1;
        ++(*exponent);
    }

    static void fds_fmt_prepare_decimal(long double mantissa, int *exponent,
                                        int requested, int max_digits,
                                        unsigned char *digits, usize *used)
    {
        if (requested <= 0)
        {
            *used = 0;
            return;
        }
        *used = (usize)(requested < max_digits ? requested : max_digits);
        if (mantissa == 0.0L)
        {
            memset(digits, 0, *used);
            return;
        }
        if (requested <= max_digits)
        {
            fds_fmt_decimal_digits(mantissa, *used + 1, digits);
            fds_fmt_round_decimal(digits, *used, digits[*used], exponent);
        }
        else
        {
            fds_fmt_decimal_digits(mantissa, *used, digits);
        }
    }

    static void fds_fmt_append_fixed_body(SB *out,
                                          const unsigned char *digits,
                                          usize used, int exponent,
                                          int precision, bool alt)
    {
        usize integer_count = exponent >= 0 ? (usize)exponent + 1u : 1u;
        usize dot_count = (precision > 0 || alt) ? 1u : 0u;
        usize frac_count = precision > 0 ? (usize)precision : 0u;
        usize total;
        if (!safe_add(integer_count, dot_count, &total) ||
            !safe_add(total, frac_count, &total) || !sb_grow(out, total))
            return;

        char *dst = out->items + out->count;
        usize pos = 0;
        if (exponent < 0)
            dst[pos++] = '0';
        else
        {
            usize copy = integer_count < used ? integer_count : used;
            for (usize i = 0; i < copy; ++i)
                dst[pos++] = (char)('0' + digits[i]);
            if (integer_count > copy)
            {
                memset(dst + pos, '0', integer_count - copy);
                pos += integer_count - copy;
            }
        }
        if (dot_count)
            dst[pos++] = '.';
        if (frac_count)
        {
            int source_index = exponent + 1;
            usize leading_zeroes = source_index < 0 ? (usize)(-source_index) : 0u;
            if (leading_zeroes > frac_count) leading_zeroes = frac_count;
            if (leading_zeroes)
            {
                memset(dst + pos, '0', leading_zeroes);
                pos += leading_zeroes;
            }
            usize available = frac_count - leading_zeroes;
            usize first_source = source_index > 0 ? (usize)source_index : 0u;
            usize source_available = first_source < used ? used - first_source : 0u;
            usize copy = available < source_available ? available : source_available;
            for (usize i = 0; i < copy; ++i)
                dst[pos++] = (char)('0' + digits[first_source + i]);
            if (available > copy)
            {
                memset(dst + pos, '0', available - copy);
                pos += available - copy;
            }
        }
        out->count += pos;
        out->items[out->count] = '\0';
    }

    static void fds_fmt_append_scientific_body(SB *out,
                                               const unsigned char *digits,
                                               usize used, int precision,
                                               int exponent, bool alt,
                                               char conv)
    {
        usize frac_count = precision > 0 ? (usize)precision : 0u;
        usize dot_count = (precision > 0 || alt) ? 1u : 0u;
        usize total;
        if (!safe_add(1u, dot_count, &total) ||
            !safe_add(total, frac_count, &total) || !sb_grow(out, total))
            return;
        char *dst = out->items + out->count;
        usize pos = 0;
        dst[pos++] = used ? (char)('0' + digits[0]) : '0';
        if (dot_count) dst[pos++] = '.';
        usize source = used > 1 ? used - 1 : 0;
        usize copy = frac_count < source ? frac_count : source;
        for (usize i = 0; i < copy; ++i)
            dst[pos++] = (char)('0' + digits[i + 1]);
        if (frac_count > copy)
        {
            memset(dst + pos, '0', frac_count - copy);
            pos += frac_count - copy;
        }
        out->count += pos;
        out->items[out->count] = '\0';
        fds_fmt_append_exponent(out, (conv == 'E' || conv == 'G') ? 'E' : 'e',
                                exponent, 2);
    }

    static void fds_fmt_trim_fraction(SB *out)
    {
        if (!out || !out->items) return;
        usize exp_pos = out->count;
        usize dot_pos = SIZE_MAX;
        for (usize i = 0; i < out->count; ++i)
        {
            if (out->items[i] == 'e' || out->items[i] == 'E')
            {
                exp_pos = i;
                break;
            }
            if (out->items[i] == '.') dot_pos = i;
        }
        if (dot_pos == SIZE_MAX) return;
        usize end = exp_pos;
        while (end > dot_pos + 1 && out->items[end - 1] == '0') --end;
        if (end == dot_pos + 1) end = dot_pos;
        if (end < exp_pos)
        {
            memmove(out->items + end, out->items + exp_pos, out->count - exp_pos);
            out->count -= exp_pos - end;
            out->items[out->count] = '\0';
        }
    }

    static char fds_fmt_float_sign(long double value, const FdsFmtSpec *spec)
    {
        if (signbit(value)) return '-';
        if (spec && spec->sign == '+') return '+';
        if (spec && spec->sign == ' ') return ' ';
        return 0;
    }

    static void fds_fmt_emit_float(SB *out, const SB *body, char sign,
                                   const FdsFmtSpec *spec)
    {
        usize body_len = body ? body->count : 0;
        usize core_len = body_len + (sign ? 1u : 0u);
        s32 width = spec ? spec->width : -1;
        usize pad = (width > 0 && (usize)width > core_len)
                        ? (usize)width - core_len : 0;
        char align = (spec && spec->align) ? spec->align : '>';
        char fill = (spec && spec->fill) ? spec->fill : ' ';
        bool zero_pad = spec && spec->zero_pad && align == '>' && fill == ' ';
        usize total = core_len + pad;
        if (!sb_grow(out, total)) return;
        char *dst = out->items + out->count;
        usize pos = 0;
        if (zero_pad)
        {
            if (sign) dst[pos++] = sign;
            if (pad) memset(dst + pos, '0', pad);
            pos += pad;
            if (body_len) memcpy(dst + pos, body->items, body_len);
            pos += body_len;
        }
        else if (align == '<')
        {
            if (sign) dst[pos++] = sign;
            if (body_len) memcpy(dst + pos, body->items, body_len);
            pos += body_len;
            if (pad) memset(dst + pos, (unsigned char)fill, pad);
            pos += pad;
        }
        else if (align == '^')
        {
            usize left = pad / 2u, right = pad - left;
            if (left) memset(dst + pos, (unsigned char)fill, left);
            pos += left;
            if (sign) dst[pos++] = sign;
            if (body_len) memcpy(dst + pos, body->items, body_len);
            pos += body_len;
            if (right) memset(dst + pos, (unsigned char)fill, right);
            pos += right;
        }
        else
        {
            if (pad) memset(dst + pos, (unsigned char)fill, pad);
            pos += pad;
            if (sign) dst[pos++] = sign;
            if (body_len) memcpy(dst + pos, body->items, body_len);
            pos += body_len;
        }
        out->count += pos;
        out->items[out->count] = '\0';
    }

    static void fds_fmt_format_hex_float(SB *body, long double value,
                                         char conv, const FdsFmtSpec *spec,
                                         int mantissa_bits)
    {
        bool upper = conv == 'A';
        bool explicit_precision = spec && spec->precision >= 0;
        int exact_digits = (mantissa_bits - 1 + 3) / 4;
        int precision = explicit_precision ? spec->precision : exact_digits;
        unsigned char digits[FDS_FMT_FLOAT_DIGITS + 2] = {0};
        usize used = (usize)(precision < exact_digits ? precision : exact_digits);
        int exponent = 0;
        unsigned first = 0;
        long double fraction = 0.0L;
        if (value != 0.0L)
        {
            /* Normalize without frexpl: this keeps the formatter independent of
             * libm while avoiding thousands of single-bit scaling iterations. */
            const long double two_to_512 = 0x1p512L;
            const long double two_to_minus_512 = 0x1p-512L;
            while (value >= two_to_512)
            {
                value *= two_to_minus_512;
                exponent += 512;
            }
            while (value < two_to_minus_512)
            {
                value *= two_to_512;
                exponent -= 512;
            }
            while (value >= 2.0L) { value *= 0.5L; ++exponent; }
            while (value < 1.0L) { value *= 2.0L; --exponent; }
            first = 1u;
            fraction = value - 1.0L;
        }
        for (usize i = 0; i < used; ++i)
        {
            fraction *= 16.0L;
            unsigned d = (unsigned)fraction;
            if (d > 15u) d = 15u;
            digits[i] = (unsigned char)d;
            fraction -= (long double)d;
        }
        if (explicit_precision && precision <= exact_digits)
        {
            fraction *= 16.0L;
            unsigned guard = (unsigned)fraction;
            if (guard >= 8u && precision > 0)
            {
                bool carry = true;
                for (usize j = used; j > 0 && carry; --j)
                {
                    if (digits[j - 1] < 15u) { ++digits[j - 1]; carry = false; }
                    else digits[j - 1] = 0;
                }
                if (carry) ++exponent;
            }
            else if (guard >= 8u && precision == 0)
                ++exponent;
        }
        if (!explicit_precision)
        {
            while (used > 0 && digits[used - 1] == 0u) --used;
            precision = (int)used;
        }
        sb_append(body, upper ? "0X" : "0x");
        sb_append_char(body, (char)((first < 10u) ? ('0' + first)
                                    : ((upper ? 'A' : 'a') + first - 10u)));
        if (precision > 0 || (spec && spec->alt)) sb_append_char(body, '.');
        const char *hex = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        for (usize i = 0; i < used; ++i)
            sb_append_char(body, hex[digits[i] & 15u]);
        if ((usize)precision > used)
            fds_fmt_append_repeat(body, '0', (usize)precision - used);
        fds_fmt_append_exponent(body, upper ? 'P' : 'p', exponent, 1);
    }

    static void fds_fmt_format_float(SB *out, long double value, char conv,
                                     const FdsFmtSpec *spec, int mantissa_bits,
                                     int max_digits)
    {
        FdsFmtSpec local = spec ? *spec : (FdsFmtSpec){0};
        bool upper = conv == 'F' || conv == 'E' || conv == 'G' || conv == 'A';
        bool negative = signbit(value) != 0;
        char sign = fds_fmt_float_sign(value, spec);
        char body_storage[256];
        SB body;
        sb_init_external_storage(&body, body_storage, sizeof(body_storage));

        if (isnan(value))
            sb_append(&body, upper ? "NAN" : "nan");
        else if (isinf(value))
            sb_append(&body, upper ? "INF" : "inf");
        else
        {
            long double magnitude = negative ? -value : value;
            if (conv == 'a' || conv == 'A')
                fds_fmt_format_hex_float(&body, magnitude, conv, &local, mantissa_bits);
            else
            {
                int precision = local.precision >= 0 ? local.precision : 6;
                if (conv == 'g' || conv == 'G')
                    if (precision == 0) precision = 1;

                /* Fast common %.0f..%.6f path; scaled magnitude stays below 2^53. */
                if ((conv == 'f' || conv == 'F') && precision <= 6 &&
                    magnitude <= 1000000000.0L)
                {
                    static const u64 scales[] = {1ULL, 10ULL, 100ULL, 1000ULL,
                                                  10000ULL, 100000ULL, 1000000ULL};
                    u64 scale = scales[precision];
                    u64 rounded = (u64)(magnitude * (long double)scale + 0.5L);
                    u64 integer_part = rounded / scale;
                    u32 fraction_part = (u32)(rounded % scale);
                    fds_fmt_format_uint(&body, integer_part, false, 10, false, NULL);
                    if (precision > 0 || local.alt) sb_append_char(&body, '.');
                    if (precision > 0)
                    {
                        char frac[16];
                        usize n = fds_fmt_u32_digits(fraction_part, frac, (u32)precision);
                        sb_append_n(&body, frac, n);
                    }
                }
                else
                {
                    long double mantissa = 0.0L;
                    int exponent = 0;
                    if (magnitude != 0.0L)
                        fds_fmt_normalize10(magnitude, &mantissa, &exponent);
                    unsigned char digits[FDS_FMT_FLOAT_DIGITS + 2] = {0};
                    usize used = 0;
                    bool general = conv == 'g' || conv == 'G';
                    bool scientific = conv == 'e' || conv == 'E';
                    int requested = general ? precision
                                   : scientific ? precision + 1
                                                : exponent + 1 + precision;
                    if (!general && !scientific && requested <= 0 && magnitude != 0.0L)
                    {
                        if (requested == 0)
                        {
                            unsigned char first_digit = 0;
                            fds_fmt_decimal_digits(mantissa, 1, &first_digit);
                            if (first_digit >= 5u)
                            {
                                digits[0] = 1;
                                used = 1;
                                exponent = -precision;
                            }
                            else
                                exponent = 0;
                        }
                        else
                            exponent = 0;
                    }
                    else
                        fds_fmt_prepare_decimal(mantissa, &exponent, requested,
                                                max_digits, digits, &used);

                    if (general)
                    {
                        scientific = exponent < -4 || exponent >= precision;
                        if (scientific)
                        {
                            fds_fmt_append_scientific_body(&body, digits, used,
                                precision - 1, exponent, local.alt, conv);
                            if (!local.alt) fds_fmt_trim_fraction(&body);
                        }
                        else
                        {
                            int frac = precision - (exponent + 1);
                            if (frac < 0) frac = 0;
                            fds_fmt_append_fixed_body(&body, digits, used, exponent,
                                                      frac, local.alt);
                            if (!local.alt) fds_fmt_trim_fraction(&body);
                        }
                    }
                    else if (scientific)
                        fds_fmt_append_scientific_body(&body, digits, used,
                                                       precision, exponent,
                                                       local.alt, conv);
                    else
                        fds_fmt_append_fixed_body(&body, digits, used, exponent,
                                                  precision, local.alt);
                }
            }
        }
        fds_fmt_emit_float(out, &body, sign, spec);
        /* body may have grown from the inline buffer; it is always heap-owned if grown. */
        sb_free(&body);
    }

    static void fds_fmt_format_f64(SB *out, f64 val, char conv,
                                    const FdsFmtSpec *spec)
    {
        fds_fmt_format_float(out, (long double)val, conv, spec,
                             DBL_MANT_DIG, DBL_DECIMAL_DIG);
    }

    static void fds_fmt_format_ld(SB *out, long double val, char conv,
                                   const FdsFmtSpec *spec)
    {
        fds_fmt_format_float(out, val, conv, spec,
                             LDBL_MANT_DIG, LDBL_DECIMAL_DIG);
    }

    static void fds_fmt_format_ptr(SB *out, const void *ptr,
                                   const FdsFmtSpec *spec)
    {
        uintptr_t value = (uintptr_t)ptr;
        char digits[sizeof(uintptr_t) * 2u];
        char buffer[2u + sizeof(uintptr_t) * 2u];
        usize n = 0;
        const char *hex = "0123456789abcdef";
        do
        {
            digits[n++] = hex[value & 0x0fu];
            value >>= 4;
        } while (value && n < sizeof(digits));
        usize len = 0;
        buffer[len++] = '0';
        buffer[len++] = 'x';
        while (n) buffer[len++] = digits[--n];

        if (spec && spec->zero_pad && spec->align != '<' && spec->align != '^' &&
            (!spec->fill || spec->fill == ' ') && spec->width > 0 &&
            (usize)spec->width > len)
        {
            usize pad = (usize)spec->width - len;
            if (!sb_grow(out, (usize)spec->width)) return;
            char *dst = out->items + out->count;
            dst[0] = '0'; dst[1] = 'x';
            memset(dst + 2, '0', pad);
            memcpy(dst + 2 + pad, buffer + 2, len - 2);
            out->count += (usize)spec->width;
            out->items[out->count] = '\0';
        }
        else
            fds_fmt_emit_aligned(out, buffer, len, spec);
    }

    static void fds_fmt_format_wchar(SB *out, wint_t wc,
                                     const FdsFmtSpec *spec)
    {
        char bytes[MB_LEN_MAX];
        mbstate_t state = {0};
        size_t n = (wc == WEOF) ? (size_t)-1 : wcrtomb(bytes, (wchar_t)wc, &state);
        if (n == (size_t)-1)
        {
            const char replacement = '?';
            fds_fmt_emit_aligned(out, &replacement, 1, spec);
            return;
        }
        fds_fmt_emit_aligned(out, bytes, (usize)n, spec);
    }

    static void fds_fmt_format_wstr(SB *out, const wchar_t *ws,
                                    const FdsFmtSpec *spec)
    {
        if (!ws)
        {
            fds_fmt_format_cstr(out, "(null)", spec);
            return;
        }
        char local_buf[256];
        SB tmp;
        sb_init_external_storage(&tmp, local_buf, sizeof(local_buf));
        mbstate_t state = {0};
        usize limit = (spec && spec->precision >= 0) ? (usize)spec->precision : SIZE_MAX;
        for (const wchar_t *p = ws; *p; ++p)
        {
            char bytes[MB_LEN_MAX];
            size_t n = wcrtomb(bytes, *p, &state);
            if (n == (size_t)-1)
            {
                const char replacement = '?';
                if (tmp.count >= limit) break;
                sb_append_char(&tmp, replacement);
                memset(&state, 0, sizeof(state));
                continue;
            }
            if ((usize)n > limit - tmp.count) break;
            sb_append_n(&tmp, bytes, (usize)n);
        }
        fds_fmt_emit_aligned(out, tmp.items, tmp.count, spec);
        sb_free(&tmp);
    }

    static bool fds_fmt_is_ident_start(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    }

    static bool fds_fmt_is_ident_char(char c)
    {
        return fds_fmt_is_ident_start(c) || (c >= '0' && c <= '9');
    }

    static void fds_fmt_parse_opts(SV opts, FdsFmtSpec *spec, va_list *ap_opt)
    {
        spec->align = 0;
        spec->fill = ' ';
        spec->sign = 0;
        spec->alt = false;
        spec->zero_pad = false;
        spec->width = -1;
        spec->precision = -1;
        spec->conv = 0;
        spec->opts = opts;

        if (opts.count == 0 || !opts.data)
            return;

        const char *p = opts.data;
        const char *end = opts.data + opts.count;

        if (p + 1 < end && (p[1] == '<' || p[1] == '>' || p[1] == '^'))
        {
            spec->fill = p[0];
            spec->align = p[1];
            p += 2;
        }
        else if (p < end && (p[0] == '<' || p[0] == '>' || p[0] == '^'))
        {
            spec->align = p[0];
            p += 1;
        }

        if (p < end && (*p == '+' || *p == '-' || *p == ' '))
        {
            if (*p != '-')
                spec->sign = *p;
            p++;
        }

        if (p < end && *p == '#')
        {
            spec->alt = true;
            p++;
        }

        if (p < end && *p == '0')
        {
            spec->zero_pad = true;
            p++;
        }

        if (p < end && *p == '*' && ap_opt)
        {
            int w = va_arg(*ap_opt, int);
            if (w < 0)
            {
                spec->align = '<';
                /* -INT_MIN is not representable as int. */
                w = (w == INT_MIN) ? INT_MAX : -w;
            }
            spec->width = w;
            p++;
        }
        else if (p < end && *p >= '0' && *p <= '9')
        {
            s32 w = 0;
            while (p < end && *p >= '0' && *p <= '9')
            {
                if (w < 1000000)
                    w = w * 10 + (*p - '0');
                p++;
            }
            spec->width = w;
        }

        if (p < end && *p == '.')
        {
            p++;
            if (p < end && *p == '*' && ap_opt)
            {
                int pr = va_arg(*ap_opt, int);
                spec->precision = pr >= 0 ? pr : -1;
                p++;
            }
            else
            {
                s32 pr = 0;
                while (p < end && *p >= '0' && *p <= '9')
                {
                    if (pr < 1000000)
                        pr = pr * 10 + (*p - '0');
                    p++;
                }
                spec->precision = pr;
            }
        }

        if (p < end && isalpha((unsigned char)*p))
        {
            spec->conv = *p;
        }
    }

    typedef enum
    {
        FDS_FMT_LEN_NONE = 0,
        FDS_FMT_LEN_HH,
        FDS_FMT_LEN_H,
        FDS_FMT_LEN_L,
        FDS_FMT_LEN_LL,
        FDS_FMT_LEN_J,
        FDS_FMT_LEN_Z,
        FDS_FMT_LEN_T,
        FDS_FMT_LEN_CAP_L
    } FdsFmtLenMod;

    static s64 fds_fmt_va_signed(va_list *ap, FdsFmtLenMod lm)
    {
        switch (lm)
        {
        case FDS_FMT_LEN_HH: return (signed char)va_arg(*ap, int);
        case FDS_FMT_LEN_H: return (short)va_arg(*ap, int);
        case FDS_FMT_LEN_L: return (s64)va_arg(*ap, long);
        case FDS_FMT_LEN_LL: return (s64)va_arg(*ap, long long);
        case FDS_FMT_LEN_J: return (s64)va_arg(*ap, intmax_t);
        case FDS_FMT_LEN_Z: return (s64)va_arg(*ap, isize);
        case FDS_FMT_LEN_T: return (s64)va_arg(*ap, ptrdiff_t);
        default: return (s64)va_arg(*ap, int);
        }
    }

    static u64 fds_fmt_va_unsigned(va_list *ap, FdsFmtLenMod lm)
    {
        switch (lm)
        {
        case FDS_FMT_LEN_HH:
#if UCHAR_MAX <= INT_MAX
            return (unsigned char)va_arg(*ap, int);
#else
            return (unsigned char)va_arg(*ap, unsigned int);
#endif
        case FDS_FMT_LEN_H:
#if USHRT_MAX <= INT_MAX
            return (unsigned short)va_arg(*ap, int);
#else
            return (unsigned short)va_arg(*ap, unsigned int);
#endif
        case FDS_FMT_LEN_L: return (u64)va_arg(*ap, unsigned long);
        case FDS_FMT_LEN_LL: return (u64)va_arg(*ap, unsigned long long);
        case FDS_FMT_LEN_J: return (u64)va_arg(*ap, uintmax_t);
        case FDS_FMT_LEN_Z: return (u64)va_arg(*ap, usize);
        case FDS_FMT_LEN_T: return (u64)(usize)va_arg(*ap, ptrdiff_t);
        default: return (u64)va_arg(*ap, unsigned int);
        }
    }

    static bool fds_fmt_dispatch_named_va(SB *out, SV name, SV opts, va_list *ap)
    {
        FdsFmtSpec spec = zero;
        fds_fmt_parse_opts(opts, &spec, ap);

        if (sv_eq_cstr(name, "d") || sv_eq_cstr(name, "i") ||
            sv_eq_cstr(name, "i32") || sv_eq_cstr(name, "i16") ||
            sv_eq_cstr(name, "i8"))
        {
            s64 v = (s64)va_arg(*ap, int);
            char c = spec.conv;
            if (c == 'x' || c == 'X')
                fds_fmt_format_uint(out, (u64)(u32)v, false, 16, c == 'X', &spec);
            else if (c == 'o')
                fds_fmt_format_uint(out, (u64)(u32)v, false, 8, false, &spec);
            else if (c == 'b' || c == 'B')
                fds_fmt_format_uint(out, (u64)(u32)v, false, 2, c == 'B', &spec);
            else
                fds_fmt_format_s64(out, v, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "ld"))
        {
            fds_fmt_format_s64(out, (s64)va_arg(*ap, long), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "lld") || sv_eq_cstr(name, "i64"))
        {
            fds_fmt_format_s64(out, (s64)va_arg(*ap, long long), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "zd") || sv_eq_cstr(name, "isize"))
        {
            fds_fmt_format_s64(out, (s64)va_arg(*ap, isize), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "td"))
        {
            fds_fmt_format_s64(out, (s64)va_arg(*ap, ptrdiff_t), &spec);
            return true;
        }

        if (sv_eq_cstr(name, "u") || sv_eq_cstr(name, "u32") ||
            sv_eq_cstr(name, "u16") || sv_eq_cstr(name, "u8"))
        {
            u64 v = (u64)va_arg(*ap, unsigned int);
            char c = spec.conv;
            u32 base = (c == 'x' || c == 'X') ? 16 : (c == 'o' ? 8 : ((c == 'b' || c == 'B') ? 2 : 10));
            fds_fmt_format_uint(out, v, false, base, c == 'X' || c == 'B', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "lu"))
        {
            u64 v = (u64)va_arg(*ap, unsigned long);
            char c = spec.conv;
            u32 base = (c == 'x' || c == 'X') ? 16 : (c == 'o' ? 8 : ((c == 'b' || c == 'B') ? 2 : 10));
            fds_fmt_format_uint(out, v, false, base, c == 'X' || c == 'B', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "llu") || sv_eq_cstr(name, "u64"))
        {
            u64 v = (u64)va_arg(*ap, unsigned long long);
            char c = spec.conv;
            u32 base = (c == 'x' || c == 'X') ? 16 : (c == 'o' ? 8 : ((c == 'b' || c == 'B') ? 2 : 10));
            fds_fmt_format_uint(out, v, false, base, c == 'X' || c == 'B', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "zu") || sv_eq_cstr(name, "usize"))
        {
            u64 v = (u64)va_arg(*ap, usize);
            char c = spec.conv;
            u32 base = (c == 'x' || c == 'X') ? 16 : (c == 'o' ? 8 : ((c == 'b' || c == 'B') ? 2 : 10));
            fds_fmt_format_uint(out, v, false, base, c == 'X' || c == 'B', &spec);
            return true;
        }

        if (sv_eq_cstr(name, "x") || sv_eq_cstr(name, "X"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned int), false, 16,
                                sv_eq_cstr(name, "X") || spec.conv == 'X', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "lx") || sv_eq_cstr(name, "lX"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long), false, 16,
                                sv_eq_cstr(name, "lX") || spec.conv == 'X', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "llx") || sv_eq_cstr(name, "llX"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long long), false,
                                16, sv_eq_cstr(name, "llX") || spec.conv == 'X',
                                &spec);
            return true;
        }
        if (sv_eq_cstr(name, "o"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned int), false, 8,
                                false, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "lo"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long), false, 8,
                                false, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "llo"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long long), false,
                                8, false, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "b") || sv_eq_cstr(name, "B"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned int), false, 2,
                                sv_eq_cstr(name, "B") || spec.conv == 'B', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "lb") || sv_eq_cstr(name, "lB"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long), false, 2,
                                sv_eq_cstr(name, "lB") || spec.conv == 'B', &spec);
            return true;
        }
        if (sv_eq_cstr(name, "llb") || sv_eq_cstr(name, "llB"))
        {
            fds_fmt_format_uint(out, (u64)va_arg(*ap, unsigned long long), false,
                                2, sv_eq_cstr(name, "llB") || spec.conv == 'B',
                                &spec);
            return true;
        }

        if (sv_eq_cstr(name, "f") || sv_eq_cstr(name, "F") ||
            sv_eq_cstr(name, "e") || sv_eq_cstr(name, "E") ||
            sv_eq_cstr(name, "g") || sv_eq_cstr(name, "G") ||
            sv_eq_cstr(name, "a") || sv_eq_cstr(name, "A") ||
            sv_eq_cstr(name, "f32") || sv_eq_cstr(name, "f64"))
        {
            f64 v = va_arg(*ap, double);
            char c = spec.conv ? spec.conv
                               : (name.count == 1 ? name.data[0] : 'f');
            fds_fmt_format_f64(out, v, c, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "Lf"))
        {
            long double v = va_arg(*ap, long double);
            char c = spec.conv ? spec.conv : 'f';
            fds_fmt_format_ld(out, v, c, &spec);
            return true;
        }

        if (sv_eq_cstr(name, "s"))
        {
            fds_fmt_format_cstr(out, va_arg(*ap, const char *), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "c"))
        {
            fds_fmt_format_char(out, (char)va_arg(*ap, int), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "p"))
        {
            fds_fmt_format_ptr(out, va_arg(*ap, const void *), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "sv"))
        {
            fds_fmt_format_sv(out, va_arg(*ap, SV), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "sb"))
        {
            const SB *sb = va_arg(*ap, const SB *);
            fds_fmt_format_sv(out, sb ? sb_to_sv(sb) : sv_new(), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "bool"))
        {
            fds_fmt_format_bool(out, va_arg(*ap, int) != 0, &spec);
            return true;
        }
        if (sv_eq_cstr(name, "time"))
        {
            fds_fmt_format_time(out, va_arg(*ap, const FdsTime *), &spec);
            return true;
        }
        if (sv_eq_cstr(name, "path"))
        {
            fds_fmt_format_path(out, va_arg(*ap, const FdsPath *), &spec);
            return true;
        }

        FdsFmtFn fn = NULL;
        void *ud = NULL;
        if (fds_fmt_lookup_custom(name, &fn, &ud))
        {
            const void *arg = va_arg(*ap, const void *);
            fds_fmt_invoke_custom(out, fn, ud, arg, &spec);
            return true;
        }

        return false;
    }

    void fds_sb_vappendf(SB *sb, const char *fmt, va_list ap)
    {
        if (!sb || !fmt)
            return;

        va_list args;
        va_copy(args, ap);

        usize start_count = sb->count;
        const char *p = fmt;

        while (*p)
        {
            if (*p == '{')
            {
                if (p[1] == '{')
                {
                    sb_append_char(sb, '{');
                    p += 2;
                    continue;
                }
                if (fds_fmt_is_ident_start(p[1]))
                {
                    const char *name_start = p + 1;
                    const char *q = name_start;
                    while (fds_fmt_is_ident_char(*q))
                        q++;
                    if (*q == '}' || *q == ':')
                    {
                        SV name = sv_from_parts(name_start, (usize)(q - name_start));
                        SV opts = sv_new();
                        const char *end = q;
                        if (*q == ':')
                        {
                            const char *opts_start = q + 1;
                            const char *r = opts_start;
                            while (*r && *r != '}')
                                r++;
                            if (*r == '}')
                            {
                                opts = sv_from_parts(opts_start, (usize)(r - opts_start));
                                end = r;
                            }
                            else
                            {
                                end = NULL;
                            }
                        }
                        if (end && *end == '}')
                        {
                            if (fds_fmt_dispatch_named_va(sb, name, opts, &args))
                            {
                                p = end + 1;
                                continue;
                            }
                        }
                    }
                }
                sb_append_char(sb, '{');
                p++;
                continue;
            }

            if (*p == '}' && p[1] == '}')
            {
                sb_append_char(sb, '}');
                p += 2;
                continue;
            }

            if (*p != '%')
            {
                const char *chunk = p;
                while (*p && *p != '%' && *p != '{' &&
                       !(*p == '}' && p[1] == '}'))
                    p++;
                sb_append_n(sb, chunk, (usize)(p - chunk));
                continue;
            }

            p++; /* skip '%' */
            if (*p == '%')
            {
                sb_append_char(sb, '%');
                p++;
                continue;
            }
            if (*p == '\0')
            {
                sb_append_char(sb, '%');
                break;
            }

            if (*p == '{')
            {
                const char *name_start = p + 1;
                const char *q = name_start;
                while (*q && *q != ':' && *q != '}')
                    q++;
                if (*q == '}' || *q == ':')
                {
                    SV name = sv_from_parts(name_start, (usize)(q - name_start));
                    SV opts = sv_new();
                    const char *end = q;
                    if (*q == ':')
                    {
                        const char *opts_start = q + 1;
                        const char *r = opts_start;
                        while (*r && *r != '}')
                            r++;
                        if (*r == '}')
                        {
                            opts = sv_from_parts(opts_start, (usize)(r - opts_start));
                            end = r;
                        }
                        else
                        {
                            end = NULL;
                        }
                    }
                    if (end && *end == '}' &&
                        fds_fmt_dispatch_named_va(sb, name, opts, &args))
                    {
                        p = end + 1;
                        continue;
                    }
                }
                sb_append_char(sb, '%');
                continue;
            }

            FdsFmtSpec spec = zero;
            spec.fill = ' ';
            spec.align = '>';
            spec.width = -1;
            spec.precision = -1;

            for (;;)
            {
                if (*p == '-')
                    spec.align = '<';
                else if (*p == '+')
                    spec.sign = '+';
                else if (*p == ' ')
                {
                    if (spec.sign != '+')
                        spec.sign = ' ';
                }
                else if (*p == '#')
                    spec.alt = true;
                else if (*p == '0')
                    spec.zero_pad = true;
                else
                    break;
                p++;
            }

            if (*p == '*')
            {
                int w = va_arg(args, int);
                if (w < 0)
                {
                    spec.align = '<';
                    /* -INT_MIN is not representable as int. */
                    w = (w == INT_MIN) ? INT_MAX : -w;
                }
                spec.width = w;
                p++;
            }
            else if (*p >= '0' && *p <= '9')
            {
                s32 w = 0;
                while (*p >= '0' && *p <= '9')
                {
                    if (w < 1000000)
                        w = w * 10 + (*p - '0');
                    p++;
                }
                spec.width = w;
            }

            if (*p == '.')
            {
                p++;
                if (*p == '*')
                {
                    int pr = va_arg(args, int);
                    spec.precision = pr >= 0 ? pr : -1;
                    p++;
                }
                else
                {
                    s32 pr = 0;
                    while (*p >= '0' && *p <= '9')
                    {
                        if (pr < 1000000)
                            pr = pr * 10 + (*p - '0');
                        p++;
                    }
                    spec.precision = pr;
                }
            }

            FdsFmtLenMod lm = FDS_FMT_LEN_NONE;
            if (*p == 'h')
            {
                p++;
                if (*p == 'h')
                {
                    lm = FDS_FMT_LEN_HH;
                    p++;
                }
                else
                    lm = FDS_FMT_LEN_H;
            }
            else if (*p == 'l')
            {
                p++;
                if (*p == 'l')
                {
                    lm = FDS_FMT_LEN_LL;
                    p++;
                }
                else
                    lm = FDS_FMT_LEN_L;
            }
            else if (*p == 'j')
            {
                lm = FDS_FMT_LEN_J;
                p++;
            }
            else if (*p == 'z')
            {
                lm = FDS_FMT_LEN_Z;
                p++;
            }
            else if (*p == 't')
            {
                lm = FDS_FMT_LEN_T;
                p++;
            }
            else if (*p == 'L')
            {
                lm = FDS_FMT_LEN_CAP_L;
                p++;
            }

            char conv = *p;
            if (conv == '\0')
                break;
            p++;
            spec.conv = conv;

            switch (conv)
            {
            case 'd':
            case 'i':
                fds_fmt_format_s64(sb, fds_fmt_va_signed(&args, lm), &spec);
                break;
            case 'u':
            case 'o':
            case 'x':
            case 'X':
            case 'b':
            case 'B':
            {
                FdsFmtSpec unsigned_spec = spec;
                unsigned_spec.sign = 0; /* printf ignores '+' and ' ' for unsigned conversions */
                u32 base = (conv == 'o') ? 8u
                           : (conv == 'x' || conv == 'X') ? 16u
                           : (conv == 'b' || conv == 'B') ? 2u : 10u;
                fds_fmt_format_uint(sb, fds_fmt_va_unsigned(&args, lm), false,
                                    base, conv == 'X' || conv == 'B',
                                    &unsigned_spec);
                break;
            }
            case 'f':
            case 'F':
            case 'e':
            case 'E':
            case 'g':
            case 'G':
            case 'a':
            case 'A':
                if (lm == FDS_FMT_LEN_CAP_L)
                    fds_fmt_format_ld(sb, va_arg(args, long double), conv, &spec);
                else
                    fds_fmt_format_f64(sb, va_arg(args, double), conv, &spec);
                break;
            case 'c':
                if (lm == FDS_FMT_LEN_L)
                {
                    /* wint_t may undergo integer promotion when passed through
                     * ..., e.g. unsigned short -> int on Windows. Read the
                     * promoted type to avoid va_arg undefined behavior. */
#if WINT_MAX <= INT_MAX
                    wint_t wc = (wint_t)va_arg(args, int);
#else
                    wint_t wc = va_arg(args, wint_t);
#endif
                    fds_fmt_format_wchar(sb, wc, &spec);
                }
                else
                    fds_fmt_format_char(sb, (char)va_arg(args, int), &spec);
                break;
            case 's':
                if (lm == FDS_FMT_LEN_L)
                    fds_fmt_format_wstr(sb, va_arg(args, const wchar_t *), &spec);
                else
                    fds_fmt_format_cstr(sb, va_arg(args, const char *), &spec);
                break;
            case 'p':
                fds_fmt_format_ptr(sb, va_arg(args, const void *), &spec);
                break;
            case 'n':
            {
                usize written = sb->count - start_count;
                switch (lm)
                {
                case FDS_FMT_LEN_HH: *va_arg(args, signed char *) = (signed char)written; break;
                case FDS_FMT_LEN_H: *va_arg(args, short *) = (short)written; break;
                case FDS_FMT_LEN_L: *va_arg(args, long *) = (long)written; break;
                case FDS_FMT_LEN_LL: *va_arg(args, long long *) = (long long)written; break;
                case FDS_FMT_LEN_J: *va_arg(args, intmax_t *) = (intmax_t)written; break;
                case FDS_FMT_LEN_Z: *va_arg(args, isize *) = (isize)written; break;
                case FDS_FMT_LEN_T: *va_arg(args, ptrdiff_t *) = (ptrdiff_t)written; break;
                default: *va_arg(args, int *) = (int)written; break;
                }
                break;
            }
            default:
            {
                char cname[2] = {conv, '\0'};
                FdsFmtFn fn = NULL;
                void *ud = NULL;
                if (fds_fmt_lookup_custom(sv_from_parts(cname, 1), &fn, &ud))
                {
                    const void *arg = va_arg(args, const void *);
                    fds_fmt_invoke_custom(sb, fn, ud, arg, &spec);
                }
                else
                {
                    sb_append_char(sb, '%');
                    sb_append_char(sb, conv);
                }
                break;
            }
            }
        }

        va_end(args);
    }

    void fds_sb_appendf(SB *sb, const char *fmt, ...)
    {
        if (!sb || !fmt)
            return;
        va_list ap;
        va_start(ap, fmt);
        fds_sb_vappendf(sb, fmt, ap);
        va_end(ap);
    }

    s32 fds_vsnprintf(char *buf, usize size, const char *fmt, va_list ap)
    {
        if (!fmt)
            return -1;
        char stack_storage[512];
        SB sb;
        sb_init_external_storage(&sb, stack_storage, sizeof(stack_storage));
        fds_sb_vappendf(&sb, fmt, ap);
        usize total = sb.count;
        if (buf && size > 0)
        {
            usize copy_len = total < (size - 1) ? total : (size - 1);
            if (copy_len > 0 && sb.items)
                memcpy(buf, sb.items, copy_len);
            buf[copy_len] = '\0';
        }
        sb_free(&sb);
        return total > (usize)INT32_MAX ? INT32_MAX : (s32)total;
    }

    s32 fds_snprintf(char *buf, usize size, const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        s32 res = fds_vsnprintf(buf, size, fmt, ap);
        va_end(ap);
        return res;
    }

    char *fds_vsprintf(const char *fmt, va_list ap)
    {
        if (!fmt)
            return NULL;
        SB sb = sb_new();
        fds_sb_vappendf(&sb, fmt, ap);
        return sb_to_cstr(&sb);
    }

    char *fds_sprintf(const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        char *res = fds_vsprintf(fmt, ap);
        va_end(ap);
        return res;
    }

    char *fds_temp_sprintf(const char *fmt, ...)
    {
        if (!fmt)
            return NULL;
        SB sb = sb_new();
        va_list ap;
        va_start(ap, fmt);
        fds_sb_vappendf(&sb, fmt, ap);
        va_end(ap);
        char *res = fixed_arena_strndup(temp_arena_get(),
                                        sb.items ? sb.items : "", sb.count);
        sb_free(&sb);
        return res;
    }

    s32 fds_vfprintf(FILE *stream, const char *fmt, va_list ap)
    {
        if (!stream || !fmt)
            return -1;
        char stack_storage[512];
        SB sb;
        sb_init_external_storage(&sb, stack_storage, sizeof(stack_storage));
        fds_sb_vappendf(&sb, fmt, ap);
        usize total = sb.count;
        if (total > 0 && sb.items)
        {
            if (fwrite(sb.items, 1, total, stream) != total)
            {
                sb_free(&sb);
                return -1;
            }
        }
        sb_free(&sb);
        return total > (usize)INT32_MAX ? INT32_MAX : (s32)total;
    }

    s32 fds_fprintf(FILE *stream, const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        s32 res = fds_vfprintf(stream, fmt, ap);
        va_end(ap);
        return res;
    }

    s32 fds_printf(const char *fmt, ...)
    {
        va_list ap;
        va_start(ap, fmt);
        s32 res = fds_vfprintf(stdout, fmt, ap);
        va_end(ap);
        return res;
    }

    static void fds_fmt_emit_arg(SB *out, const FdsFmtArg *arg,
                                 const FdsFmtSpec *spec)
    {
        char conv = spec ? spec->conv : 0;
        switch (arg->kind)
        {
        case FDS_FMT_ARG_NONE:
            break;
        case FDS_FMT_ARG_BOOL:
            if (conv == 'd' || conv == 'i' || conv == 'u')
                fds_fmt_format_s64(out, arg->as.b ? 1 : 0, spec);
            else
                fds_fmt_format_bool(out, arg->as.b, spec);
            break;
        case FDS_FMT_ARG_CHAR:
            if (conv == 'd' || conv == 'i')
                fds_fmt_format_s64(out, (s64)arg->as.c, spec);
            else if (conv == 'x' || conv == 'X')
                fds_fmt_format_uint(out, (u64)(u8)arg->as.c, false, 16,
                                    conv == 'X', spec);
            else if (conv == 'b' || conv == 'B')
                fds_fmt_format_uint(out, (u64)(u8)arg->as.c, false, 2,
                                    conv == 'B', spec);
            else
                fds_fmt_format_char(out, arg->as.c, spec);
            break;
        case FDS_FMT_ARG_WCHAR:
            fds_fmt_format_wchar(out, (wint_t)arg->as.wc, spec);
            break;
        case FDS_FMT_ARG_WSTR:
            fds_fmt_format_wstr(out, arg->as.ws, spec);
            break;
        case FDS_FMT_ARG_S64:
            if (conv == 'x' || conv == 'X')
                fds_fmt_format_uint(out, (u64)arg->as.i, false, 16,
                                    conv == 'X', spec);
            else if (conv == 'o')
                fds_fmt_format_uint(out, (u64)arg->as.i, false, 8, false, spec);
            else if (conv == 'b' || conv == 'B')
                fds_fmt_format_uint(out, (u64)arg->as.i, false, 2,
                                    conv == 'B', spec);
            else if (conv == 'c')
                fds_fmt_format_char(out, (char)arg->as.i, spec);
            else if (conv == 'f' || conv == 'F' || conv == 'e' ||
                     conv == 'E' || conv == 'g' || conv == 'G')
                fds_fmt_format_f64(out, (f64)arg->as.i, conv, spec);
            else
                fds_fmt_format_s64(out, arg->as.i, spec);
            break;
        case FDS_FMT_ARG_U64:
        {
            u32 base = (conv == 'x' || conv == 'X')
                           ? 16
                           : (conv == 'o' ? 8
                                          : ((conv == 'b' || conv == 'B') ? 2 : 10));
            fds_fmt_format_uint(out, arg->as.u, false, base,
                                conv == 'X' || conv == 'B', spec);
            break;
        }
        case FDS_FMT_ARG_F64:
        {
            char c = (conv == 'f' || conv == 'F' || conv == 'e' ||
                      conv == 'E' || conv == 'g' || conv == 'G' ||
                      conv == 'a' || conv == 'A')
                         ? conv
                         : 'g';
            if (spec && spec->precision >= 0 && conv == 0)
                c = 'f';
            fds_fmt_format_f64(out, arg->as.f, c, spec);
            break;
        }
        case FDS_FMT_ARG_LD:
        {
            char c = (conv == 'f' || conv == 'F' || conv == 'e' ||
                      conv == 'E' || conv == 'g' || conv == 'G' ||
                      conv == 'a' || conv == 'A')
                         ? conv
                         : 'g';
            if (spec && spec->precision >= 0 && conv == 0)
                c = 'f';
            fds_fmt_format_ld(out, arg->as.ld, c, spec);
            break;
        }
        case FDS_FMT_ARG_CSTR:
            if (conv == 'p')
                fds_fmt_format_ptr(out, arg->as.s, spec);
            else
                fds_fmt_format_cstr(out, arg->as.s, spec);
            break;
        case FDS_FMT_ARG_PTR:
            fds_fmt_format_ptr(out, arg->as.p, spec);
            break;
        case FDS_FMT_ARG_SV:
            fds_fmt_format_sv(out, arg->as.sv, spec);
            break;
        case FDS_FMT_ARG_SB:
            fds_fmt_format_sv(out, arg->as.sb ? sb_to_sv(arg->as.sb) : sv_new(),
                              spec);
            break;
        case FDS_FMT_ARG_TIME:
            fds_fmt_format_time(out, &arg->as.time, spec);
            break;
        case FDS_FMT_ARG_PATH:
            fds_fmt_format_path(out, &arg->as.path, spec);
            break;
        case FDS_FMT_ARG_CUSTOM:
            if (arg->as.custom.fn)
                fds_fmt_invoke_custom(out, arg->as.custom.fn,
                                      arg->as.custom.user_data,
                                      arg->as.custom.ptr, spec);
            break;
        default:
            break;
        }
    }

    void fds_sb_format_args(SB *sb, const char *fmt, usize argc,
                            const FdsFmtArg *args)
    {
        if (!sb || !fmt)
            return;

        usize next_idx = 0;
        const char *p = fmt;

        while (*p)
        {
            if (*p == '{')
            {
                if (p[1] == '{')
                {
                    sb_append_char(sb, '{');
                    p += 2;
                    continue;
                }

                const char *q = p + 1;
                while (*q && *q != '}' && *q != '{' && *q != '\n')
                    q++;

                if (*q == '}')
                {
                    SV inner = sv_from_parts(p + 1, (usize)(q - (p + 1)));
                    SV head = inner;
                    SV opts = sv_new();
                    usize colon = sv_find_char(inner, ':');
                    if (colon != SV_NPOS)
                    {
                        head = sv_from_parts(inner.data, colon);
                        opts = sv_from_parts(inner.data + colon + 1,
                                             inner.count - colon - 1);
                    }

                    FdsFmtSpec spec = zero;
                    fds_fmt_parse_opts(opts, &spec, NULL);

                    if (head.count == 0)
                    {
                        if (next_idx < argc && args)
                        {
                            fds_fmt_emit_arg(sb, &args[next_idx++], &spec);
                            p = q + 1;
                            continue;
                        }
                    }
                    else if (is_integer(head) && head.data[0] >= '0' &&
                             head.data[0] <= '9')
                    {
                        usize idx = (usize)sv_to_int(head);
                        if (idx < argc && args)
                        {
                            fds_fmt_emit_arg(sb, &args[idx], &spec);
                            p = q + 1;
                            continue;
                        }
                    }
                    else if (fds_fmt_is_ident_start(head.data[0]))
                    {
                        bool valid_ident = true;
                        for (usize i = 1; i < head.count; ++i)
                        {
                            if (!fds_fmt_is_ident_char(head.data[i]))
                            {
                                valid_ident = false;
                                break;
                            }
                        }
                        if (valid_ident)
                        {
                            FdsFmtFn fn = NULL;
                            void *ud = NULL;
                            if (fds_fmt_lookup_custom(head, &fn, &ud))
                            {
                                if (next_idx < argc && args)
                                {
                                    const FdsFmtArg *a = &args[next_idx++];
                                    const void *ptr =
                                        (a->kind == FDS_FMT_ARG_PTR)
                                            ? a->as.p
                                            : (a->kind == FDS_FMT_ARG_CSTR
                                                   ? (const void *)a->as.s
                                                   : (a->kind == FDS_FMT_ARG_SB
                                                          ? (const void *)a->as.sb
                                                          : (a->kind == FDS_FMT_ARG_CUSTOM
                                                                 ? a->as.custom.ptr
                                                                 : (const void *)&a->as)));
                                    fds_fmt_invoke_custom(sb, fn, ud, ptr, &spec);
                                    p = q + 1;
                                    continue;
                                }
                            }
                            else if (sv_eq_cstr(head, "time") && next_idx < argc &&
                                     args)
                            {
                                const FdsFmtArg *a = &args[next_idx++];
                                if (a->kind == FDS_FMT_ARG_TIME)
                                    fds_fmt_format_time(sb, &a->as.time, &spec);
                                else if (a->kind == FDS_FMT_ARG_PTR)
                                    fds_fmt_format_time(
                                        sb, (const FdsTime *)a->as.p, &spec);
                                p = q + 1;
                                continue;
                            }
                            else if (sv_eq_cstr(head, "path") && next_idx < argc &&
                                     args)
                            {
                                const FdsFmtArg *a = &args[next_idx++];
                                if (a->kind == FDS_FMT_ARG_PATH)
                                    fds_fmt_format_path(sb, &a->as.path, &spec);
                                else if (a->kind == FDS_FMT_ARG_PTR)
                                    fds_fmt_format_path(sb, (const FdsPath *)a->as.p, &spec);
                                p = q + 1;
                                continue;
                            }
                        }
                    }
                }

                sb_append_char(sb, '{');
                p++;
                continue;
            }

            if (*p == '}' && p[1] == '}')
            {
                sb_append_char(sb, '}');
                p += 2;
                continue;
            }

            const char *chunk = p;
            while (*p && *p != '{' && !(*p == '}' && p[1] == '}'))
                p++;
            sb_append_n(sb, chunk, (usize)(p - chunk));
        }
    }

    char *fds_format_args(const char *fmt, usize argc, const FdsFmtArg *args)
    {
        if (!fmt)
            return NULL;
        SB sb = sb_new();
        fds_sb_format_args(&sb, fmt, argc, args);
        return sb_to_cstr(&sb);
    }

    char *fds_temp_format_args(const char *fmt, usize argc,
                               const FdsFmtArg *args)
    {
        if (!fmt)
            return NULL;
        SB sb = sb_new();
        fds_sb_format_args(&sb, fmt, argc, args);
        char *res = fixed_arena_strndup(temp_arena_get(),
                                        sb.items ? sb.items : "", sb.count);
        sb_free(&sb);
        return res;
    }

    s32 fds_fprint_args(FILE *stream, const char *fmt, usize argc,
                        const FdsFmtArg *args, bool newline)
    {
        if (!stream || !fmt)
            return -1;
        SB sb = sb_new();
        fds_sb_format_args(&sb, fmt, argc, args);
        if (newline)
            sb_append_char(&sb, '\n');
        usize total = sb.count;
        if (total > 0 && sb.items)
        {
            if (fwrite(sb.items, 1, total, stream) != total)
            {
                sb_free(&sb);
                return -1;
            }
        }
        sb_free(&sb);
        return total > (usize)INT32_MAX ? INT32_MAX : (s32)total;
    }



    //=======================================================
    //                    FdsPanic implementation
    //=======================================================
    static volatile s32 fds_g_panic_config_lock = 0;
    static FdsPanicHandler fds_g_panic_handler = NULL;
    static void *fds_g_panic_user_data = NULL;

    static void fds_panic_config_lock(void)
    {
        while (__atomic_exchange_n(&fds_g_panic_config_lock, 1, __ATOMIC_ACQUIRE))
        {
            /* Configuration updates are tiny; avoid taking FDS locks here. */
        }
    }

    static void fds_panic_config_unlock(void)
    {
        __atomic_store_n(&fds_g_panic_config_lock, 0, __ATOMIC_RELEASE);
    }

    void fds_panic_set_handler(FdsPanicHandler handler, void *user_data)
    {
        fds_panic_config_lock();
        fds_g_panic_handler = handler;
        fds_g_panic_user_data = handler ? user_data : NULL;
        fds_panic_config_unlock();
    }

    void fds_panic_reset_handler(void)
    {
        fds_panic_set_handler(NULL, NULL);
    }

    void fds_panic(const char *fmt, ...)
    {
        char message[2048];
        message[0] = '\0';
        if (fmt)
        {
            va_list args;
            va_start(args, fmt);
            int n = vsnprintf(message, sizeof(message), fmt, args);
            va_end(args);
            if (n < 0)
                snprintf(message, sizeof(message), "%s", "formatting panic message failed");
            message[sizeof(message) - 1] = '\0';
        }
        else
        {
            snprintf(message, sizeof(message), "%s", "(null panic format)");
        }

        fprintf(stderr, "[FDS PANIC] %s\n", message);
        fflush(stderr);

        FdsPanicHandler handler;
        void *user_data;
        fds_panic_config_lock();
        handler = fds_g_panic_handler;
        user_data = fds_g_panic_user_data;
        fds_panic_config_unlock();

        if (handler)
            handler(message, user_data);
        abort();
    }

    //=======================================================
    //                    Lock File implementation
    //=======================================================
    static bool fds_lock_file_acquire_impl(FdsLockFile *lock, const char *path,
                                           bool blocking, FdsLockResult *out_res)
    {
        if (out_res)
            *out_res = FDS_LOCK_ERROR;
        if (!lock || !path || path[0] == '\0')
        {
            fds_log(FERROR, "fds_lock_file: invalid arguments");
            return false;
        }
        if (lock->is_open || lock->locked)
        {
            fds_log(FERROR, "fds_lock_file: lock object is already in use");
            return false;
        }

#ifdef _WIN32
        GrowingArena *arena = fds_internal_arena_get();
        if (!arena)
            return false;
        GrowingArenaMark mark = growing_arena_mark(arena);
        wchar_t *wpath = fds_internal_utf8_to_utf16(path);
        if (!wpath)
        {
            growing_arena_restore(arena, mark);
            fds_log(FERROR, "fds_lock_file: failed to convert path to UTF-16");
            return false;
        }
        HANDLE h = CreateFileW(wpath, GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                               OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        growing_arena_restore(arena, mark);
        if (h == INVALID_HANDLE_VALUE)
        {
            fds_log(FERROR, "fds_lock_file: CreateFileW failed for '%s' (err=%lu)",
                    path, (unsigned long)GetLastError());
            return false;
        }
        OVERLAPPED *ov = (OVERLAPPED *)lock->overlapped_storage;
        memset(ov, 0, sizeof(*ov));
        DWORD flags = LOCKFILE_EXCLUSIVE_LOCK |
                      (blocking ? 0 : LOCKFILE_FAIL_IMMEDIATELY);
        if (!LockFileEx(h, flags, 0, 1, 0, ov))
        {
            DWORD err = GetLastError();
            CloseHandle(h);
            if (!blocking && err == ERROR_LOCK_VIOLATION)
            {
                if (out_res) *out_res = FDS_LOCK_BUSY;
                return false;
            }
            fds_log(FERROR, "fds_lock_file: LockFileEx failed for '%s' (err=%lu)",
                    path, (unsigned long)err);
            return false;
        }
        lock->handle = (void *)h;
#else
        int fd = open(path, O_CREAT | O_RDWR | O_CLOEXEC, 0666);
        if (fd < 0)
        {
            fds_log(FERROR, "fds_lock_file: open '%s' failed: %s", path, strerror(errno));
            return false;
        }
        int op = LOCK_EX | (blocking ? 0 : LOCK_NB);
        int rc;
        do { rc = flock(fd, op); } while (rc != 0 && errno == EINTR);
        if (rc != 0)
        {
            int err = errno;
            close(fd);
            if (!blocking && (err == EWOULDBLOCK || err == EAGAIN))
            {
                if (out_res) *out_res = FDS_LOCK_BUSY;
                return false;
            }
            fds_log(FERROR, "fds_lock_file: flock '%s' failed: %s", path, strerror(err));
            return false;
        }
        lock->fd = (s32)fd;
#endif
        lock->is_open = true;
        lock->locked = true;
        if (out_res)
            *out_res = FDS_LOCK_OK;
        return true;
    }

    FdsLockResult fds_lock_file_try_lock(FdsLockFile *lock, const char *path)
    {
        FdsLockResult result = FDS_LOCK_ERROR;
        (void)fds_lock_file_acquire_impl(lock, path, false, &result);
        return result;
    }

    bool fds_lock_file_lock(FdsLockFile *lock, const char *path)
    {
        return fds_lock_file_acquire_impl(lock, path, true, NULL);
    }

    bool fds_lock_file_unlock(FdsLockFile *lock)
    {
        if (!lock)
            return false;
        if (!lock->is_open)
        {
            lock->locked = false;
#ifdef _WIN32
            lock->handle = NULL;
#else
            lock->fd = -1;
#endif
            return true;
        }
        bool ok = true;
#ifdef _WIN32
        HANDLE h = (HANDLE)lock->handle;
        if (lock->locked)
        {
            OVERLAPPED *ov = (OVERLAPPED *)lock->overlapped_storage;
            if (!UnlockFileEx(h, 0, 1, 0, ov))
            {
                fds_log(FERROR, "fds_lock_file: UnlockFileEx failed (err=%lu)",
                        (unsigned long)GetLastError());
                ok = false;
            }
        }
        if (!CloseHandle(h))
        {
            fds_log(FERROR, "fds_lock_file: CloseHandle failed (err=%lu)",
                    (unsigned long)GetLastError());
            ok = false;
        }
        lock->handle = NULL;
        memset(lock->overlapped_storage, 0, sizeof(lock->overlapped_storage));
#else
        if (lock->locked)
        {
            int rc;
            do { rc = flock(lock->fd, LOCK_UN); } while (rc != 0 && errno == EINTR);
            if (rc != 0)
            {
                fds_log(FERROR, "fds_lock_file: unlock failed: %s", strerror(errno));
                ok = false;
            }
        }
        if (close(lock->fd) != 0)
        {
            fds_log(FERROR, "fds_lock_file: close failed: %s", strerror(errno));
            ok = false;
        }
        lock->fd = -1;
#endif
        lock->is_open = false;
        lock->locked = false;
        return ok;
    }

    bool fds_lock_file_is_locked(const FdsLockFile *lock)
    {
        return lock && lock->is_open && lock->locked;
    }

    //=======================================================
    //                    FdsChan implementation
    //=======================================================
    bool fds_chan_init(FdsChan *ch, usize elem_size, usize capacity)
    {
        if (!ch || ch->buf || elem_size == 0 || capacity == 0 ||
            capacity > SIZE_MAX / elem_size)
            return false;
        *ch = (FdsChan)zero;
        ch->buf = (u8 *)malloc(elem_size * capacity);
        if (!ch->buf)
            return false;
        ch->elem_size = elem_size;
        ch->capacity = capacity;
        fds_mutex_init(&ch->mtx);
        fds_cond_init(&ch->not_empty);
        fds_cond_init(&ch->not_full);
        return true;
    }

    void fds_chan_destroy(FdsChan *ch)
    {
        if (!ch)
            return;
        if (ch->buf)
        {
            // Caller must have joined all threads that could be in channel APIs.
            fds_chan_close(ch);
            fds_cond_destroy(&ch->not_empty);
            fds_cond_destroy(&ch->not_full);
            fds_mutex_destroy(&ch->mtx);
            free(ch->buf);
        }
        *ch = (FdsChan)zero;
    }

    void fds_chan_close(FdsChan *ch)
    {
        if (!ch || !ch->buf) return;
        FDS_LOCK_SCOPE(&ch->mtx);
        ch->closed = true;
        fds_cond_broadcast(&ch->not_empty);
        fds_cond_broadcast(&ch->not_full);
    }

    bool fds_chan_is_closed(FdsChan *ch)
    {
        if (!ch || !ch->buf) return true;
        FDS_LOCK_SCOPE(&ch->mtx);
        return ch->closed;
    }

    usize fds_chan_len(FdsChan *ch)
    {
        if (!ch || !ch->buf) return 0;
        FDS_LOCK_SCOPE(&ch->mtx);
        return ch->count;
    }

    bool fds_chan_send(FdsChan *ch, const void *elem)
    {
        if (!ch || !ch->buf || !elem) return false;
        FDS_LOCK_SCOPE(&ch->mtx);
        while (!ch->closed && ch->count == ch->capacity)
            fds_cond_wait(&ch->not_full, &ch->mtx);
        if (ch->closed) return false;
        memcpy(ch->buf + ch->tail * ch->elem_size, elem, ch->elem_size);
        ch->tail = (ch->tail + 1) % ch->capacity;
        ch->count++;
        fds_cond_signal(&ch->not_empty);
        return true;
    }

    bool fds_chan_recv(FdsChan *ch, void *out_elem)
    {
        if (!ch || !ch->buf || !out_elem) return false;
        FDS_LOCK_SCOPE(&ch->mtx);
        while (!ch->closed && ch->count == 0)
            fds_cond_wait(&ch->not_empty, &ch->mtx);
        if (ch->count == 0) return false;
        memcpy(out_elem, ch->buf + ch->head * ch->elem_size, ch->elem_size);
        ch->head = (ch->head + 1) % ch->capacity;
        ch->count--;
        fds_cond_signal(&ch->not_full);
        return true;
    }

    bool fds_chan_try_send(FdsChan *ch, const void *elem)
    {
        if (!ch || !ch->buf || !elem) return false;
        FDS_LOCK_SCOPE(&ch->mtx);
        if (ch->closed || ch->count == ch->capacity) return false;
        memcpy(ch->buf + ch->tail * ch->elem_size, elem, ch->elem_size);
        ch->tail = (ch->tail + 1) % ch->capacity;
        ch->count++;
        fds_cond_signal(&ch->not_empty);
        return true;
    }

    bool fds_chan_try_recv(FdsChan *ch, void *out_elem)
    {
        if (!ch || !ch->buf || !out_elem) return false;
        FDS_LOCK_SCOPE(&ch->mtx);
        if (ch->count == 0) return false;
        memcpy(out_elem, ch->buf + ch->head * ch->elem_size, ch->elem_size);
        ch->head = (ch->head + 1) % ch->capacity;
        ch->count--;
        fds_cond_signal(&ch->not_full);
        return true;
    }

    bool fds_chan_timed_send(FdsChan *ch, const void *elem, u32 timeout_ms)
    {
        if (!ch || !ch->buf || !elem) return false;
        f64 deadline = fds_time_now() + (f64)timeout_ms / 1000.0;
        FDS_LOCK_SCOPE(&ch->mtx);
        while (!ch->closed && ch->count == ch->capacity)
        {
            f64 left = deadline - fds_time_now();
            if (left <= 0.0) return false;
            u32 wait_ms = (u32)(left * 1000.0);
            if (wait_ms == 0) wait_ms = 1;
            (void)fds_cond_timedwait(&ch->not_full, &ch->mtx, wait_ms);
        }
        if (ch->closed) return false;
        memcpy(ch->buf + ch->tail * ch->elem_size, elem, ch->elem_size);
        ch->tail = (ch->tail + 1) % ch->capacity;
        ch->count++;
        fds_cond_signal(&ch->not_empty);
        return true;
    }

    bool fds_chan_timed_recv(FdsChan *ch, void *out_elem, u32 timeout_ms)
    {
        if (!ch || !ch->buf || !out_elem) return false;
        f64 deadline = fds_time_now() + (f64)timeout_ms / 1000.0;
        FDS_LOCK_SCOPE(&ch->mtx);
        while (!ch->closed && ch->count == 0)
        {
            f64 left = deadline - fds_time_now();
            if (left <= 0.0) return false;
            u32 wait_ms = (u32)(left * 1000.0);
            if (wait_ms == 0) wait_ms = 1;
            (void)fds_cond_timedwait(&ch->not_empty, &ch->mtx, wait_ms);
        }
        if (ch->count == 0) return false;
        memcpy(out_elem, ch->buf + ch->head * ch->elem_size, ch->elem_size);
        ch->head = (ch->head + 1) % ch->capacity;
        ch->count--;
        fds_cond_signal(&ch->not_full);
        return true;
    }

    //=======================================================
    //                  FdsThreadPool implementation
    //=======================================================
    static s32 fds_tpool_worker(void *arg)
    {
        FdsThreadPool *pool = (FdsThreadPool *)arg;
        for (;;)
        {
            fds_mutex_lock(&pool->mtx);
            while (!pool->head && !pool->stopping)
                fds_cond_wait(&pool->has_job, &pool->mtx);
            if (!pool->head && pool->stopping)
            {
                fds_mutex_unlock(&pool->mtx);
                return 0;
            }
            FdsJobNode *job = pool->head;
            pool->head = job->next;
            if (!pool->head) pool->tail = NULL;
            pool->pending--;
            pool->active++;
            fds_mutex_unlock(&pool->mtx);

            job->fn(job->arg);
            free(job);

            fds_mutex_lock(&pool->mtx);
            pool->active--;
            if (pool->pending == 0 && pool->active == 0)
                fds_cond_broadcast(&pool->all_idle);
            fds_mutex_unlock(&pool->mtx);
        }
    }

    bool fds_tpool_init(FdsThreadPool *pool, usize worker_count)
    {
        if (!pool || pool->workers || pool->head || pool->tail ||
            pool->worker_count || pool->pending || pool->active)
            return false;
        *pool = (FdsThreadPool)zero;
        if (worker_count == 0)
        {
            s32 cpus = fds_cpu_count();
            worker_count = cpus > 0 ? (usize)cpus : 1;
        }
        if (worker_count > SIZE_MAX / sizeof(FdsThread))
            return false;
        pool->workers = (FdsThread *)calloc(worker_count, sizeof(FdsThread));
        if (!pool->workers) return false;
        fds_mutex_init(&pool->mtx);
        fds_cond_init(&pool->has_job);
        fds_cond_init(&pool->all_idle);
        for (usize i = 0; i < worker_count; ++i)
        {
            if (!fds_thread_create(&pool->workers[i], fds_tpool_worker, pool))
            {
                fds_mutex_lock(&pool->mtx);
                pool->stopping = true;
                fds_cond_broadcast(&pool->has_job);
                fds_mutex_unlock(&pool->mtx);
                for (usize j = 0; j < i; ++j)
                    (void)fds_thread_join(&pool->workers[j], NULL);
                fds_cond_destroy(&pool->has_job);
                fds_cond_destroy(&pool->all_idle);
                fds_mutex_destroy(&pool->mtx);
                free(pool->workers);
                *pool = (FdsThreadPool)zero;
                return false;
            }
            pool->worker_count++;
        }
        return true;
    }

    bool fds_tpool_submit(FdsThreadPool *pool, FdsJobFn fn, void *arg)
    {
        if (!pool || !pool->workers || !fn) return false;
        FdsJobNode *node = (FdsJobNode *)malloc(sizeof(*node));
        if (!node) return false;
        node->fn = fn;
        node->arg = arg;
        node->next = NULL;
        FDS_LOCK_SCOPE(&pool->mtx);
        if (pool->stopping)
        {
            free(node);
            return false;
        }
        if (pool->tail) pool->tail->next = node;
        else pool->head = node;
        pool->tail = node;
        pool->pending++;
        fds_cond_signal(&pool->has_job);
        return true;
    }

    void fds_tpool_wait(FdsThreadPool *pool)
    {
        if (!pool || !pool->workers) return;
        FDS_LOCK_SCOPE(&pool->mtx);
        while (pool->pending > 0 || pool->active > 0)
            fds_cond_wait(&pool->all_idle, &pool->mtx);
    }

    usize fds_tpool_pending(FdsThreadPool *pool)
    {
        if (!pool || !pool->workers) return 0;
        FDS_LOCK_SCOPE(&pool->mtx);
        return pool->pending;
    }

    void fds_tpool_destroy(FdsThreadPool *pool)
    {
        if (!pool || !pool->workers) return;
        fds_mutex_lock(&pool->mtx);
        pool->stopping = true;
        fds_cond_broadcast(&pool->has_job);
        fds_mutex_unlock(&pool->mtx);
        for (usize i = 0; i < pool->worker_count; ++i)
            (void)fds_thread_join(&pool->workers[i], NULL);
        fds_cond_destroy(&pool->has_job);
        fds_cond_destroy(&pool->all_idle);
        fds_mutex_destroy(&pool->mtx);
        free(pool->workers);
        *pool = (FdsThreadPool)zero;
    }

    //=======================================================
    //             String-to-Any Hash Map helpers
    //=======================================================
    static bool fds_sm_valid_key(SV key)
    {
        /* sv_new()/sv_from_cstr("") use a non-NULL shared empty string. */
        return key.data != NULL;
    }

    static u64 fds_sm_hash_key(SV key, u64 seed)
    {
        FdsHash hash;
        if (!fds_hash_init(&hash, FDS_HASH_XXH3_64, seed))
            return 0;
        return fds_hash_sv(&hash, key);
    }

    static isize fds_sm_find_slot(const void *items, usize stride,
                                  usize key_off, usize key_len_off,
                                  usize hash_off, usize state_off,
                                  usize capacity, SV key, u64 hash,
                                  bool for_insert)
    {
        if (!items || capacity == 0 || (capacity & (capacity - 1)) != 0)
            return -1;
        usize idx = (usize)hash & (capacity - 1);
        isize first_tomb = -1;
        for (usize probe = 0; probe < capacity; ++probe)
        {
            const u8 *slot = (const u8 *)items + idx * stride;
            u8 state = *(const u8 *)(slot + state_off);
            if (state == FDS_SM_EMPTY)
                return for_insert ? (first_tomb >= 0 ? first_tomb : (isize)idx) : -1;
            if (state == FDS_SM_TOMB)
            {
                if (for_insert && first_tomb < 0) first_tomb = (isize)idx;
            }
            else if (state == FDS_SM_USED &&
                     *(const u64 *)(slot + hash_off) == hash)
            {
                const char *stored = *(char *const *)(slot + key_off);
                usize stored_len = *(const usize *)(slot + key_len_off);
                if (stored && stored_len == key.count &&
                    (key.count == 0 || memcmp(stored, key.data, key.count) == 0))
                    return (isize)idx;
            }
            idx = (idx + 1) & (capacity - 1);
        }
        return for_insert ? first_tomb : -1;
    }

    static bool fds_sm_rehash(void **items_ptr, usize *capacity_ptr,
                              usize *tombstones_ptr, usize stride,
                              usize key_off, usize key_len_off,
                              usize hash_off, usize state_off,
                              usize new_capacity, fds_allocator *alloc)
    {
        if (!items_ptr || !capacity_ptr || !tombstones_ptr || stride == 0 ||
            new_capacity == 0 || (new_capacity & (new_capacity - 1)) != 0 ||
            new_capacity > SIZE_MAX / stride)
            return false;
        (void)key_len_off;
        if (!alloc) alloc = fds_allocator_current();
        if (!alloc) return false;
        void *new_items = fds_calloc_a(alloc, new_capacity, stride);
        if (!new_items) return false;
        void *old_items = *items_ptr;
        usize old_capacity = *capacity_ptr;
        if (old_items)
        {
            for (usize i = 0; i < old_capacity; ++i)
            {
                u8 *src = (u8 *)old_items + i * stride;
                if (*(u8 *)(src + state_off) != FDS_SM_USED) continue;
                u64 hash = *(u64 *)(src + hash_off);
                usize idx = (usize)hash & (new_capacity - 1);
                bool placed = false;
                for (usize probe = 0; probe < new_capacity; ++probe)
                {
                    u8 *dst = (u8 *)new_items + idx * stride;
                    if (*(u8 *)(dst + state_off) == FDS_SM_EMPTY)
                    {
                        memcpy(dst, src, stride);
                        placed = true;
                        break;
                    }
                    idx = (idx + 1) & (new_capacity - 1);
                }
                if (!placed)
                {
                    fds_free_a(alloc, new_items);
                    return false;
                }
            }
            fds_free_a(alloc, old_items);
        }
        *items_ptr = new_items;
        *capacity_ptr = new_capacity;
        *tombstones_ptr = 0;
        return true;
    }

    bool _fds_sm_init(void **items, usize *count, usize *tombstones,
                      usize *capacity, fds_allocator **allocator, u64 *seed,
                      usize stride, usize key_off, usize key_len_off,
                      usize hash_off, usize state_off, usize initial_capacity,
                      fds_allocator *alloc)
    {
        if (!items || !count || !tombstones || !capacity || !allocator ||
            !seed || stride == 0)
            return false;
        /* Reinitializing a live map would leak its table and owned keys. */
        if (*items != NULL || *count != 0 || *tombstones != 0 || *capacity != 0)
            return false;
        *items = NULL;
        *count = *tombstones = *capacity = 0;
        *allocator = alloc ? alloc : fds_allocator_current();
        if (!*allocator) return false;
        if (*seed == 0) *seed = 0x9E3779B97F4A7C15ULL;
        if (initial_capacity == 0) return true;
        usize cap = 16;
        while (cap < initial_capacity)
        {
            if (cap > SIZE_MAX / 2) return false;
            cap *= 2;
        }
        return fds_sm_rehash(items, capacity, tombstones, stride,
                             key_off, key_len_off, hash_off, state_off,
                             cap, *allocator);
    }

    void _fds_sm_clear(void *items, usize *count, usize *tombstones,
                       usize capacity, fds_allocator *allocator,
                       usize stride, usize key_off, usize state_off)
    {
        if (!count || !tombstones) return;
        if (items)
        {
            if (!allocator) allocator = fds_allocator_current();
            for (usize i = 0; i < capacity; ++i)
            {
                u8 *slot = (u8 *)items + i * stride;
                if (*(u8 *)(slot + state_off) == FDS_SM_USED)
                {
                    char *key = *(char **)(slot + key_off);
                    if (key) fds_free_a(allocator, key);
                }
            }
            memset(items, 0, capacity * stride);
        }
        *count = 0;
        *tombstones = 0;
    }

    void _fds_sm_free(void **items, usize *count, usize *tombstones,
                      usize *capacity, fds_allocator *allocator,
                      usize stride, usize key_off, usize state_off)
    {
        if (!items || !count || !tombstones || !capacity) return;
        if (*items)
        {
            _fds_sm_clear(*items, count, tombstones, *capacity, allocator,
                          stride, key_off, state_off);
            if (!allocator) allocator = fds_allocator_current();
            fds_free_a(allocator, *items);
        }
        *items = NULL;
        *count = *tombstones = *capacity = 0;
    }

    bool _fds_sm_put(void **items, usize *count, usize *tombstones,
                     usize *capacity, fds_allocator **allocator, u64 *seed,
                     usize stride, usize key_off, usize key_len_off,
                     usize hash_off, usize state_off, usize value_off,
                     SV key, const void *value, usize value_size)
    {
        if (!items || !count || !tombstones || !capacity || !allocator ||
            !seed || !value || !fds_sm_valid_key(key) || stride == 0 ||
            value_off > stride || value_size > stride - value_off)
            return false;
        if (!*allocator) *allocator = fds_allocator_current();
        if (!*allocator) return false;
        if (*seed == 0) *seed = 0x9E3779B97F4A7C15ULL;
        u64 hash = fds_sm_hash_key(key, *seed);

        if (*items && *capacity)
        {
            isize found = fds_sm_find_slot(*items, stride, key_off, key_len_off,
                                           hash_off, state_off, *capacity,
                                           key, hash, false);
            if (found >= 0)
            {
                memcpy((u8 *)*items + (usize)found * stride + value_off,
                       value, value_size);
                return true;
            }
        }

        if (*capacity == 0)
        {
            if (!fds_sm_rehash(items, capacity, tombstones, stride, key_off,
                               key_len_off, hash_off, state_off, 16, *allocator))
                return false;
        }
        usize occupied;
        if (*count > SIZE_MAX - *tombstones ||
            !safe_add(*count + *tombstones, 1, &occupied))
            return false;
        usize threshold = *capacity - (*capacity / 4);
        if (occupied >= threshold)
        {
            usize new_capacity = *capacity;
            if (*count >= threshold)
            {
                if (*capacity > SIZE_MAX / 2) return false;
                new_capacity = *capacity * 2;
            }
            if (!fds_sm_rehash(items, capacity, tombstones, stride, key_off,
                               key_len_off, hash_off, state_off,
                               new_capacity, *allocator))
                return false;
        }

        isize slot = fds_sm_find_slot(*items, stride, key_off, key_len_off,
                                      hash_off, state_off, *capacity,
                                      key, hash, true);
        if (slot < 0) return false;
        usize idx = (usize)slot;
        u8 *dst = (u8 *)*items + idx * stride;
        if (*(u8 *)(dst + state_off) == FDS_SM_TOMB)
            (*tombstones)--;
        usize need;
        if (!safe_add(key.count, 1, &need)) return false;
        char *key_copy = (char *)fds_alloc_a(*allocator, need);
        if (!key_copy) return false;
        if (key.count) memcpy(key_copy, key.data, key.count);
        key_copy[key.count] = '\0';
        *(char **)(dst + key_off) = key_copy;
        *(usize *)(dst + key_len_off) = key.count;
        *(u64 *)(dst + hash_off) = hash;
        *(u8 *)(dst + state_off) = FDS_SM_USED;
        memcpy(dst + value_off, value, value_size);
        (*count)++;
        return true;
    }

    void *_fds_sm_get(void *items, usize capacity, u64 seed,
                      usize stride, usize key_off, usize key_len_off,
                      usize hash_off, usize state_off, usize value_off,
                      SV key)
    {
        if (!items || capacity == 0 || !fds_sm_valid_key(key)) return NULL;
        u64 hash = fds_sm_hash_key(key, seed ? seed : 0x9E3779B97F4A7C15ULL);
        isize idx = fds_sm_find_slot(items, stride, key_off, key_len_off,
                                     hash_off, state_off, capacity, key, hash, false);
        if (idx < 0) return NULL;
        return (u8 *)items + (usize)idx * stride + value_off;
    }

    bool _fds_sm_del(void *items, usize *count, usize *tombstones,
                     usize capacity, u64 seed, fds_allocator *allocator,
                     usize stride, usize key_off, usize key_len_off,
                     usize hash_off, usize state_off, SV key)
    {
        if (!items || !count || !tombstones || capacity == 0 ||
            !fds_sm_valid_key(key)) return false;
        u64 hash = fds_sm_hash_key(key, seed ? seed : 0x9E3779B97F4A7C15ULL);
        isize idx = fds_sm_find_slot(items, stride, key_off, key_len_off,
                                     hash_off, state_off, capacity, key, hash, false);
        if (idx < 0) return false;
        u8 *slot = (u8 *)items + (usize)idx * stride;
        char *stored_key = *(char **)(slot + key_off);
        if (stored_key) fds_free_a(allocator, stored_key);
        *(char **)(slot + key_off) = NULL;
        *(usize *)(slot + key_len_off) = 0;
        *(u8 *)(slot + state_off) = FDS_SM_TOMB;
        (*count)--;
        (*tombstones)++;
        return true;
    }

#endif // FDS_IMPL

#ifdef __cplusplus
}
#endif

// #if defined(__GNUC__) || defined(__clang__)
// #pragma GCC diagnostic pop
// #endif

#endif // FDS_H
