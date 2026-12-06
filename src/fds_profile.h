#ifndef FDS_PROFILE_H
#define FDS_PROFILE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct FdsProfileNode FdsProfileNode;

#ifdef FDS_PROFILE_ENABLE
    #define FDS_PROFILE_INIT() fds_profile_init()
    #define FDS_PROFILE_BEGIN(name) fds_profile_begin(name)
    #define FDS_PROFILE_END() fds_profile_end()
    #define FDS_PROFILE_DUMP(filepath) fds_profile_dump(filepath)
    #if defined(__GNUC__)
        #define FDS_PROFILE_CAT_(a, b) a##b
        #define FDS_PROFILE_CAT(a, b) FDS_PROFILE_CAT_(a, b)
        /* Замір до кінця поточного блоку: закривається сам при будь-якому виході
           (return, break, continue, goto). Парного END не потрібно і забути його неможливо. */
        #define FDS_PROFILE_SCOPE(name) \
            FdsProfileNode *FDS_PROFILE_CAT(fds_prof_scope_, __LINE__) \
                __attribute__((cleanup(fds_profile_scope_end))) = fds_profile_scope_begin(name)
    #else
        #define FDS_PROFILE_SCOPE(name) FDS_PROFILE_SCOPE_NEEDS_GCC_OR_CLANG
    #endif
#else
    #define FDS_PROFILE_INIT()
    #define FDS_PROFILE_BEGIN(name)
    #define FDS_PROFILE_END()
    #define FDS_PROFILE_DUMP(filepath)
    #define FDS_PROFILE_SCOPE(name)
#endif

void fds_profile_init(void);
void fds_profile_begin(const char *name);
void fds_profile_end(void);
void fds_profile_dump(const char *filepath);
/* Для FDS_PROFILE_SCOPE; напряму зазвичай не викликаються */
FdsProfileNode *fds_profile_scope_begin(const char *name);
void fds_profile_scope_end(FdsProfileNode **node);

#endif // FDS_PROFILE_H


/* =====================================================================
 * РЕАЛІЗАЦІЯ
 * ===================================================================== */
#ifdef FDS_PROFILE_IMPLEMENTATION

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #include <profileapi.h>
#else
    #include <time.h>
#endif

#define FDS_MAX_PROFILE_NODES 1024

struct FdsProfileNode {
    const char *name;
    uint64_t start_time;
    uint64_t total_time;
    uint64_t min_time;  // Додано: Мінімальний час виконання
    uint64_t max_time;  // Додано: Максимальний час виконання
    uint32_t call_count;
    
    FdsProfileNode *parent;
    FdsProfileNode *first_child;
    FdsProfileNode *next_sibling;
};

typedef struct {
    FdsProfileNode nodes[FDS_MAX_PROFILE_NODES];
    size_t node_count;
    
    FdsProfileNode *current;
    FdsProfileNode *root;

    uint32_t overflow_depth;   // скільки відкритих замірів відкинуто через переповнення пулу
    uint32_t unbalanced;       // скільки разів END/SCOPE зустріли незакриті BEGIN всередині

    uint64_t timer_frequency;
} FdsProfileContext;

static FdsProfileContext g_prof_ctx = {0};

static uint64_t fds_get_ticks(void) {
#if defined(_WIN32)
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return li.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

void fds_profile_init(void) {
    memset(&g_prof_ctx, 0, sizeof(g_prof_ctx));
#if defined(_WIN32)
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    g_prof_ctx.timer_frequency = freq.QuadPart;
#else
    g_prof_ctx.timer_frequency = 1000000000ULL;
#endif
}

static FdsProfileNode *fds_profile_enter(const char *name) {
    // Пул вичерпано: усе вкладене всередині відкинутого заміру теж відкидаємо
    if (g_prof_ctx.overflow_depth) {
        g_prof_ctx.overflow_depth++;
        return NULL;
    }

    FdsProfileNode *node = NULL;

    if (g_prof_ctx.current) {
        FdsProfileNode *child = g_prof_ctx.current->first_child;
        while (child) {
            if (child->name == name || strcmp(child->name, name) == 0) {
                node = child;
                break;
            }
            child = child->next_sibling;
        }
    } else {
        node = g_prof_ctx.root;
        while (node) {
            if (node->name == name || strcmp(node->name, name) == 0) break;
            node = node->next_sibling;
        }
    }

    if (!node) {
        if (g_prof_ctx.node_count >= FDS_MAX_PROFILE_NODES) {
            g_prof_ctx.overflow_depth++;
            return NULL;
        }

        node = &g_prof_ctx.nodes[g_prof_ctx.node_count++];
        node->name = name;
        node->parent = g_prof_ctx.current;

        if (g_prof_ctx.current) {
            node->next_sibling = g_prof_ctx.current->first_child;
            g_prof_ctx.current->first_child = node;
        } else {
            node->next_sibling = g_prof_ctx.root;
            g_prof_ctx.root = node;
        }
    }

    node->start_time = fds_get_ticks();
    g_prof_ctx.current = node;
    return node;
}

// Записує час вузла і піднімається до батька
static void fds_profile_finish(FdsProfileNode *node) {
    uint64_t elapsed = fds_get_ticks() - node->start_time;

    node->total_time += elapsed;

    // Оновлення MIN та MAX
    if (node->call_count == 0) {
        node->min_time = elapsed;
        node->max_time = elapsed;
    } else {
        if (elapsed < node->min_time) node->min_time = elapsed;
        if (elapsed > node->max_time) node->max_time = elapsed;
    }

    node->call_count++;
    g_prof_ctx.current = node->parent;
}

void fds_profile_begin(const char *name) {
    fds_profile_enter(name);
}

void fds_profile_end(void) {
    if (g_prof_ctx.overflow_depth) {
        g_prof_ctx.overflow_depth--;
        return;
    }
    if (!g_prof_ctx.current) {
        g_prof_ctx.unbalanced++;   // END без BEGIN
        return;
    }
    fds_profile_finish(g_prof_ctx.current);
}

FdsProfileNode *fds_profile_scope_begin(const char *name) {
    return fds_profile_enter(name);
}

void fds_profile_scope_end(FdsProfileNode **node_ptr) {
    FdsProfileNode *node = *node_ptr;

    if (!node) {                       // замір було відкинуто (переповнення пулу)
        if (g_prof_ctx.overflow_depth) g_prof_ctx.overflow_depth--;
        return;
    }

    // Усередині лишились BEGIN без END: закриваємо їх без запису часу, щоб не
    // зіпсувати дерево, а в звіті вони позначаться як "never ended"
    while (g_prof_ctx.current && g_prof_ctx.current != node) {
        g_prof_ctx.current = g_prof_ctx.current->parent;
        g_prof_ctx.unbalanced++;
    }
    if (g_prof_ctx.current == node) fds_profile_finish(node);
}

static void fds_print_node(FILE *f, FdsProfileNode *node, int depth) {
    while (node) {
        double to_ms   = 1000.0 / (double)g_prof_ctx.timer_frequency;
        double time_ms = (double)(node->total_time) * to_ms;
        double avg_ms  = node->call_count ? time_ms / (double)node->call_count : 0.0;
        double min_ms  = (double)(node->min_time) * to_ms;
        double max_ms  = (double)(node->max_time) * to_ms;

        // Відступ + ім'я збираємо в буфер: довге ім'я не обрізається, відступ обмежений розміром буфера
        char formatted_name[256];
        size_t pos = 0;
        for (int i = 0; i < depth && pos + 4 < sizeof(formatted_name); i++) {
            formatted_name[pos++] = ' ';
            formatted_name[pos++] = ' ';
        }
        if (depth > 0 && pos + 3 < sizeof(formatted_name)) {
            formatted_name[pos++] = '|';
            formatted_name[pos++] = '-';
        }
        snprintf(formatted_name + pos, sizeof(formatted_name) - pos, "%s", node->name);

        fprintf(f, "%-44s | %8u | %10.3f ms | %10.3f ms | %10.3f ms | %10.3f ms%s\n",
                formatted_name, node->call_count, time_ms, avg_ms, min_ms, max_ms,
                node->call_count == 0 ? "   <-- never ended" : "");

        if (node->first_child) {
            fds_print_node(f, node->first_child, depth + 1);
        }
        node = node->next_sibling;
    }
}

void fds_profile_dump(const char *filepath) {
    FILE *f = fopen(filepath, "w");
    if (!f) return;

    const char *bar  = "=====================================================================================================================";
    const char *dash = "---------------------------------------------------------------------------------------------------------------------";

    // Вузол з CALLS=0 відкрито, але жодного разу не закрито
    size_t never_ended = 0;
    for (size_t i = 0; i < g_prof_ctx.node_count; i++) {
        if (g_prof_ctx.nodes[i].call_count == 0) never_ended++;
    }

    fprintf(f, "%s\n", bar);
    fprintf(f, "                                              FDS PROFILER REPORT\n");
    fprintf(f, "%s\n", bar);
    if (never_ended > 0 || g_prof_ctx.unbalanced > 0) {
        fprintf(f, "WARNING: unbalanced BEGIN/END (never ended: %zu, mismatches: %u). Times below are NOT reliable.\n",
                never_ended, g_prof_ctx.unbalanced);
        fprintf(f, "         Usually an early return/break/continue between BEGIN and END. Use FDS_PROFILE_SCOPE(name).\n");
        fprintf(f, "%s\n", dash);
    }
    if (g_prof_ctx.node_count >= FDS_MAX_PROFILE_NODES) {
        fprintf(f, "WARNING: node pool exhausted (%d), some scopes were not recorded.\n", FDS_MAX_PROFILE_NODES);
        fprintf(f, "%s\n", dash);
    }
    fprintf(f, "%-44s | %8s | %13s | %13s | %13s | %13s\n", "NAME", "CALLS", "TOTAL TIME", "AVG TIME", "MIN TIME", "MAX TIME");
    fprintf(f, "%s\n", dash);

    fds_print_node(f, g_prof_ctx.root, 0);

    fprintf(f, "%s\n", bar);
    fclose(f);
}

#endif // FDS_PROFILE_IMPLEMENTATION