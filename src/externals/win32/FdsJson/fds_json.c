#include "fds_json.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fds_json_value_free(FdsJsonValue *value);

static void fds_json_da_grow(void **items, usize *count, usize *capacity,
                             usize elem_size)
{
    if (*count < *capacity)
        return;

    usize new_cap = 4;
    if (*capacity > 0)
    {
        if (*capacity > SIZE_MAX / 2)
            fds_log(FFATAL, "JSON container capacity overflow");
        new_cap = *capacity * 2;
    }

    if (elem_size > 0 && new_cap > SIZE_MAX / elem_size)
        fds_log(FFATAL, "JSON container allocation size overflow");

    void *p = FDS_REALLOC(*items, new_cap * elem_size);
    if (!p)
        fds_log(FFATAL, "Out of memory");

    *items = p;
    *capacity = new_cap;
}

static void fds_json_array_push_raw(FdsJsonArray *array, FdsJsonValue item)
{
    fds_json_da_grow((void **)&array->items, &array->count, &array->capacity,
                     sizeof(*array->items));
    array->items[array->count++] = item;
}

static void fds_json_object_push_raw(FdsJsonObject *object,
                                     FdsJsonMember member)
{
    fds_json_da_grow((void **)&object->items, &object->count, &object->capacity,
                     sizeof(*object->items));
    object->items[object->count++] = member;
}

static SV fds_json_intern(FdsJson *doc, const char *data, usize count)
{
    if (!data || count == 0)
        return sv_new();
    char *copy = growing_arena_strndup(&doc->arena, data, count);
    if (!copy)
        fds_log(FFATAL, "JSON arena out of memory");
    return sv_from_parts(copy, count);
}

static void fds_json_reset_error(FdsJson *doc)
{
    doc->ok = true;
    doc->error_line = 0;
    doc->error_col = 0;
    doc->error[0] = '\0';
}

FdsJson fds_json_new_cap(usize arena_bytes)
{
    FdsJson doc = zero;
    if (arena_bytes < 64)
        arena_bytes = 64;
    doc.arena = growing_arena_create(arena_bytes);
    doc.root = fds_json_null();
    fds_json_reset_error(&doc);
    return doc;
}

FdsJson fds_json_new(void)
{
    return fds_json_new_cap(FDS_JSON_ARENA_SIZE);
}

void fds_json_free(FdsJson *doc)
{
    if (!doc)
        return;
    fds_json_value_free(&doc->root);
    doc->root = fds_json_null();
    growing_arena_free(&doc->arena);
    fds_json_reset_error(doc);
}

FdsJsonValue fds_json_null(void)
{
    FdsJsonValue v = zero;
    v.type = FDS_JSON_NULL;
    return v;
}

FdsJsonValue fds_json_bool(bool value)
{
    FdsJsonValue v = zero;
    v.type = FDS_JSON_BOOL;
    v.as.boolean = value;
    return v;
}

FdsJsonValue fds_json_number(f64 value)
{
    FdsJsonValue v = zero;
    v.type = FDS_JSON_NUMBER;
    v.as.number = value;
    return v;
}

FdsJsonValue fds_json_string(FdsJson *doc, const char *cstr)
{
    FDS_ASSERT(doc != NULL, "doc != NULL");
    if (!cstr)
        return fds_json_string_sv(doc, sv_new());
    return fds_json_string_sv(doc, sv_from_cstr(cstr));
}

FdsJsonValue fds_json_string_sv(FdsJson *doc, SV sv)
{
    FDS_ASSERT(doc != NULL, "doc != NULL");
    FdsJsonValue v = zero;
    v.type = FDS_JSON_STRING;
    v.as.string = fds_json_intern(doc, sv.data, sv.count);
    return v;
}

FdsJsonValue fds_json_array(void)
{
    FdsJsonValue v = zero;
    v.type = FDS_JSON_ARRAY;
    return v;
}

FdsJsonValue fds_json_object(void)
{
    FdsJsonValue v = zero;
    v.type = FDS_JSON_OBJECT;
    return v;
}

static void fds_json_value_free(FdsJsonValue *value)
{
    if (!value)
        return;
    if (value->type == FDS_JSON_ARRAY)
    {
        for (usize i = 0; i < value->as.array.count; i++)
            fds_json_value_free(&value->as.array.items[i]);
        FDS_FREE(value->as.array.items);
        value->as.array.items = NULL;
        value->as.array.count = 0;
        value->as.array.capacity = 0;
    }
    else if (value->type == FDS_JSON_OBJECT)
    {
        for (usize i = 0; i < value->as.object.count; i++)
            fds_json_value_free(&value->as.object.items[i].value);
        FDS_FREE(value->as.object.items);
        value->as.object.items = NULL;
        value->as.object.count = 0;
        value->as.object.capacity = 0;
    }
    value->type = FDS_JSON_NULL;
}

void fds_json_array_push(FdsJsonValue *array, FdsJsonValue item)
{
    FDS_ASSERT(array != NULL, "array != NULL");
    FDS_ASSERT(array->type == FDS_JSON_ARRAY,
               "fds_json_array_push expects FDS_JSON_ARRAY");
    fds_json_array_push_raw(&array->as.array, item);
}

static FdsJsonMember *fds_json_object_find(FdsJsonObject *object, SV key)
{
    for (usize i = 0; i < object->count; i++)
    {
        if (sv_eq(object->items[i].key, key))
            return &object->items[i];
    }
    return NULL;
}

static void fds_json_object_put_interned(FdsJsonValue *object, SV interned_key,
                                         FdsJsonValue value)
{
    FdsJsonMember *existing =
        fds_json_object_find(&object->as.object, interned_key);
    if (existing)
    {
        fds_json_value_free(&existing->value);
        existing->value = value;
        return;
    }

    FdsJsonMember member = zero;
    member.key = interned_key;
    member.value = value;
    fds_json_object_push_raw(&object->as.object, member);
}

void fds_json_object_put_sv(FdsJson *doc, FdsJsonValue *object, SV key,
                            FdsJsonValue value)
{
    FDS_ASSERT(doc != NULL, "doc != NULL");
    FDS_ASSERT(object != NULL, "object != NULL");
    FDS_ASSERT(object->type == FDS_JSON_OBJECT,
               "fds_json_object_put expects FDS_JSON_OBJECT");

    FdsJsonMember *existing = fds_json_object_find(&object->as.object, key);
    if (existing)
    {
        fds_json_value_free(&existing->value);
        existing->value = value;
        return;
    }

    FdsJsonMember member = zero;
    member.key = fds_json_intern(doc, key.data, key.count);
    member.value = value;
    fds_json_object_push_raw(&object->as.object, member);
}

void fds_json_object_put(FdsJson *doc, FdsJsonValue *object, const char *key,
                         FdsJsonValue value)
{
    FDS_ASSERT(key != NULL, "key != NULL");
    fds_json_object_put_sv(doc, object, sv_from_cstr(key), value);
}

FdsJsonValue *fds_json_object_get(FdsJsonValue *object, const char *key)
{
    return (FdsJsonValue *)fds_json_object_get_c(object, key);
}

const FdsJsonValue *fds_json_object_get_c(const FdsJsonValue *object,
                                          const char *key)
{
    if (!object || object->type != FDS_JSON_OBJECT || !key)
        return NULL;
    SV want = sv_from_cstr(key);
    for (usize i = 0; i < object->as.object.count; i++)
    {
        const FdsJsonMember *it = &object->as.object.items[i];
        if (sv_eq(it->key, want))
            return &it->value;
    }
    return NULL;
}

FdsJsonValue *fds_json_array_at(FdsJsonValue *array, usize index)
{
    return (FdsJsonValue *)fds_json_array_at_c(array, index);
}

const FdsJsonValue *fds_json_array_at_c(const FdsJsonValue *array, usize index)
{
    if (!array || array->type != FDS_JSON_ARRAY || index >= array->as.array.count)
        return NULL;
    return &array->as.array.items[index];
}

bool fds_json_get_bool(const FdsJsonValue *object, const char *key,
                       bool default_val)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_BOOL)
        return default_val;
    return v->as.boolean;
}

f64 fds_json_get_number(const FdsJsonValue *object, const char *key,
                        f64 default_val)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_NUMBER)
        return default_val;
    return v->as.number;
}

SV fds_json_get_string(const FdsJsonValue *object, const char *key,
                       const char *default_val)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_STRING)
        return default_val ? sv_from_cstr(default_val) : sv_new();
    return v->as.string;
}

typedef struct
{
    FdsJson *doc;
    SV in;
    const char *start;
    s32 depth;
} FdsJsonParser;

static void fds_json_skip_ws(FdsJsonParser *p)
{
    while (p->in.count > 0)
    {
        char c = p->in.data[0];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
            break;
        sv_remove_prefix(&p->in, 1);
    }
}

static char fds_json_peek(const FdsJsonParser *p)
{
    return p->in.count ? p->in.data[0] : '\0';
}

static void fds_json_set_error(FdsJsonParser *p, const char *fmt, ...)
    FDS_PRINTF_FMT(2, 3);
static void fds_json_set_error(FdsJsonParser *p, const char *fmt, ...)
{
    if (!p->doc->ok)
        return;

    p->doc->ok = false;
    const char *cur = p->in.data ? p->in.data : p->start;
    usize line = 1;
    usize col = 1;
    if (p->start && cur >= p->start)
    {
        for (const char *c = p->start; c < cur; ++c)
        {
            if (*c == '\n')
            {
                line++;
                col = 1;
            }
            else
            {
                col++;
            }
        }
    }
    p->doc->error_line = line;
    p->doc->error_col = col;

    va_list args;
    va_start(args, fmt);
    fds_vsnprintf(p->doc->error, sizeof(p->doc->error), fmt, args);
    va_end(args);

    fds_log(FERROR, "JSON parse error at %zu:%zu: %s", line, col,
            p->doc->error);
}

static s32 fds_json_hex_nibble(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool fds_json_parse_hex4(FdsJsonParser *p, u32 *out)
{
    if (p->in.count < 4)
        return false;
    u32 cp = 0;
    for (s32 i = 0; i < 4; i++)
    {
        s32 n = fds_json_hex_nibble(p->in.data[i]);
        if (n < 0)
            return false;
        cp = (cp << 4) | (u32)n;
    }
    sv_remove_prefix(&p->in, 4);
    *out = cp;
    return true;
}

static void fds_json_utf8_append(SB *sb, u32 cp)
{
    char buf[4];
    usize n = 0;
    if (cp <= 0x7F)
    {
        buf[n++] = (char)cp;
    }
    else if (cp <= 0x7FF)
    {
        buf[n++] = (char)(0xC0 | (cp >> 6));
        buf[n++] = (char)(0x80 | (cp & 0x3F));
    }
    else if (cp <= 0xFFFF)
    {
        buf[n++] = (char)(0xE0 | (cp >> 12));
        buf[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        buf[n++] = (char)(0x80 | (cp & 0x3F));
    }
    else
    {
        buf[n++] = (char)(0xF0 | (cp >> 18));
        buf[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        buf[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        buf[n++] = (char)(0x80 | (cp & 0x3F));
    }
    sb_append_n(sb, buf, n);
}

static FdsJsonValue fds_json_parse_value(FdsJsonParser *p);

static FdsJsonValue fds_json_parse_string(FdsJsonParser *p)
{
    if (!sv_consume_char(&p->in, '"'))
    {
        fds_json_set_error(p, "expected string");
        return fds_json_null();
    }

    // Fast path: scan contiguous unescaped bytes; if closing '"' is hit
    // before any '\', intern directly without creating a temporary SB.
    const char *raw_start = p->in.data;
    usize i = 0;
    while (i < p->in.count)
    {
        unsigned char c = (unsigned char)raw_start[i];
        if (c == '"')
        {
            SV slice = sv_from_parts(raw_start, i);
            sv_remove_prefix(&p->in, i + 1);
            return fds_json_string_sv(p->doc, slice);
        }
        if (c == '\\')
            break;
        if (c < 0x20)
        {
            sv_remove_prefix(&p->in, i + 1);
            fds_json_set_error(p, "unescaped control character in string");
            return fds_json_null();
        }
        i++;
    }

    if (i >= p->in.count)
    {
        sv_remove_prefix(&p->in, p->in.count);
        fds_json_set_error(p, "unterminated string");
        return fds_json_null();
    }

    // Slow path: string contains escape sequences.
    SB sb = sb_new();
    if (i > 0)
        sb_append_n(&sb, raw_start, i);
    sv_remove_prefix(&p->in, i);

    while (p->in.count > 0)
    {
        const char *run_start = p->in.data;
        usize run_len = 0;
        while (run_len < p->in.count)
        {
            unsigned char rc = (unsigned char)run_start[run_len];
            if (rc == '"' || rc == '\\' || rc < 0x20)
                break;
            run_len++;
        }
        if (run_len > 0)
        {
            sb_append_n(&sb, run_start, run_len);
            sv_remove_prefix(&p->in, run_len);
        }
        if (p->in.count == 0)
            break;

        unsigned char c = (unsigned char)p->in.data[0];
        sv_remove_prefix(&p->in, 1);

        if (c == '"')
        {
            FdsJsonValue v = fds_json_string_sv(p->doc, sb_to_sv(&sb));
            sb_free(&sb);
            return v;
        }
        if (c == '\\')
        {
            if (p->in.count == 0)
            {
                fds_json_set_error(p, "unterminated string escape");
                sb_free(&sb);
                return fds_json_null();
            }
            char e = p->in.data[0];
            sv_remove_prefix(&p->in, 1);
            switch (e)
            {
            case '"':
            case '\\':
            case '/':
                sb_append_char(&sb, e);
                break;
            case 'b':
                sb_append_char(&sb, '\b');
                break;
            case 'f':
                sb_append_char(&sb, '\f');
                break;
            case 'n':
                sb_append_char(&sb, '\n');
                break;
            case 'r':
                sb_append_char(&sb, '\r');
                break;
            case 't':
                sb_append_char(&sb, '\t');
                break;
            case 'u':
            {
                u32 cp = 0;
                if (!fds_json_parse_hex4(p, &cp))
                {
                    fds_json_set_error(p, "invalid \\u escape");
                    sb_free(&sb);
                    return fds_json_null();
                }
                if (cp >= 0xD800 && cp <= 0xDBFF)
                {
                    if (p->in.count < 6 || p->in.data[0] != '\\' ||
                        p->in.data[1] != 'u')
                    {
                        fds_json_set_error(
                            p, "expected low surrogate after high surrogate");
                        sb_free(&sb);
                        return fds_json_null();
                    }
                    sv_remove_prefix(&p->in, 2);
                    u32 low = 0;
                    if (!fds_json_parse_hex4(p, &low) || low < 0xDC00 ||
                        low > 0xDFFF)
                    {
                        fds_json_set_error(p, "invalid low surrogate");
                        sb_free(&sb);
                        return fds_json_null();
                    }
                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                }
                else if (cp >= 0xDC00 && cp <= 0xDFFF)
                {
                    fds_json_set_error(p, "lone low surrogate");
                    sb_free(&sb);
                    return fds_json_null();
                }
                fds_json_utf8_append(&sb, cp);
                break;
            }
            default:
                fds_json_set_error(p, "invalid escape \\%c", e);
                sb_free(&sb);
                return fds_json_null();
            }
            continue;
        }
        fds_json_set_error(p, "unescaped control character in string");
        sb_free(&sb);
        return fds_json_null();
    }

    fds_json_set_error(p, "unterminated string");
    sb_free(&sb);
    return fds_json_null();
}

static bool fds_json_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static FdsJsonValue fds_json_parse_number(FdsJsonParser *p)
{
    SV start = p->in;
    sv_consume_char(&p->in, '-');

    if (p->in.count == 0 || !fds_json_is_digit(fds_json_peek(p)))
    {
        fds_json_set_error(p, "invalid number");
        return fds_json_null();
    }

    if (fds_json_peek(p) == '0')
    {
        sv_remove_prefix(&p->in, 1);
        if (p->in.count && fds_json_is_digit(fds_json_peek(p)))
        {
            fds_json_set_error(p, "leading zeros are not allowed");
            return fds_json_null();
        }
    }
    else
    {
        while (p->in.count && fds_json_is_digit(fds_json_peek(p)))
            sv_remove_prefix(&p->in, 1);
    }

    if (sv_consume_char(&p->in, '.'))
    {
        if (p->in.count == 0 || !fds_json_is_digit(fds_json_peek(p)))
        {
            fds_json_set_error(p, "expected digit after decimal point");
            return fds_json_null();
        }
        while (p->in.count && fds_json_is_digit(fds_json_peek(p)))
            sv_remove_prefix(&p->in, 1);
    }

    char exp = fds_json_peek(p);
    if (exp == 'e' || exp == 'E')
    {
        sv_remove_prefix(&p->in, 1);
        if (fds_json_peek(p) == '+' || fds_json_peek(p) == '-')
            sv_remove_prefix(&p->in, 1);
        if (p->in.count == 0 || !fds_json_is_digit(fds_json_peek(p)))
        {
            fds_json_set_error(p, "expected digit in exponent");
            return fds_json_null();
        }
        while (p->in.count && fds_json_is_digit(fds_json_peek(p)))
            sv_remove_prefix(&p->in, 1);
    }

    usize len = (usize)(p->in.data - start.data);
    char stack_buf[64];
    char *tmp = stack_buf;
    bool heap_tmp = false;
    if (len >= sizeof(stack_buf))
    {
        tmp = sv_to_cstr(sv_from_parts(start.data, len));
        if (!tmp)
        {
            fds_json_set_error(p, "out of memory parsing number");
            return fds_json_null();
        }
        heap_tmp = true;
    }
    else
    {
        memcpy(stack_buf, start.data, len);
        stack_buf[len] = '\0';
    }

    char *end = NULL;
    errno = 0;
    f64 num = strtod(tmp, &end);
    bool bad = (end == tmp || *end != '\0' || errno == ERANGE || !isfinite(num));
    if (heap_tmp)
        FDS_FREE(tmp);
    if (bad)
    {
        fds_json_set_error(p, "number out of range");
        return fds_json_null();
    }
    return fds_json_number(num);
}

static FdsJsonValue fds_json_parse_array(FdsJsonParser *p)
{
    if (!sv_consume_char(&p->in, '['))
    {
        fds_json_set_error(p, "expected '['");
        return fds_json_null();
    }

    FdsJsonValue arr = fds_json_array();
    fds_json_skip_ws(p);
    if (sv_consume_char(&p->in, ']'))
        return arr;

    for (;;)
    {
        FdsJsonValue item = fds_json_parse_value(p);
        if (!p->doc->ok)
        {
            fds_json_value_free(&item);
            fds_json_value_free(&arr);
            return fds_json_null();
        }
        fds_json_array_push(&arr, item);
        fds_json_skip_ws(p);
        if (sv_consume_char(&p->in, ']'))
            return arr;
        if (!sv_consume_char(&p->in, ','))
        {
            fds_json_set_error(p, "expected ',' or ']' in array");
            fds_json_value_free(&arr);
            return fds_json_null();
        }
        fds_json_skip_ws(p);
    }
}

static FdsJsonValue fds_json_parse_object(FdsJsonParser *p)
{
    if (!sv_consume_char(&p->in, '{'))
    {
        fds_json_set_error(p, "expected '{'");
        return fds_json_null();
    }

    FdsJsonValue obj = fds_json_object();
    fds_json_skip_ws(p);
    if (sv_consume_char(&p->in, '}'))
        return obj;

    for (;;)
    {
        fds_json_skip_ws(p);
        if (fds_json_peek(p) != '"')
        {
            fds_json_set_error(p, "expected object key");
            fds_json_value_free(&obj);
            return fds_json_null();
        }
        FdsJsonValue key = fds_json_parse_string(p);
        if (!p->doc->ok)
        {
            fds_json_value_free(&key);
            fds_json_value_free(&obj);
            return fds_json_null();
        }
        fds_json_skip_ws(p);
        if (!sv_consume_char(&p->in, ':'))
        {
            fds_json_set_error(p, "expected ':' after object key");
            fds_json_value_free(&key);
            fds_json_value_free(&obj);
            return fds_json_null();
        }
        FdsJsonValue val = fds_json_parse_value(p);
        if (!p->doc->ok)
        {
            fds_json_value_free(&key);
            fds_json_value_free(&val);
            fds_json_value_free(&obj);
            return fds_json_null();
        }
        // key.as.string is already interned in p->doc->arena; store directly
        // without copying a second time.
        fds_json_object_put_interned(&obj, key.as.string, val);
        fds_json_skip_ws(p);
        if (sv_consume_char(&p->in, '}'))
            return obj;
        if (!sv_consume_char(&p->in, ','))
        {
            fds_json_set_error(p, "expected ',' or '}' in object");
            fds_json_value_free(&obj);
            return fds_json_null();
        }
        fds_json_skip_ws(p);
    }
}

static FdsJsonValue fds_json_parse_value(FdsJsonParser *p)
{
    fds_json_skip_ws(p);
    if (!p->doc->ok)
        return fds_json_null();
    if (p->depth >= FDS_JSON_MAX_DEPTH)
    {
        fds_json_set_error(p, "maximum nesting depth exceeded");
        return fds_json_null();
    }

    char c = fds_json_peek(p);
    if (c == '\0')
    {
        fds_json_set_error(p, "unexpected end of input");
        return fds_json_null();
    }

    p->depth++;
    FdsJsonValue result = fds_json_null();
    if (c == 'n')
    {
        if (!sv_consume(&p->in, sv_from_cstr("null")))
            fds_json_set_error(p, "expected 'null'");
        else
            result = fds_json_null();
    }
    else if (c == 't')
    {
        if (!sv_consume(&p->in, sv_from_cstr("true")))
            fds_json_set_error(p, "expected 'true'");
        else
            result = fds_json_bool(true);
    }
    else if (c == 'f')
    {
        if (!sv_consume(&p->in, sv_from_cstr("false")))
            fds_json_set_error(p, "expected 'false'");
        else
            result = fds_json_bool(false);
    }
    else if (c == '"')
    {
        result = fds_json_parse_string(p);
    }
    else if (c == '{')
    {
        result = fds_json_parse_object(p);
    }
    else if (c == '[')
    {
        result = fds_json_parse_array(p);
    }
    else if (c == '-' || fds_json_is_digit(c))
    {
        result = fds_json_parse_number(p);
    }
    else
    {
        fds_json_set_error(p, "unexpected character '%c'", c);
    }
    p->depth--;
    return result;
}

static void fds_json_parse_into(FdsJson *doc, SV content)
{
    if (content.count >= 3 &&
        (unsigned char)content.data[0] == 0xEF &&
        (unsigned char)content.data[1] == 0xBB &&
        (unsigned char)content.data[2] == 0xBF)
    {
        sv_remove_prefix(&content, 3);
    }

    FdsJsonParser p = zero;
    p.doc = doc;
    p.in = content;
    p.start = content.data;
    p.depth = 0;

    doc->root = fds_json_parse_value(&p);
    if (!doc->ok)
    {
        fds_json_value_free(&doc->root);
        doc->root = fds_json_null();
        return;
    }

    fds_json_skip_ws(&p);
    if (p.in.count > 0)
    {
        fds_json_set_error(&p, "trailing data after JSON value");
        fds_json_value_free(&doc->root);
        doc->root = fds_json_null();
    }
}

static usize fds_json_calc_arena_cap(usize content_len)
{
    if (content_len > SIZE_MAX - FDS_JSON_ARENA_SIZE)
        fds_log(FFATAL, "JSON arena size overflow");
    return content_len + FDS_JSON_ARENA_SIZE;
}

FdsJson fds_json_parse_sv(SV content)
{
    FdsJson doc = fds_json_new_cap(fds_json_calc_arena_cap(content.count));
    fds_json_parse_into(&doc, content);
    return doc;
}

FdsJson fds_json_parse_cstr(const char *text)
{
    FDS_ASSERT(text != NULL, "text != NULL");
    return fds_json_parse_sv(sv_from_cstr(text));
}

FdsJson fds_json_parse_sb(const SB *content)
{
    FDS_ASSERT(content != NULL, "content != NULL");
    return fds_json_parse_sv(sb_to_sv(content));
}

FdsJson fds_json_parse(const char *filepath)
{
    FDS_ASSERT(filepath != NULL, "filepath != NULL");
    usize file_size = fds_get_file_size(filepath);
    if (file_size == (usize)-1)
    {
        FdsJson doc = fds_json_new();
        doc.ok = false;
        fds_snprintf(doc.error, sizeof(doc.error), "cannot read file %s",
                     filepath);
        fds_log(FERROR, "%s", doc.error);
        return doc;
    }

    if (file_size == SIZE_MAX)
    {
        FdsJson doc = fds_json_new();
        doc.ok = false;
        fds_snprintf(doc.error, sizeof(doc.error), "file too large %s",
                     filepath);
        fds_log(FERROR, "%s", doc.error);
        return doc;
    }

    FdsJson doc = fds_json_new_cap(fds_json_calc_arena_cap(file_size));
    FILE *fp = fopen(filepath, "rb");
    if (!fp)
    {
        doc.ok = false;
        fds_snprintf(doc.error, sizeof(doc.error), "cannot read file %s",
                     filepath);
        fds_log(FERROR, "%s", doc.error);
        return doc;
    }

    char *buf = (char *)growing_arena_alloc(&doc.arena, file_size + 1);
    if (!buf)
    {
        fclose(fp);
        doc.ok = false;
        fds_snprintf(doc.error, sizeof(doc.error),
                     "out of memory reading file %s", filepath);
        fds_log(FERROR, "%s", doc.error);
        return doc;
    }

    usize nread = file_size > 0 ? fread(buf, 1, file_size, fp) : 0;
    bool read_err = ferror(fp) != 0;
    fclose(fp);
    if (read_err)
    {
        doc.ok = false;
        fds_snprintf(doc.error, sizeof(doc.error), "cannot read file %s",
                     filepath);
        fds_log(FERROR, "%s", doc.error);
        return doc;
    }
    buf[nread] = '\0';

    fds_json_parse_into(&doc, sv_from_parts(buf, nread));
    return doc;
}

static void fds_json_append_indent(SB *sb, s32 indent, s32 level)
{
    s32 n = indent * level;
    for (s32 i = 0; i < n; i++)
        sb_append_char(sb, ' ');
}

static void fds_json_append_escaped(SB *sb, SV sv)
{
    sb_append_char(sb, '"');
    usize i = 0;
    while (i < sv.count)
    {
        usize run = i;
        while (run < sv.count)
        {
            unsigned char rc = (unsigned char)sv.data[run];
            if (rc == '"' || rc == '\\' || rc < 0x20)
                break;
            run++;
        }
        if (run > i)
        {
            sb_append_n(sb, sv.data + i, run - i);
            i = run;
        }
        if (i >= sv.count)
            break;

        unsigned char c = (unsigned char)sv.data[i++];
        switch (c)
        {
        case '"':
            sb_append(sb, "\\\"");
            break;
        case '\\':
            sb_append(sb, "\\\\");
            break;
        case '\b':
            sb_append(sb, "\\b");
            break;
        case '\f':
            sb_append(sb, "\\f");
            break;
        case '\n':
            sb_append(sb, "\\n");
            break;
        case '\r':
            sb_append(sb, "\\r");
            break;
        case '\t':
            sb_append(sb, "\\t");
            break;
        default:
            sb_appendf(sb, "\\u%04x", (unsigned int)c);
            break;
        }
    }
    sb_append_char(sb, '"');
}

static void fds_json_append_impl(SB *sb, const FdsJsonValue *value, s32 indent,
                                 s32 level)
{
    if (!value)
    {
        sb_append(sb, "null");
        return;
    }

    switch (value->type)
    {
    case FDS_JSON_NULL:
        sb_append(sb, "null");
        break;
    case FDS_JSON_BOOL:
        sb_append(sb, value->as.boolean ? "true" : "false");
        break;
    case FDS_JSON_NUMBER:
        if (!isfinite(value->as.number))
        {
            sb_append(sb, "null");
            break;
        }
        {
            f64 n = value->as.number;
            if (n == (f64)(s64)n && n >= (f64)INT64_MIN && n <= (f64)INT64_MAX)
                sb_appendf(sb, "%lld", (long long)(s64)n);
            else
                sb_appendf(sb, "%.17g", n);
        }
        break;
    case FDS_JSON_STRING:
        fds_json_append_escaped(sb, value->as.string);
        break;
    case FDS_JSON_ARRAY:
        sb_append_char(sb, '[');
        if (value->as.array.count == 0)
        {
            sb_append_char(sb, ']');
            break;
        }
        for (usize i = 0; i < value->as.array.count; i++)
        {
            if (indent > 0)
            {
                sb_append_char(sb, '\n');
                fds_json_append_indent(sb, indent, level + 1);
            }
            fds_json_append_impl(sb, &value->as.array.items[i], indent,
                                 level + 1);
            if (i + 1 < value->as.array.count)
                sb_append_char(sb, ',');
        }
        if (indent > 0)
        {
            sb_append_char(sb, '\n');
            fds_json_append_indent(sb, indent, level);
        }
        sb_append_char(sb, ']');
        break;
    case FDS_JSON_OBJECT:
        sb_append_char(sb, '{');
        if (value->as.object.count == 0)
        {
            sb_append_char(sb, '}');
            break;
        }
        for (usize i = 0; i < value->as.object.count; i++)
        {
            if (indent > 0)
            {
                sb_append_char(sb, '\n');
                fds_json_append_indent(sb, indent, level + 1);
            }
            fds_json_append_escaped(sb, value->as.object.items[i].key);
            sb_append(sb, indent > 0 ? ": " : ":");
            fds_json_append_impl(sb, &value->as.object.items[i].value, indent,
                                 level + 1);
            if (i + 1 < value->as.object.count)
                sb_append_char(sb, ',');
        }
        if (indent > 0)
        {
            sb_append_char(sb, '\n');
            fds_json_append_indent(sb, indent, level);
        }
        sb_append_char(sb, '}');
        break;
    }
}

void fds_json_append(SB *sb, const FdsJsonValue *value)
{
    FDS_ASSERT(sb != NULL, "sb != NULL");
    fds_json_append_impl(sb, value, 0, 0);
}

void fds_json_append_pretty(SB *sb, const FdsJsonValue *value, s32 indent)
{
    FDS_ASSERT(sb != NULL, "sb != NULL");
    if (indent <= 0)
        indent = FDS_JSON_PRETTY_INDENT;
    fds_json_append_impl(sb, value, indent, 0);
}

SB fds_json_stringify(const FdsJsonValue *value)
{
    SB sb = sb_new();
    fds_json_append(&sb, value);
    return sb;
}

SB fds_json_stringify_pretty(const FdsJsonValue *value, s32 indent)
{
    SB sb = sb_new();
    fds_json_append_pretty(&sb, value, indent);
    return sb;
}

char *fds_json_to_cstr(const FdsJsonValue *value)
{
    SB sb = fds_json_stringify(value);
    char *out = sb_to_cstr(&sb);
    if (!out)
    {
        sb_free(&sb);
        return NULL;
    }
    return out;
}

void fds_json_print(const FdsJsonValue *value)
{
    SB sb = fds_json_stringify_pretty(value, FDS_JSON_PRETTY_INDENT);
    SV sv = sb_to_sv(&sb);
    fds_printf(SV_FMT "\n", SV_ARGS(sv));
    sb_free(&sb);
}

s32 fds_json_write_file(const char *filepath, const FdsJsonValue *value,
                        s32 pretty)
{
    SB sb = pretty ? fds_json_stringify_pretty(value, pretty)
                   : fds_json_stringify(value);
    s32 rc = fds_file_write_sb(filepath, &sb);
    sb_free(&sb);
    return rc;
}