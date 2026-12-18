#ifndef INTERNAL_H
#define INTERNAL_H

#include "engine.h"
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define HT_SLOT_NONE ((size_t)-1)

typedef enum {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED = 1,
    SLOT_TOMBSTONE = 2
} SlotState;

// Compact 16-byte hash slot: stores only the key, backing-array index, and state (no ExamSection copy).
typedef struct {
    size_t array_idx;
    uint32_t course_id;
    uint8_t state;
} HashSlot;

struct ExamEngine {
    ExamSection* sections;
    size_t count;
    size_t capacity;
    bool is_sorted_by_seats;

    HashSlot* hash_table;
    size_t table_size;
    size_t table_occupied;
    size_t table_tombstones;
    bool auto_rehash;
    ProbeStrategy probe_strategy;
};

// Algorithm: Constant-time O(1) zero-initialization of all CmpCtx instrumentation counters.
static inline void ctx_reset(CmpCtx* ctx) {
    if (!ctx) return;
    ctx->comparisons = 0;
    ctx->swaps = 0;
    ctx->probes = 0;
    ctx->aux_bytes = 0;
    ctx->elapsed_ms = 0.0;
}

// Algorithm: Constant-time O(1) high-resolution timestamp capture (QPC on Windows, C11 timespec_get fallback) for exact sub-ms timing.
typedef struct {
#ifdef _WIN32
    LARGE_INTEGER counter;
#else
    struct timespec ts;
#endif
} HighResTimer;

static inline HighResTimer timer_start(void) {
    HighResTimer t;
#ifdef _WIN32
    QueryPerformanceCounter(&t.counter);
#else
    timespec_get(&t.ts, TIME_UTC);
#endif
    return t;
}

// Algorithm: Constant-time O(1) conversion of elapsed high-resolution ticks since start into exact fractional milliseconds.
static inline double elapsed_ms_since(HighResTimer start) {
#ifdef _WIN32
    static double freq_ms = 0.0;
    if (freq_ms == 0.0) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        freq_ms = (double)freq.QuadPart / 1000.0;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - start.counter.QuadPart) / freq_ms;
#else
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    double sec = (double)(now.tv_sec - start.ts.tv_sec);
    double nsec = (double)(now.tv_nsec - start.ts.tv_nsec);
    return sec * 1000.0 + nsec / 1e6;
#endif
}

// Algorithm: Constant-time O(1) lexicographic comparator ordering sections by seat_count ASC, then course_id ASC.
static inline int cmp_section_seats(const ExamSection* a, const ExamSection* b, CmpCtx* ctx) {
    if (ctx) ctx->comparisons++;
    if (a->seat_count != b->seat_count) {
        return (a->seat_count < b->seat_count) ? -1 : 1;
    }
    if (a->course_id != b->course_id) {
        return (a->course_id < b->course_id) ? -1 : 1;
    }
    return 0;
}

// Algorithm: O(log n) high-precision log2(n) approximation without requiring -lm (accurate to <0.03%).
static inline double fast_log2(size_t n) {
    if (n <= 1) return 0.0;
    size_t k = 0;
    size_t tmp = n;
    while (tmp > 1) {
        tmp >>= 1;
        k++;
    }
    double base = (double)((size_t)1U << k);
    double f = ((double)n - base) / base;
    double t = f / (2.0 + f);
    double t2 = t * t;
    double ln_1_plus_f = 2.0 * t * (1.0 + t2 * (1.0 / 3.0 + t2 * (1.0 / 5.0)));
    return (double)k + ln_1_plus_f * 1.4426950408889634;
}

// Internal cross-module entry points
void internal_quick_sort(ExamSection* arr, size_t n, CmpCtx* ctx);
bool ht_init(ExamEngine* eng, size_t min_capacity);
void ht_free(ExamEngine* eng);
bool ht_insert(ExamEngine* eng, uint32_t course_id, size_t array_idx, CmpCtx* ctx);
size_t ht_find_slot(const ExamEngine* eng, uint32_t course_id, CmpCtx* ctx);
bool ht_remove(ExamEngine* eng, uint32_t course_id, size_t* out_array_idx, CmpCtx* ctx);
void ht_update_index(ExamEngine* eng, uint32_t course_id, size_t new_array_idx);
void ht_sync_indices(ExamEngine* eng);

#endif