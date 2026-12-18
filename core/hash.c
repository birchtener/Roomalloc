#include "internal.h"
#include <stdlib.h>

// Algorithm: Computes the smallest power of two >= max(n, 16) via bit-shift doubling in O(log n) time.
static size_t next_power_of_two(size_t n) {
    size_t p = 16;
    while (p < n) p <<= 1;
    return p;
}

// Algorithm: Murmur3 32-bit finalizer avalanche hash mapping course_id uniformly in O(1) time.
static inline uint32_t hash_course_id(uint32_t x) {
    x ^= x >> 16;
    x *= 0x85ebca6bU;
    x ^= x >> 13;
    x *= 0xc2b2ae35U;
    x ^= x >> 16;
    return x;
}

// Algorithm: O(1) probe stride selection: 1 for Linear Probing, or an odd secondary hash (coprime to 2^k) for Double Hashing.
static inline size_t probe_step(const ExamEngine* eng, uint32_t h) {
    if (eng->probe_strategy == PROBE_DOUBLE) {
        return (size_t)((h >> 16) | 1U);
    }
    return 1U;
}

// Algorithm: Allocates a zero-initialized power-of-two open-addressing hash table in O(m) time.
bool ht_init(ExamEngine* eng, size_t min_capacity) {
    size_t sz = next_power_of_two(min_capacity);
    eng->hash_table = calloc(sz, sizeof(HashSlot));
    if (!eng->hash_table) return false;
    eng->table_size = sz;
    eng->table_occupied = 0;
    eng->table_tombstones = 0;
    return true;
}

// Algorithm: Frees the hash table buffer and resets table metadata counters in O(1) time.
void ht_free(ExamEngine* eng) {
    if (!eng) return;
    free(eng->hash_table);
    eng->hash_table = NULL;
    eng->table_size = 0;
    eng->table_occupied = 0;
    eng->table_tombstones = 0;
}

// Algorithm: Rebuilds the hash table to new_size using the active probe strategy and purging all tombstones in O(m) time.
static bool ht_rehash(ExamEngine* eng, size_t new_size) {
    HashSlot* next_tbl = calloc(new_size, sizeof(HashSlot));
    if (!next_tbl) return false;

    size_t mask = new_size - 1;
    for (size_t i = 0; i < eng->table_size; i++) {
        if (eng->hash_table[i].state != SLOT_OCCUPIED) continue;
        uint32_t h = hash_course_id(eng->hash_table[i].course_id);
        size_t idx = (size_t)h & mask;
        size_t stride = probe_step(eng, h);
        while (next_tbl[idx].state == SLOT_OCCUPIED) {
            idx = (idx + stride) & mask;
        }
        next_tbl[idx] = eng->hash_table[i];
    }

    free(eng->hash_table);
    eng->hash_table = next_tbl;
    eng->table_size = new_size;
    eng->table_tombstones = 0;
    return true;
}

// Algorithm: Open-addressing probe search (Linear or Double Hashing) stepping across tombstones; O(1/(1-a)) average, O(m) worst case.
size_t ht_find_slot(const ExamEngine* eng, uint32_t course_id, CmpCtx* ctx) {
    if (!eng || !eng->hash_table || eng->table_size == 0) return HT_SLOT_NONE;

    size_t mask = eng->table_size - 1;
    uint32_t h = hash_course_id(course_id);
    size_t idx = (size_t)h & mask;
    size_t stride = probe_step(eng, h);

    for (size_t step = 0; step < eng->table_size; step++) {
        if (ctx) ctx->probes++;
        const HashSlot* slot = &eng->hash_table[idx];
        if (slot->state == SLOT_EMPTY) {
            return HT_SLOT_NONE;
        }
        if (slot->state == SLOT_OCCUPIED && slot->course_id == course_id) {
            return idx;
        }
        idx = (idx + stride) & mask;
    }
    return HT_SLOT_NONE;
}

// Algorithm: Single-pass open-addressing insertion with duplicate detection, tombstone reuse, and auto-rehash at 0.70 effective load.
bool ht_insert(ExamEngine* eng, uint32_t course_id, size_t array_idx, CmpCtx* ctx) {
    if (!eng || !eng->hash_table || eng->table_size == 0) return false;

    if (eng->auto_rehash) {
        if ((eng->table_occupied + eng->table_tombstones + 1) * 10 >= eng->table_size * 7) {
            size_t next_size = (eng->table_occupied * 10 >= eng->table_size * 5)
                ? (eng->table_size * 2)
                : eng->table_size;
            if (!ht_rehash(eng, next_size)) return false;
        }
    } else {
        if (eng->table_occupied + 1 >= eng->table_size) {
            return false;
        }
        if (eng->table_occupied + eng->table_tombstones + 1 >= eng->table_size) {
            if (!ht_rehash(eng, eng->table_size)) return false;
        }
    }

    size_t mask = eng->table_size - 1;
    uint32_t h = hash_course_id(course_id);
    size_t idx = (size_t)h & mask;
    size_t stride = probe_step(eng, h);
    size_t first_tombstone = HT_SLOT_NONE;

    for (size_t step = 0; step < eng->table_size; step++) {
        if (ctx) ctx->probes++;
        HashSlot* slot = &eng->hash_table[idx];
        if (slot->state == SLOT_OCCUPIED) {
            if (slot->course_id == course_id) {
                return false;
            }
        } else if (slot->state == SLOT_TOMBSTONE) {
            if (first_tombstone == HT_SLOT_NONE) {
                first_tombstone = idx;
            }
        } else {
            size_t target = (first_tombstone != HT_SLOT_NONE) ? first_tombstone : idx;
            if (eng->hash_table[target].state == SLOT_TOMBSTONE) {
                eng->table_tombstones--;
            }
            eng->hash_table[target].course_id = course_id;
            eng->hash_table[target].array_idx = array_idx;
            eng->hash_table[target].state = SLOT_OCCUPIED;
            eng->table_occupied++;
            return true;
        }
        idx = (idx + stride) & mask;
    }

    if (first_tombstone != HT_SLOT_NONE) {
        eng->table_tombstones--;
        eng->hash_table[first_tombstone].course_id = course_id;
        eng->hash_table[first_tombstone].array_idx = array_idx;
        eng->hash_table[first_tombstone].state = SLOT_OCCUPIED;
        eng->table_occupied++;
        return true;
    }
    return false;
}

// Algorithm: Lazy open-addressing deletion marking the located slot as SLOT_TOMBSTONE to preserve probe chains in O(1/(1-a)) average time.
bool ht_remove(ExamEngine* eng, uint32_t course_id, size_t* out_array_idx, CmpCtx* ctx) {
    size_t slot_idx = ht_find_slot(eng, course_id, ctx);
    if (slot_idx == HT_SLOT_NONE) return false;

    if (out_array_idx) {
        *out_array_idx = eng->hash_table[slot_idx].array_idx;
    }
    eng->hash_table[slot_idx].state = SLOT_TOMBSTONE;
    eng->table_occupied--;
    eng->table_tombstones++;
    return true;
}

// Algorithm: Locates a key via open-addressing probing and updates its stored backing-array index in O(1/(1-a)) average time.
void ht_update_index(ExamEngine* eng, uint32_t course_id, size_t new_array_idx) {
    size_t slot_idx = ht_find_slot(eng, course_id, NULL);
    if (slot_idx != HT_SLOT_NONE) {
        eng->hash_table[slot_idx].array_idx = new_array_idx;
    }
}

// Algorithm: Linear O(n) pass synchronizing every hash slot's array_idx after eng->sections is reordered by sorting.
void ht_sync_indices(ExamEngine* eng) {
    if (!eng) return;
    for (size_t i = 0; i < eng->count; i++) {
        ht_update_index(eng, eng->sections[i].course_id, i);
    }
}

// Algorithm: Instrumented public wrapper over ht_find_slot reading the matching ExamSection from the backing array in O(1/(1-a)) average time.
bool engine_lookup_course(const ExamEngine* eng, uint32_t course_id, ExamSection* out_sec, CmpCtx* ctx) {
    ctx_reset(ctx);
    if (!eng) return false;
    HighResTimer start = timer_start();
    size_t slot_idx = ht_find_slot(eng, course_id, ctx);
    if (ctx) ctx->elapsed_ms = elapsed_ms_since(start);
    if (slot_idx == HT_SLOT_NONE) return false;
    if (out_sec) *out_sec = eng->sections[eng->hash_table[slot_idx].array_idx];
    return true;
}

// Algorithm: Constant-time O(1) calculation of the active load factor alpha = table_occupied / table_size.
double engine_load_factor(const ExamEngine* eng) {
    if (!eng || eng->table_size == 0) return 0.0;
    return (double)eng->table_occupied / (double)eng->table_size;
}

// Algorithm: Constant-time O(1) mutator enabling or disabling automatic rehashing for load-factor experiments.
void engine_set_auto_rehash(ExamEngine* eng, bool enabled) {
    if (!eng) return;
    eng->auto_rehash = enabled;
}

// Algorithm: Switches the open-addressing probe strategy (Linear vs. Double Hashing), rehashing existing entries in O(m) if non-empty.
void engine_set_probe_strategy(ExamEngine* eng, ProbeStrategy strategy) {
    if (!eng || eng->probe_strategy == strategy) return;
    eng->probe_strategy = strategy;
    if (eng->table_occupied > 0 || eng->table_tombstones > 0) {
        ht_rehash(eng, eng->table_size);
    }
}

// Algorithm: Constant-time O(1) accessor returning the active open-addressing probe strategy.
ProbeStrategy engine_get_probe_strategy(const ExamEngine* eng) {
    return eng ? eng->probe_strategy : PROBE_DOUBLE;
}
