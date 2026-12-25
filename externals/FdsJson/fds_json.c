#include "fds_json.h"

#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fds_json_value_free(FdsJsonValue *value);

/* =========================================================================
 * Options & Type Names
 * ========================================================================= */

FdsJsonOptions fds_json_default_options(void)
{
    FdsJsonOptions opts = zero;
    opts.allow_comments = false;
    opts.allow_trailing_commas = false;
    opts.allow_duplicates = false;
    opts.in_situ = false;
    opts.validate_utf8 = true;
    return opts;
}

const char *fds_json_type_name(FdsJsonType type)
{
    switch (type)
    {
    case FDS_JSON_NULL:
        return "null";
    case FDS_JSON_BOOL:
        return "bool";
    case FDS_JSON_NUMBER:
        return "number";
    case FDS_JSON_STRING:
        return "string";
    case FDS_JSON_ARRAY:
        return "array";
    case FDS_JSON_OBJECT:
        return "object";
    default:
        return "unknown";
    }
}

/* =========================================================================
 * Dynamic Array & Object Hash Index
 * ========================================================================= */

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

static u64 fds_json_hash_sv(SV key)
{
    /* FNV-1a 64-bit */
    u64 h = 14695981039346656037ULL;
    for (usize i = 0; i < key.count; i++)
    {
        h ^= (unsigned char)key.data[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void fds_json_object_hash_rebuild(FdsJsonObject *object, usize new_cap)
{
    usize cap = 64;
    while (cap < new_cap)
    {
        if (cap > SIZE_MAX / 2)
            fds_log(FFATAL, "JSON hash capacity overflow");
        cap *= 2;
    }

    usize *slots = (usize *)FDS_MALLOC(cap * sizeof(usize));
    if (!slots)
        fds_log(FFATAL, "Out of memory");
    memset(slots, 0, cap * sizeof(usize));

    usize mask = cap - 1;
    for (usize i = 0; i < object->count; i++)
    {
        usize idx = (usize)(fds_json_hash_sv(object->items[i].key) & mask);
        while (slots[idx] != 0)
            idx = (idx + 1) & mask;
        slots[idx] = i + 1;
    }

    FDS_FREE(object->hash_slots);
    object->hash_slots = slots;
    object->hash_cap = cap;
}

static void fds_json_object_hash_insert(FdsJsonObject *object, SV key,
                                        usize item_index)
{
    if (!object->hash_slots)
        return;

    /* Rebuild if load exceeds ~70% */
    if ((object->count + 1) * 10 >= object->hash_cap * 7)
    {
        fds_json_object_hash_rebuild(object, object->hash_cap * 2);
        return;
    }

    usize mask = object->hash_cap - 1;
    usize idx = (usize)(fds_json_hash_sv(key) & mask);
    usize first_tombstone = SIZE_MAX;
    while (object->hash_slots[idx] != 0)
    {
        usize slot = object->hash_slots[idx];
        if (slot == SIZE_MAX)
        {
            if (first_tombstone == SIZE_MAX)
                first_tombstone = idx;
        }
        else if (sv_eq(object->items[slot - 1].key, key))
        {
            object->hash_slots[idx] = item_index + 1;
            return;
        }
        idx = (idx + 1) & mask;
    }
    if (first_tombstone != SIZE_MAX)
        idx = first_tombstone;
    object->hash_slots[idx] = item_index + 1;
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
    usize new_idx = object->count;
    fds_json_da_grow((void **)&object->items, &object->count, &object->capacity,
                     sizeof(*object->items));
    object->items[object->count++] = member;

    if (!object->hash_slots && object->count > FDS_JSON_OBJECT_HASH_THRESHOLD)
    {
        fds_json_object_hash_rebuild(object, object->count * 2);
    }
    else if (object->hash_slots)
    {
        fds_json_object_hash_insert(object, member.key, new_idx);
    }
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

/* =========================================================================
 * Lifecycle & Constructors
 * ========================================================================= */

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

    /* Iterative free to avoid call-stack overflow on very deep trees */
    if (value->type != FDS_JSON_ARRAY && value->type != FDS_JSON_OBJECT)
    {
        value->type = FDS_JSON_NULL;
        return;
    }

    FdsJsonValue *stack = NULL;
    usize stack_count = 0;
    usize stack_cap = 0;

    fds_json_da_grow((void **)&stack, &stack_count, &stack_cap, sizeof(*stack));
    stack[stack_count++] = *value;
    value->type = FDS_JSON_NULL;
    value->as.object.items = NULL;
    value->as.object.count = 0;
    value->as.object.capacity = 0;
    value->as.object.hash_slots = NULL;
    value->as.object.hash_cap = 0;

    while (stack_count > 0)
    {
        FdsJsonValue cur = stack[--stack_count];
        if (cur.type == FDS_JSON_ARRAY)
        {
            for (usize i = 0; i < cur.as.array.count; i++)
            {
                FdsJsonValue *child = &cur.as.array.items[i];
                if (child->type == FDS_JSON_ARRAY ||
                    child->type == FDS_JSON_OBJECT)
                {
                    fds_json_da_grow((void **)&stack, &stack_count, &stack_cap,
                                     sizeof(*stack));
                    stack[stack_count++] = *child;
                }
            }
            FDS_FREE(cur.as.array.items);
        }
        else if (cur.type == FDS_JSON_OBJECT)
        {
            for (usize i = 0; i < cur.as.object.count; i++)
            {
                FdsJsonValue *child = &cur.as.object.items[i].value;
                if (child->type == FDS_JSON_ARRAY ||
                    child->type == FDS_JSON_OBJECT)
                {
                    fds_json_da_grow((void **)&stack, &stack_count, &stack_cap,
                                     sizeof(*stack));
                    stack[stack_count++] = *child;
                }
            }
            FDS_FREE(cur.as.object.hash_slots);
            FDS_FREE(cur.as.object.items);
        }
    }

    FDS_FREE(stack);
}

/* =========================================================================
 * Array & Object Operations
 * ========================================================================= */

void fds_json_array_push(FdsJsonValue *array, FdsJsonValue item)
{
    FDS_ASSERT(array != NULL, "array != NULL");
    FDS_ASSERT(array->type == FDS_JSON_ARRAY,
               "fds_json_array_push expects FDS_JSON_ARRAY");
    fds_json_array_push_raw(&array->as.array, item);
}

bool fds_json_array_remove(FdsJsonValue *array, usize index)
{
    if (!array || array->type != FDS_JSON_ARRAY || index >= array->as.array.count)
        return false;
    fds_json_value_free(&array->as.array.items[index]);
    if (index + 1 < array->as.array.count)
    {
        memmove(&array->as.array.items[index],
                &array->as.array.items[index + 1],
                (array->as.array.count - index - 1) * sizeof(FdsJsonValue));
    }
    array->as.array.count--;
    return true;
}

static FdsJsonMember *fds_json_object_find_sv(const FdsJsonObject *object,
                                              SV key)
{
    if (object->hash_slots && object->hash_cap > 0)
    {
        usize mask = object->hash_cap - 1;
        usize idx = (usize)(fds_json_hash_sv(key) & mask);
        while (object->hash_slots[idx] != 0)
        {
            usize slot = object->hash_slots[idx];
            if (slot != SIZE_MAX)
            {
                FdsJsonMember *m = &object->items[slot - 1];
                if (sv_eq(m->key, key))
                    return m;
            }
            idx = (idx + 1) & mask;
        }
        return NULL;
    }

    for (usize i = 0; i < object->count; i++)
    {
        if (sv_eq(object->items[i].key, key))
            return &object->items[i];
    }
    return NULL;
}

static void fds_json_object_put_interned(FdsJsonValue *object, SV interned_key,
                                         FdsJsonValue value,
                                         bool allow_duplicates)
{
    if (!allow_duplicates)
    {
        FdsJsonMember *existing =
            fds_json_object_find_sv(&object->as.object, interned_key);
        if (existing)
        {
            fds_json_value_free(&existing->value);
            existing->value = value;
            return;
        }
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

    FdsJsonMember *existing = fds_json_object_find_sv(&object->as.object, key);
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

bool fds_json_object_has(const FdsJsonValue *object, const char *key)
{
    return fds_json_object_get_c(object, key) != NULL;
}

bool fds_json_object_remove(FdsJsonValue *object, const char *key)
{
    if (!object || object->type != FDS_JSON_OBJECT || !key)
        return false;
    SV want = sv_from_cstr(key);
    FdsJsonObject *obj = &object->as.object;

    usize found_idx = SIZE_MAX;
    if (obj->hash_slots && obj->hash_cap > 0)
    {
        usize mask = obj->hash_cap - 1;
        usize hidx = (usize)(fds_json_hash_sv(want) & mask);
        while (obj->hash_slots[hidx] != 0)
        {
            usize slot = obj->hash_slots[hidx];
            if (slot != SIZE_MAX && sv_eq(obj->items[slot - 1].key, want))
            {
                found_idx = slot - 1;
                break;
            }
            hidx = (hidx + 1) & mask;
        }
    }
    else
    {
        for (usize i = 0; i < obj->count; i++)
        {
            if (sv_eq(obj->items[i].key, want))
            {
                found_idx = i;
                break;
            }
        }
    }

    if (found_idx == SIZE_MAX)
        return false;

    fds_json_value_free(&obj->items[found_idx].value);
    if (found_idx + 1 < obj->count)
    {
        memmove(&obj->items[found_idx], &obj->items[found_idx + 1],
                (obj->count - found_idx - 1) * sizeof(FdsJsonMember));
    }
    obj->count--;

    if (obj->hash_slots)
    {
        if (obj->count <= FDS_JSON_OBJECT_HASH_THRESHOLD / 2)
        {
            FDS_FREE(obj->hash_slots);
            obj->hash_slots = NULL;
            obj->hash_cap = 0;
        }
        else
        {
            fds_json_object_hash_rebuild(obj, obj->count * 2);
        }
    }
    return true;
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
    FdsJsonMember *m =
        fds_json_object_find_sv(&object->as.object, sv_from_cstr(key));
    return m ? &m->value : NULL;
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

/* =========================================================================
 * JSON Pointer (RFC 6901)
 * ========================================================================= */

const FdsJsonValue *fds_json_at_c(const FdsJsonValue *root, const char *pointer)
{
    if (!root || !pointer)
        return NULL;
    if (pointer[0] == '\0')
        return root;
    if (pointer[0] != '/')
        return NULL;

    const FdsJsonValue *cur = root;
    const char *p = pointer;
    while (*p == '/')
    {
        p++; /* skip '/' */
        const char *seg_start = p;
        while (*p != '\0' && *p != '/')
            p++;
        usize seg_len = (usize)(p - seg_start);

        /* Decode ~1 -> '/' and ~0 -> '~' */
        bool has_tilde = false;
        for (usize i = 0; i < seg_len; i++)
        {
            if (seg_start[i] == '~')
            {
                has_tilde = true;
                break;
            }
        }

        char stack_key[128];
        char *key_buf = stack_key;
        bool heap_key = false;
        usize key_len = 0;

        if (!has_tilde)
        {
            key_buf = (char *)seg_start;
            key_len = seg_len;
        }
        else
        {
            if (seg_len >= sizeof(stack_key))
            {
                key_buf = (char *)FDS_MALLOC(seg_len + 1);
                if (!key_buf)
                    return NULL;
                heap_key = true;
            }
            for (usize i = 0; i < seg_len; i++)
            {
                if (seg_start[i] == '~')
                {
                    if (i + 1 >= seg_len)
                    {
                        if (heap_key)
                            FDS_FREE(key_buf);
                        return NULL;
                    }
                    char next = seg_start[++i];
                    if (next == '0')
                        key_buf[key_len++] = '~';
                    else if (next == '1')
                        key_buf[key_len++] = '/';
                    else
                    {
                        if (heap_key)
                            FDS_FREE(key_buf);
                        return NULL;
                    }
                }
                else
                {
                    key_buf[key_len++] = seg_start[i];
                }
            }
            key_buf[key_len] = '\0';
        }

        if (cur->type == FDS_JSON_OBJECT)
        {
            FdsJsonMember *m = fds_json_object_find_sv(
                &cur->as.object, sv_from_parts(key_buf, key_len));
            cur = m ? &m->value : NULL;
        }
        else if (cur->type == FDS_JSON_ARRAY)
        {
            /* RFC 6901 array index: "0" or [1-9][0-9]* */
            if (key_len == 0 || (key_len > 1 && key_buf[0] == '0'))
            {
                cur = NULL;
            }
            else
            {
                usize idx = 0;
                bool ok = true;
                for (usize i = 0; i < key_len; i++)
                {
                    unsigned char c = (unsigned char)key_buf[i];
                    if (c < '0' || c > '9')
                    {
                        ok = false;
                        break;
                    }
                    usize d = (usize)(c - '0');
                    if (idx > (SIZE_MAX - d) / 10)
                    {
                        ok = false;
                        break;
                    }
                    idx = idx * 10 + d;
                }
                cur = ok ? fds_json_array_at_c(cur, idx) : NULL;
            }
        }
        else
        {
            cur = NULL;
        }

        if (heap_key)
            FDS_FREE(key_buf);
        if (!cur)
            return NULL;
    }

    return cur;
}

FdsJsonValue *fds_json_at(FdsJsonValue *root, const char *pointer)
{
    return (FdsJsonValue *)fds_json_at_c(root, pointer);
}

/* =========================================================================
 * Getters (default-returning & strict try-getters)
 * ========================================================================= */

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

bool fds_json_try_get_bool(const FdsJsonValue *object, const char *key,
                           bool *out)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_BOOL)
        return false;
    if (out)
        *out = v->as.boolean;
    return true;
}

bool fds_json_try_get_number(const FdsJsonValue *object, const char *key,
                             f64 *out)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_NUMBER)
        return false;
    if (out)
        *out = v->as.number;
    return true;
}

bool fds_json_try_get_string(const FdsJsonValue *object, const char *key,
                             SV *out)
{
    const FdsJsonValue *v = fds_json_object_get_c(object, key);
    if (!v || v->type != FDS_JSON_STRING)
        return false;
    if (out)
        *out = v->as.string;
    return true;
}

/* =========================================================================
 * Clone & Deep Equality (iterative)
 * ========================================================================= */

FdsJsonValue fds_json_value_clone(FdsJson *dst_doc, const FdsJsonValue *src)
{
    FDS_ASSERT(dst_doc != NULL, "dst_doc != NULL");
    if (!src)
        return fds_json_null();

    switch (src->type)
    {
    case FDS_JSON_NULL:
        return fds_json_null();
    case FDS_JSON_BOOL:
        return fds_json_bool(src->as.boolean);
    case FDS_JSON_NUMBER:
        return fds_json_number(src->as.number);
    case FDS_JSON_STRING:
        return fds_json_string_sv(dst_doc, src->as.string);
    case FDS_JSON_ARRAY:
    {
        FdsJsonValue out = fds_json_array();
        for (usize i = 0; i < src->as.array.count; i++)
        {
            fds_json_array_push(
                &out, fds_json_value_clone(dst_doc, &src->as.array.items[i]));
        }
        return out;
    }
    case FDS_JSON_OBJECT:
    {
        FdsJsonValue out = fds_json_object();
        for (usize i = 0; i < src->as.object.count; i++)
        {
            SV key = fds_json_intern(dst_doc, src->as.object.items[i].key.data,
                                     src->as.object.items[i].key.count);
            FdsJsonValue val =
                fds_json_value_clone(dst_doc, &src->as.object.items[i].value);
            fds_json_object_put_interned(&out, key, val, false);
        }
        return out;
    }
    }
    return fds_json_null();
}

bool fds_json_equals(const FdsJsonValue *a, const FdsJsonValue *b)
{
    if (a == b)
        return true;
    if (!a || !b || a->type != b->type)
        return false;

    switch (a->type)
    {
    case FDS_JSON_NULL:
        return true;
    case FDS_JSON_BOOL:
        return a->as.boolean == b->as.boolean;
    case FDS_JSON_NUMBER:
        if (isnan(a->as.number) && isnan(b->as.number))
            return true;
        return a->as.number == b->as.number;
    case FDS_JSON_STRING:
        return sv_eq(a->as.string, b->as.string);
    case FDS_JSON_ARRAY:
        if (a->as.array.count != b->as.array.count)
            return false;
        for (usize i = 0; i < a->as.array.count; i++)
        {
            if (!fds_json_equals(&a->as.array.items[i], &b->as.array.items[i]))
                return false;
        }
        return true;
    case FDS_JSON_OBJECT:
        if (a->as.object.count != b->as.object.count)
            return false;
        for (usize i = 0; i < a->as.object.count; i++)
        {
            const FdsJsonMember *ma = &a->as.object.items[i];
            FdsJsonMember *mb =
                fds_json_object_find_sv(&b->as.object, ma->key);
            if (!mb || !fds_json_equals(&ma->value, &mb->value))
                return false;
        }
        return true;
    }
    return false;
}

/* =========================================================================
 * Parser Helpers: Locale, UTF-8, Whitespace/Comments, Errors
 * ========================================================================= */

static char fds_json_decimal_point(void)
{
    struct lconv *lc = localeconv();
    if (lc && lc->decimal_point && lc->decimal_point[0] != '\0')
        return lc->decimal_point[0];
    return '.';
}

static bool fds_json_validate_utf8_seq(const unsigned char *s, usize len,
                                       usize *consumed)
{
    unsigned char b0 = s[0];
    if (b0 < 0x80)
    {
        *consumed = 1;
        return true;
    }
    if (b0 >= 0xC2 && b0 <= 0xDF)
    {
        if (len < 2 || (s[1] & 0xC0) != 0x80)
            return false;
        *consumed = 2;
        return true;
    }
    if (b0 >= 0xE0 && b0 <= 0xEF)
    {
        if (len < 3 || (s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80)
            return false;
        if (b0 == 0xE0 && s[1] < 0xA0) /* overlong */
            return false;
        if (b0 == 0xED && s[1] >= 0xA0) /* UTF-16 surrogate */
            return false;
        *consumed = 3;
        return true;
    }
    if (b0 >= 0xF0 && b0 <= 0xF4)
    {
        if (len < 4 || (s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 ||
            (s[3] & 0xC0) != 0x80)
            return false;
        if (b0 == 0xF0 && s[1] < 0x90) /* overlong */
            return false;
        if (b0 == 0xF4 && s[1] > 0x8F) /* > U+10FFFF */
            return false;
        *consumed = 4;
        return true;
    }
    return false;
}

typedef struct
{
    FdsJson *doc;
    SV in;
    const char *start;
    usize total_len;
    FdsJsonOptions opts;
    char decimal_point;
} FdsJsonParser;

static void fds_json_set_error(FdsJsonParser *p, const char *fmt, ...)
    FDS_PRINTF_FMT(2, 3);
static void fds_json_set_error(FdsJsonParser *p, const char *fmt, ...)
{
    if (!p->doc->ok)
        return;

    p->doc->ok = false;
    usize line = 1;
    usize col = 1;
    if (p->start && p->in.count <= p->total_len)
    {
        usize offset = p->total_len - p->in.count;
        for (usize i = 0; i < offset; ++i)
        {
            if (p->start[i] == '\n')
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

static void fds_json_skip_ws(FdsJsonParser *p)
{
    while (p->in.count > 0)
    {
        char c = p->in.data[0];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
        {
            sv_remove_prefix(&p->in, 1);
            continue;
        }
        if (p->opts.allow_comments && c == '/' && p->in.count >= 2)
        {
            char n = p->in.data[1];
            if (n == '/')
            {
                sv_remove_prefix(&p->in, 2);
                while (p->in.count > 0 && p->in.data[0] != '\n')
                    sv_remove_prefix(&p->in, 1);
                continue;
            }
            if (n == '*')
            {
                sv_remove_prefix(&p->in, 2);
                bool closed = false;
                while (p->in.count >= 2)
                {
                    if (p->in.data[0] == '*' && p->in.data[1] == '/')
                    {
                        sv_remove_prefix(&p->in, 2);
                        closed = true;
                        break;
                    }
                    sv_remove_prefix(&p->in, 1);
                }
                if (!closed)
                {
                    sv_remove_prefix(&p->in, p->in.count);
                    fds_json_set_error(p, "unterminated block comment");
                    return;
                }
                continue;
            }
        }
        break;
    }
}

static char fds_json_peek(const FdsJsonParser *p)
{
    return p->in.count ? p->in.data[0] : '\0';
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

static FdsJsonValue fds_json_parse_string(FdsJsonParser *p)
{
    if (!sv_consume_char(&p->in, '"'))
    {
        fds_json_set_error(p, "expected string");
        return fds_json_null();
    }

    const char *raw_start = p->in.data;
    usize i = 0;
    while (i < p->in.count)
    {
        unsigned char c = (unsigned char)raw_start[i];
        if (c == '"')
        {
            SV slice = sv_from_parts(raw_start, i);
            sv_remove_prefix(&p->in, i + 1);
            if (p->opts.in_situ)
            {
                FdsJsonValue v = zero;
                v.type = FDS_JSON_STRING;
                v.as.string = slice;
                return v;
            }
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
        if (c >= 0x80 && p->opts.validate_utf8)
        {
            usize consumed = 0;
            if (!fds_json_validate_utf8_seq((const unsigned char *)raw_start + i,
                                            p->in.count - i, &consumed))
            {
                sv_remove_prefix(&p->in, i);
                fds_json_set_error(p, "invalid UTF-8 byte sequence in string");
                return fds_json_null();
            }
            i += consumed;
            continue;
        }
        i++;
    }

    if (i >= p->in.count)
    {
        sv_remove_prefix(&p->in, p->in.count);
        fds_json_set_error(p, "unterminated string");
        return fds_json_null();
    }

    /* Slow path: string contains escape sequences */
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
            if (rc >= 0x80 && p->opts.validate_utf8)
            {
                usize consumed = 0;
                if (!fds_json_validate_utf8_seq(
                        (const unsigned char *)run_start + run_len,
                        p->in.count - run_len, &consumed))
                {
                    sv_remove_prefix(&p->in, run_len);
                    fds_json_set_error(p,
                                       "invalid UTF-8 byte sequence in string");
                    sb_free(&sb);
                    return fds_json_null();
                }
                run_len += consumed;
                continue;
            }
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
    bool neg = sv_consume_char(&p->in, '-');

    if (p->in.count == 0 || !fds_json_is_digit(fds_json_peek(p)))
    {
        fds_json_set_error(p, "invalid number");
        return fds_json_null();
    }

    bool is_simple_int = true;
    u64 int_acc = 0;
    usize int_digits = 0;

    if (fds_json_peek(p) == '0')
    {
        sv_remove_prefix(&p->in, 1);
        int_digits = 1;
        if (p->in.count && fds_json_is_digit(fds_json_peek(p)))
        {
            fds_json_set_error(p, "leading zeros are not allowed");
            return fds_json_null();
        }
    }
    else
    {
        while (p->in.count && fds_json_is_digit(fds_json_peek(p)))
        {
            unsigned char d = (unsigned char)p->in.data[0] - '0';
            if (int_digits < 15)
                int_acc = int_acc * 10 + d;
            else
                is_simple_int = false;
            int_digits++;
            sv_remove_prefix(&p->in, 1);
        }
    }

    if (sv_consume_char(&p->in, '.'))
    {
        is_simple_int = false;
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
        is_simple_int = false;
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

    /* Fast path: exact integer up to 15 decimal digits (exact in IEEE 754 double) */
    if (is_simple_int)
    {
        f64 val = (f64)int_acc;
        return fds_json_number(neg ? -val : val);
    }

    usize len = start.count - p->in.count;
    char stack_buf[64];
    char *tmp = stack_buf;
    bool heap_tmp = false;
    if (len >= sizeof(stack_buf))
    {
        tmp = (char *)FDS_MALLOC(len + 1);
        if (!tmp)
        {
            fds_json_set_error(p, "out of memory parsing number");
            return fds_json_null();
        }
        heap_tmp = true;
    }

    memcpy(tmp, start.data, len);
    tmp[len] = '\0';

    /* Locale-independent decimal separator */
    if (p->decimal_point != '.')
    {
        for (usize i = 0; i < len; i++)
        {
            if (tmp[i] == '.')
            {
                tmp[i] = p->decimal_point;
                break;
            }
        }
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

/* =========================================================================
 * Iterative Parser (no C stack recursion)
 * ========================================================================= */

typedef struct
{
    FdsJsonValue container;
    SV pending_key;
    bool is_object;
    bool has_value;
} FdsJsonParseFrame;

static void fds_json_parse_frames_free(FdsJsonParseFrame *frames, usize count)
{
    for (usize i = 0; i < count; i++)
        fds_json_value_free(&frames[i].container);
    FDS_FREE(frames);
}

static bool fds_json_attach_value(FdsJsonParser *p, FdsJsonParseFrame *frames,
                                  usize frame_count, FdsJsonValue val,
                                  FdsJsonValue *out_root)
{
    if (frame_count == 0)
    {
        *out_root = val;
        return true;
    }
    FdsJsonParseFrame *top = &frames[frame_count - 1];
    if (top->is_object)
    {
        fds_json_object_put_interned(&top->container, top->pending_key, val,
                                     p->opts.allow_duplicates);
        top->pending_key = sv_new();
    }
    else
    {
        fds_json_array_push(&top->container, val);
    }
    top->has_value = true;
    return true;
}

static bool fds_json_parse_object_key(FdsJsonParser *p, SV *out_key)
{
    fds_json_skip_ws(p);
    if (!p->doc->ok)
        return false;
    if (fds_json_peek(p) != '"')
    {
        fds_json_set_error(p, "expected object key");
        return false;
    }
    FdsJsonValue key = fds_json_parse_string(p);
    if (!p->doc->ok)
    {
        fds_json_value_free(&key);
        return false;
    }
    fds_json_skip_ws(p);
    if (!p->doc->ok)
        return false;
    if (!sv_consume_char(&p->in, ':'))
    {
        fds_json_set_error(p, "expected ':' after object key");
        return false;
    }
    *out_key = key.as.string;
    return true;
}

static void fds_json_parse_into(FdsJson *doc, SV content, FdsJsonOptions opts)
{
    if (content.count >= 3 && (unsigned char)content.data[0] == 0xEF &&
        (unsigned char)content.data[1] == 0xBB &&
        (unsigned char)content.data[2] == 0xBF)
    {
        sv_remove_prefix(&content, 3);
    }

    FdsJsonParser p = zero;
    p.doc = doc;
    p.in = content;
    p.start = content.data;
    p.total_len = content.count;
    p.opts = opts;
    p.decimal_point = fds_json_decimal_point();

    FdsJsonParseFrame *frames = NULL;
    usize frame_count = 0;
    usize frame_cap = 0;
    bool expecting_value = true;
    bool done = false;
    FdsJsonValue root = fds_json_null();

    while (doc->ok && !done)
    {
        fds_json_skip_ws(&p);
        if (!doc->ok)
            break;

        if (expecting_value)
        {
            if (frame_count >= (usize)FDS_JSON_MAX_DEPTH)
            {
                fds_json_set_error(&p, "maximum nesting depth exceeded");
                break;
            }
            char c = fds_json_peek(&p);
            if (c == '\0')
            {
                fds_json_set_error(&p, "unexpected end of input");
                break;
            }

            if (c == '{')
            {
                sv_remove_prefix(&p.in, 1);
                FdsJsonParseFrame f = zero;
                f.container = fds_json_object();
                f.is_object = true;
                fds_json_skip_ws(&p);
                if (!doc->ok)
                {
                    fds_json_value_free(&f.container);
                    break;
                }
                if (sv_consume_char(&p.in, '}'))
                {
                    fds_json_attach_value(&p, frames, frame_count, f.container,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    else
                        expecting_value = false;
                    continue;
                }
                if (!fds_json_parse_object_key(&p, &f.pending_key))
                {
                    fds_json_value_free(&f.container);
                    break;
                }
                fds_json_da_grow((void **)&frames, &frame_count, &frame_cap,
                                 sizeof(*frames));
                frames[frame_count++] = f;
                expecting_value = true;
                continue;
            }
            if (c == '[')
            {
                sv_remove_prefix(&p.in, 1);
                FdsJsonParseFrame f = zero;
                f.container = fds_json_array();
                f.is_object = false;
                fds_json_skip_ws(&p);
                if (!doc->ok)
                {
                    fds_json_value_free(&f.container);
                    break;
                }
                if (sv_consume_char(&p.in, ']'))
                {
                    fds_json_attach_value(&p, frames, frame_count, f.container,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    else
                        expecting_value = false;
                    continue;
                }
                fds_json_da_grow((void **)&frames, &frame_count, &frame_cap,
                                 sizeof(*frames));
                frames[frame_count++] = f;
                expecting_value = true;
                continue;
            }

            FdsJsonValue val = fds_json_null();
            if (c == 'n')
            {
                if (!sv_consume(&p.in, sv_from_cstr("null")))
                    fds_json_set_error(&p, "expected 'null'");
            }
            else if (c == 't')
            {
                if (!sv_consume(&p.in, sv_from_cstr("true")))
                    fds_json_set_error(&p, "expected 'true'");
                else
                    val = fds_json_bool(true);
            }
            else if (c == 'f')
            {
                if (!sv_consume(&p.in, sv_from_cstr("false")))
                    fds_json_set_error(&p, "expected 'false'");
                else
                    val = fds_json_bool(false);
            }
            else if (c == '"')
            {
                val = fds_json_parse_string(&p);
            }
            else if (c == '-' || fds_json_is_digit(c))
            {
                val = fds_json_parse_number(&p);
            }
            else
            {
                fds_json_set_error(&p, "unexpected character '%c'", c);
            }

            if (!doc->ok)
            {
                fds_json_value_free(&val);
                break;
            }

            fds_json_attach_value(&p, frames, frame_count, val, &root);
            if (frame_count == 0)
                done = true;
            else
                expecting_value = false;
        }
        else
        {
            FdsJsonParseFrame *top = &frames[frame_count - 1];
            if (top->is_object)
            {
                if (sv_consume_char(&p.in, '}'))
                {
                    FdsJsonValue finished = top->container;
                    frame_count--;
                    fds_json_attach_value(&p, frames, frame_count, finished,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    continue;
                }
                if (!sv_consume_char(&p.in, ','))
                {
                    fds_json_set_error(&p, "expected ',' or '}' in object");
                    break;
                }
                fds_json_skip_ws(&p);
                if (!doc->ok)
                    break;
                if (opts.allow_trailing_commas && sv_consume_char(&p.in, '}'))
                {
                    FdsJsonValue finished = top->container;
                    frame_count--;
                    fds_json_attach_value(&p, frames, frame_count, finished,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    continue;
                }
                if (!fds_json_parse_object_key(&p, &top->pending_key))
                    break;
                expecting_value = true;
            }
            else
            {
                if (sv_consume_char(&p.in, ']'))
                {
                    FdsJsonValue finished = top->container;
                    frame_count--;
                    fds_json_attach_value(&p, frames, frame_count, finished,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    continue;
                }
                if (!sv_consume_char(&p.in, ','))
                {
                    fds_json_set_error(&p, "expected ',' or ']' in array");
                    break;
                }
                fds_json_skip_ws(&p);
                if (!doc->ok)
                    break;
                if (opts.allow_trailing_commas && sv_consume_char(&p.in, ']'))
                {
                    FdsJsonValue finished = top->container;
                    frame_count--;
                    fds_json_attach_value(&p, frames, frame_count, finished,
                                          &root);
                    if (frame_count == 0)
                        done = true;
                    continue;
                }
                expecting_value = true;
            }
        }
    }

    if (!doc->ok)
    {
        fds_json_parse_frames_free(frames, frame_count);
        fds_json_value_free(&root);
        doc->root = fds_json_null();
        return;
    }

    FDS_FREE(frames);
    fds_json_skip_ws(&p);
    if (!doc->ok)
    {
        fds_json_value_free(&root);
        doc->root = fds_json_null();
        return;
    }
    if (p.in.count > 0)
    {
        fds_json_set_error(&p, "trailing data after JSON value");
        fds_json_value_free(&root);
        doc->root = fds_json_null();
        return;
    }

    doc->root = root;
}

static usize fds_json_calc_arena_cap(usize content_len)
{
    if (content_len > SIZE_MAX - FDS_JSON_ARENA_SIZE)
        fds_log(FFATAL, "JSON arena size overflow");
    return content_len + FDS_JSON_ARENA_SIZE;
}

FdsJson fds_json_parse_sv_opts(SV content, FdsJsonOptions opts)
{
    usize arena_cap = opts.in_situ ? FDS_JSON_ARENA_SIZE
                                   : fds_json_calc_arena_cap(content.count);
    FdsJson doc = fds_json_new_cap(arena_cap);
    fds_json_parse_into(&doc, content, opts);
    return doc;
}

FdsJson fds_json_parse_cstr_opts(const char *text, FdsJsonOptions opts)
{
    FDS_ASSERT(text != NULL, "text != NULL");
    return fds_json_parse_sv_opts(sv_from_cstr(text), opts);
}

FdsJson fds_json_parse_sb_opts(const SB *content, FdsJsonOptions opts)
{
    FDS_ASSERT(content != NULL, "content != NULL");
    return fds_json_parse_sv_opts(sb_to_sv(content), opts);
}

FdsJson fds_json_parse_opts(const char *filepath, FdsJsonOptions opts)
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

    fds_json_parse_into(&doc, sv_from_parts(buf, nread), opts);
    return doc;
}

FdsJson fds_json_parse_sv(SV content)
{
    return fds_json_parse_sv_opts(content, fds_json_default_options());
}

FdsJson fds_json_parse_cstr(const char *text)
{
    return fds_json_parse_cstr_opts(text, fds_json_default_options());
}

FdsJson fds_json_parse_sb(const SB *content)
{
    return fds_json_parse_sb_opts(content, fds_json_default_options());
}

FdsJson fds_json_parse(const char *filepath)
{
    return fds_json_parse_opts(filepath, fds_json_default_options());
}

/* =========================================================================
 * Serialization (fast integer path, locale-independent floats, iterative)
 * ========================================================================= */

static void fds_json_append_indent(SB *sb, s32 indent, s32 level)
{
    s32 n = indent * level;
    for (s32 i = 0; i < n; i++)
        sb_append_char(sb, ' ');
}

static void fds_json_append_i64(SB *sb, s64 v)
{
    char buf[32];
    char *p = buf + sizeof(buf);
    u64 uv;
    bool neg = false;
    if (v < 0)
    {
        neg = true;
        uv = (u64)(-(v + 1)) + 1ULL;
    }
    else
    {
        uv = (u64)v;
    }

    do
    {
        *--p = (char)('0' + (uv % 10ULL));
        uv /= 10ULL;
    } while (uv != 0);

    if (neg)
        *--p = '-';

    sb_append_n(sb, p, (usize)((buf + sizeof(buf)) - p));
}

static void fds_json_append_number(SB *sb, f64 n, char decimal_point)
{
    if (!isfinite(n))
    {
        sb_append(sb, "null");
        return;
    }

    /* Range-check strictly before casting to s64 to avoid float-cast-overflow UB */
    if (n >= -9223372036854775808.0 && n < 9223372036854775808.0)
    {
        s64 iv = (s64)n;
        if ((f64)iv == n)
        {
            fds_json_append_i64(sb, iv);
            return;
        }
    }

    char buf[64];
    int len = snprintf(buf, sizeof(buf), "%.17g", n);
    if (len < 0)
    {
        sb_append(sb, "null");
        return;
    }
    if ((usize)len >= sizeof(buf))
        len = (int)sizeof(buf) - 1;

    if (decimal_point != '.')
    {
        for (int i = 0; i < len; i++)
        {
            if (buf[i] == decimal_point)
            {
                buf[i] = '.';
                break;
            }
        }
    }
    sb_append_n(sb, buf, (usize)len);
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
        {
            static const char hex[] = "0123456789abcdef";
            char esc[6] = {'\\', 'u', '0', '0', hex[(c >> 4) & 0xF],
                           hex[c & 0xF]};
            sb_append_n(sb, esc, 6);
            break;
        }
        }
    }
    sb_append_char(sb, '"');
}

typedef struct
{
    const FdsJsonValue *container;
    usize index;
    s32 level;
} FdsJsonWriteFrame;

static void fds_json_append_impl(SB *sb, const FdsJsonValue *root, s32 indent)
{
    char dp = fds_json_decimal_point();
    FdsJsonWriteFrame *frames = NULL;
    usize frame_count = 0;
    usize frame_cap = 0;

    const FdsJsonValue *cur = root;
    s32 level = 0;
    bool have_value = true;

    for (;;)
    {
        if (have_value)
        {
            if (!cur)
            {
                sb_append(sb, "null");
            }
            else
            {
                switch (cur->type)
                {
                case FDS_JSON_NULL:
                    sb_append(sb, "null");
                    break;
                case FDS_JSON_BOOL:
                    sb_append(sb, cur->as.boolean ? "true" : "false");
                    break;
                case FDS_JSON_NUMBER:
                    fds_json_append_number(sb, cur->as.number, dp);
                    break;
                case FDS_JSON_STRING:
                    fds_json_append_escaped(sb, cur->as.string);
                    break;
                case FDS_JSON_ARRAY:
                    if (cur->as.array.count == 0)
                    {
                        sb_append(sb, "[]");
                    }
                    else
                    {
                        sb_append_char(sb, '[');
                        FdsJsonWriteFrame f = {cur, 0, level};
                        fds_json_da_grow((void **)&frames, &frame_count,
                                         &frame_cap, sizeof(*frames));
                        frames[frame_count++] = f;
                        have_value = false;
                        continue;
                    }
                    break;
                case FDS_JSON_OBJECT:
                    if (cur->as.object.count == 0)
                    {
                        sb_append(sb, "{}");
                    }
                    else
                    {
                        sb_append_char(sb, '{');
                        FdsJsonWriteFrame f = {cur, 0, level};
                        fds_json_da_grow((void **)&frames, &frame_count,
                                         &frame_cap, sizeof(*frames));
                        frames[frame_count++] = f;
                        have_value = false;
                        continue;
                    }
                    break;
                }
            }
            have_value = false;
        }

        if (frame_count == 0)
            break;

        FdsJsonWriteFrame *top = &frames[frame_count - 1];
        if (top->container->type == FDS_JSON_ARRAY)
        {
            if (top->index >= top->container->as.array.count)
            {
                if (indent > 0)
                {
                    sb_append_char(sb, '\n');
                    fds_json_append_indent(sb, indent, top->level);
                }
                sb_append_char(sb, ']');
                frame_count--;
                continue;
            }
            if (top->index > 0)
                sb_append_char(sb, ',');
            if (indent > 0)
            {
                sb_append_char(sb, '\n');
                fds_json_append_indent(sb, indent, top->level + 1);
            }
            cur = &top->container->as.array.items[top->index++];
            level = top->level + 1;
            have_value = true;
        }
        else
        {
            if (top->index >= top->container->as.object.count)
            {
                if (indent > 0)
                {
                    sb_append_char(sb, '\n');
                    fds_json_append_indent(sb, indent, top->level);
                }
                sb_append_char(sb, '}');
                frame_count--;
                continue;
            }
            if (top->index > 0)
                sb_append_char(sb, ',');
            if (indent > 0)
            {
                sb_append_char(sb, '\n');
                fds_json_append_indent(sb, indent, top->level + 1);
            }
            const FdsJsonMember *m =
                &top->container->as.object.items[top->index++];
            fds_json_append_escaped(sb, m->key);
            sb_append(sb, indent > 0 ? ": " : ":");
            cur = &m->value;
            level = top->level + 1;
            have_value = true;
        }
    }

    FDS_FREE(frames);
}

void fds_json_append(SB *sb, const FdsJsonValue *value)
{
    FDS_ASSERT(sb != NULL, "sb != NULL");
    fds_json_append_impl(sb, value, 0);
}

void fds_json_append_pretty(SB *sb, const FdsJsonValue *value, s32 indent)
{
    FDS_ASSERT(sb != NULL, "sb != NULL");
    if (indent <= 0)
        indent = FDS_JSON_PRETTY_INDENT;
    fds_json_append_impl(sb, value, indent);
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