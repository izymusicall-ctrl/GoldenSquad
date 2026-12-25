#ifndef FDS_JSON_H
#define FDS_JSON_H

#include "fds.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef FDS_JSON_MAX_DEPTH
#define FDS_JSON_MAX_DEPTH 128
#endif

#ifndef FDS_JSON_ARENA_SIZE
#define FDS_JSON_ARENA_SIZE (256 * KB)
#endif

#ifndef FDS_JSON_PRETTY_INDENT
#define FDS_JSON_PRETTY_INDENT 2
#endif

#ifndef FDS_JSON_OBJECT_HASH_THRESHOLD
#define FDS_JSON_OBJECT_HASH_THRESHOLD 32
#endif

    typedef enum
    {
        FDS_JSON_NULL = 0,
        FDS_JSON_BOOL,
        FDS_JSON_NUMBER,
        FDS_JSON_STRING,
        FDS_JSON_ARRAY,
        FDS_JSON_OBJECT
    } FdsJsonType;

    typedef struct FdsJsonValue FdsJsonValue;
    typedef struct FdsJsonMember FdsJsonMember;

    typedef struct
    {
        FdsJsonValue *items;
        usize count;
        usize capacity;
    } FdsJsonArray;

    typedef struct
    {
        FdsJsonMember *items;
        usize count;
        usize capacity;
        usize *hash_slots; /* 0 = empty, SIZE_MAX = tombstone, else index + 1 */
        usize hash_cap;    /* power of two when allocated, else 0 */
    } FdsJsonObject;

    struct FdsJsonValue
    {
        FdsJsonType type;
        union
        {
            bool boolean;
            f64 number;
            SV string;
            FdsJsonArray array;
            FdsJsonObject object;
        } as;
    };

    struct FdsJsonMember
    {
        SV key;
        FdsJsonValue value;
    };

    typedef struct
    {
        FdsJsonValue root;
        GrowingArena arena;
        bool ok;
        usize error_line;
        usize error_col;
        char error[256];
    } FdsJson;

    typedef struct
    {
        bool allow_comments;        /* allow // and block comments */
        bool allow_trailing_commas; /* allow trailing ',' in arrays/objects */
        bool allow_duplicates;      /* skip duplicate-key check during parse */
        bool in_situ;               /* unescaped strings reference input SV */
        bool validate_utf8;         /* validate raw UTF-8 byte sequences */
    } FdsJsonOptions;

    FdsJsonOptions fds_json_default_options(void);

    FdsJson fds_json_new(void);
    FdsJson fds_json_new_cap(usize arena_bytes);
    void fds_json_free(FdsJson *doc);

    FdsJson fds_json_parse(const char *filepath);
    FdsJson fds_json_parse_cstr(const char *text);
    FdsJson fds_json_parse_sv(SV content);
    FdsJson fds_json_parse_sb(const SB *content);

    FdsJson fds_json_parse_opts(const char *filepath, FdsJsonOptions opts);
    FdsJson fds_json_parse_cstr_opts(const char *text, FdsJsonOptions opts);
    FdsJson fds_json_parse_sv_opts(SV content, FdsJsonOptions opts);
    FdsJson fds_json_parse_sb_opts(const SB *content, FdsJsonOptions opts);

    FdsJsonValue fds_json_null(void);
    FdsJsonValue fds_json_bool(bool value);
    FdsJsonValue fds_json_number(f64 value);
    FdsJsonValue fds_json_string(FdsJson *doc, const char *cstr);
    FdsJsonValue fds_json_string_sv(FdsJson *doc, SV sv);
    FdsJsonValue fds_json_array(void);
    FdsJsonValue fds_json_object(void);

    void fds_json_array_push(FdsJsonValue *array, FdsJsonValue item);
    bool fds_json_array_remove(FdsJsonValue *array, usize index);
    void fds_json_object_put(FdsJson *doc, FdsJsonValue *object, const char *key,
                             FdsJsonValue value);
    void fds_json_object_put_sv(FdsJson *doc, FdsJsonValue *object, SV key,
                                FdsJsonValue value);
    bool fds_json_object_has(const FdsJsonValue *object, const char *key);
    bool fds_json_object_remove(FdsJsonValue *object, const char *key);

    FdsJsonValue *fds_json_object_get(FdsJsonValue *object, const char *key);
    const FdsJsonValue *fds_json_object_get_c(const FdsJsonValue *object,
                                              const char *key);
    FdsJsonValue *fds_json_array_at(FdsJsonValue *array, usize index);
    const FdsJsonValue *fds_json_array_at_c(const FdsJsonValue *array,
                                            usize index);

    /* JSON Pointer (RFC 6901) lookup, e.g. "/users/0/name" */
    FdsJsonValue *fds_json_at(FdsJsonValue *root, const char *pointer);
    const FdsJsonValue *fds_json_at_c(const FdsJsonValue *root,
                                      const char *pointer);

    bool fds_json_get_bool(const FdsJsonValue *object, const char *key,
                           bool default_val);
    f64 fds_json_get_number(const FdsJsonValue *object, const char *key,
                            f64 default_val);
    SV fds_json_get_string(const FdsJsonValue *object, const char *key,
                           const char *default_val);

    /* Strict typed getters: return true only when key exists with exact type */
    bool fds_json_try_get_bool(const FdsJsonValue *object, const char *key,
                               bool *out);
    bool fds_json_try_get_number(const FdsJsonValue *object, const char *key,
                                 f64 *out);
    bool fds_json_try_get_string(const FdsJsonValue *object, const char *key,
                                 SV *out);

    FdsJsonValue fds_json_value_clone(FdsJson *dst_doc,
                                      const FdsJsonValue *src);
    bool fds_json_equals(const FdsJsonValue *a, const FdsJsonValue *b);
    const char *fds_json_type_name(FdsJsonType type);

    void fds_json_append(SB *sb, const FdsJsonValue *value);
    void fds_json_append_pretty(SB *sb, const FdsJsonValue *value, s32 indent);
    SB fds_json_stringify(const FdsJsonValue *value);
    SB fds_json_stringify_pretty(const FdsJsonValue *value, s32 indent);
    char *fds_json_to_cstr(const FdsJsonValue *value);
    void fds_json_print(const FdsJsonValue *value);
    s32 fds_json_write_file(const char *filepath, const FdsJsonValue *value,
                            s32 pretty);

    static inline bool fds_json_is(const FdsJsonValue *v, FdsJsonType type)
    {
        return v && v->type == type;
    }

#ifdef __cplusplus
}
#endif

#endif