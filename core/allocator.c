#include "internal.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t seats;
    uint32_t score;
    uint32_t mask;
} SubsetState;

// Algorithm: Constant-time O(1) comparator ordering ExamSections by seat_count DESC, priority_score DESC, then course_id ASC.
static int cmp_section_desc(const ExamSection* a, const ExamSection* b, CmpCtx* ctx) {
    if (ctx) ctx->comparisons++;
    if (a->seat_count != b->seat_count) {
        return (a->seat_count > b->seat_count) ? -1 : 1;
    }
    if (a->priority_score != b->priority_score) {
        return (a->priority_score > b->priority_score) ? -1 : 1;
    }
    if (a->course_id != b->course_id) {
        return (a->course_id < b->course_id) ? -1 : 1;
    }
    return 0;
}

// Algorithm: In-place hole-shifting sift-down for descending Heap Sort in O(log n) worst time and O(1) space.
static void sift_down_desc(ExamSection* arr, size_t n, size_t root, CmpCtx* ctx) {
    ExamSection val = arr[root];
    size_t hole = root;
    while (2 * hole + 1 < n) {
        size_t child = 2 * hole + 1;
        // Max-heap under cmp_section_desc places the "largest" (lowest priority/smallest seats) at root so extraction yields DESC order.
        if (child + 1 < n && cmp_section_desc(&arr[child + 1], &arr[child], ctx) > 0) {
            child++;
        }
        if (cmp_section_desc(&arr[child], &val, ctx) <= 0) {
            break;
        }
        arr[hole] = arr[child];
        if (ctx) ctx->swaps++;
        hole = child;
    }
    arr[hole] = val;
}

// Algorithm: In-place O(n log n) Heap Sort ordering candidates descending with O(1) auxiliary memory.
static void heap_sort_sections_desc(ExamSection* arr, size_t n, CmpCtx* ctx) {
    if (n < 2) return;
    for (size_t i = n / 2; i > 0; i--) {
        sift_down_desc(arr, n, i - 1, ctx);
    }
    for (size_t end = n - 1; end > 0; end--) {
        ExamSection tmp = arr[end];
        arr[end] = arr[0];
        arr[0] = tmp;
        if (ctx) ctx->swaps++;
        sift_down_desc(arr, end, 0, ctx);
    }
}

// Algorithm: Sorted merge-generation of all feasible subset sums with exact max-score deduplication per seat count in O(min(2^len, len*C)) time.
static size_t generate_sorted_subsets(const ExamSection* cand, size_t offset, size_t len,
                                      uint32_t room_capacity, SubsetState* out_buf,
                                      SubsetState* scratch_buf, CmpCtx* ctx) {
    SubsetState* cur = out_buf;
    SubsetState* nxt = scratch_buf;

    cur[0].seats = 0;
    cur[0].score = 0;
    cur[0].mask = 0;
    size_t cur_len = 1;

    for (size_t p = 0; p < len; p++) {
        uint32_t w = cand[offset + p].seat_count;
        uint32_t v = cand[offset + p].priority_score;
        uint32_t bit = 1U << p;

        size_t i = 0;
        size_t j = 0;
        size_t k = 0;

        // List A is cur[i]; List B is cur[j] + (w, v, bit) filtered to <= room_capacity.
        while (i < cur_len || j < cur_len) {
            bool has_b = false;
            uint32_t b_seats = 0;
            if (j < cur_len) {
                b_seats = cur[j].seats + w;
                if (ctx) ctx->comparisons++;
                if (b_seats <= room_capacity) {
                    has_b = true;
                } else {
                    // cur is strictly increasing in seats, so all remaining j also exceed room_capacity.
                    j = cur_len;
                }
            }

            if (i < cur_len && has_b) {
                if (ctx) ctx->comparisons++;
                if (cur[i].seats < b_seats) {
                    nxt[k++] = cur[i++];
                } else if (b_seats < cur[i].seats) {
                    nxt[k].seats = b_seats;
                    nxt[k].score = cur[j].score + v;
                    nxt[k].mask = cur[j].mask | bit;
                    k++;
                    j++;
                } else {
                    // Exact dominance deduplication: for equal seat totals, keep strictly higher priority_score.
                    uint32_t b_score = cur[j].score + v;
                    if (b_score > cur[i].score) {
                        nxt[k].seats = b_seats;
                        nxt[k].score = b_score;
                        nxt[k].mask = cur[j].mask | bit;
                    } else {
                        nxt[k] = cur[i];
                    }
                    k++;
                    i++;
                    j++;
                }
            } else if (i < cur_len) {
                nxt[k++] = cur[i++];
            } else if (has_b) {
                nxt[k].seats = b_seats;
                nxt[k].score = cur[j].score + v;
                nxt[k].mask = cur[j].mask | bit;
                k++;
                j++;
            }
        }

        SubsetState* swap_p = cur;
        cur = nxt;
        nxt = swap_p;
        cur_len = k;
    }

    if (cur != out_buf) {
        memcpy(out_buf, cur, cur_len * sizeof(SubsetState));
    }
    return cur_len;
}

// Algorithm: In-place Greedy Largest-Fit-First heuristic sorting descending in O(n log n) time / O(1) aux space and packing linearly in O(n).
static bool build_room_greedy(ExamSection* cand, size_t n, uint32_t room_capacity, RoomPlan* plan, CmpCtx* ctx) {
    heap_sort_sections_desc(cand, n, ctx);

    uint32_t used = 0;
    uint32_t total_score = 0;
    size_t packed = 0;

    for (size_t i = 0; i < n && packed < MAX_ROOM_SECTIONS; i++) {
        if (ctx) ctx->comparisons++;
        if (used + cand[i].seat_count <= room_capacity) {
            plan->sections[packed++] = cand[i];
            used += cand[i].seat_count;
            total_score += cand[i].priority_score;
        }
    }

    plan->count = packed;
    plan->room_capacity = room_capacity;
    plan->seats_used = used;
    plan->seats_wasted = room_capacity - used;
    plan->total_score = total_score;
    return true;
}

// Algorithm: Exact O(2^(n/2)) Meet-in-the-Middle Divide-and-Conquer with sorted merge-generation, dominance pruning, and O(|L|+|R|) two-pointer combine.
static bool build_room_dnc(ExamSection* cand, size_t n, uint32_t room_capacity, RoomPlan* plan, CmpCtx* ctx) {
    size_t m = n;
    if (m > MAX_ROOM_SECTIONS) {
        // Prioritize highest-seat / highest-priority sections if input exceeds the 32-section bitmask cap.
        heap_sort_sections_desc(cand, n, ctx);
        m = MAX_ROOM_SECTIONS;
    }

    size_t left_n = m / 2;
    size_t right_n = m - left_n;

    size_t cap_bound = (size_t)room_capacity + 1U;
    size_t max_left = (size_t)1U << left_n;
    if (max_left > cap_bound) max_left = cap_bound;
    size_t max_right = (size_t)1U << right_n;
    if (max_right > cap_bound) max_right = cap_bound;
    size_t max_scratch = (max_left > max_right) ? max_left : max_right;

    size_t bytes = (max_left + max_right + max_scratch) * sizeof(SubsetState);
    SubsetState* left_states = malloc(max_left * sizeof(SubsetState));
    SubsetState* right_states = malloc(max_right * sizeof(SubsetState));
    SubsetState* scratch = malloc(max_scratch * sizeof(SubsetState));
    if (!left_states || !right_states || !scratch) {
        free(left_states);
        free(right_states);
        free(scratch);
        return false;
    }
    if (ctx) ctx->aux_bytes += bytes;

    // 1. Divide & Conquer: generate strictly sorted, dominance-pruned subset tables for both halves in O(2^(n/2)).
    size_t left_len = generate_sorted_subsets(cand, 0, left_n, room_capacity, left_states, scratch, ctx);
    size_t right_len = generate_sorted_subsets(cand, left_n, right_n, room_capacity, right_states, scratch, ctx);

    // 2. Combine: linear O(|L| + |R|) two-pointer scan finding the exact maximum seats_used (tie-breaking on total_score).
    uint32_t best_seats = 0;
    uint32_t best_score = 0;
    uint32_t best_lmask = 0;
    uint32_t best_rmask = 0;

    size_t j = right_len;
    for (size_t i = 0; i < left_len; i++) {
        while (j > 0) {
            if (ctx) ctx->comparisons++;
            if (left_states[i].seats + right_states[j - 1].seats <= room_capacity) {
                break;
            }
            j--;
        }
        if (j == 0) break;

        uint32_t tot_seats = left_states[i].seats + right_states[j - 1].seats;
        uint32_t tot_score = left_states[i].score + right_states[j - 1].score;
        if (tot_seats > best_seats || (tot_seats == best_seats && tot_score > best_score)) {
            best_seats = tot_seats;
            best_score = tot_score;
            best_lmask = left_states[i].mask;
            best_rmask = right_states[j - 1].mask;
        }
    }

    size_t packed = 0;
    for (size_t i = 0; i < left_n; i++) {
        if (best_lmask & (1U << i)) {
            plan->sections[packed++] = cand[i];
        }
    }
    for (size_t r = 0; r < right_n; r++) {
        if (best_rmask & (1U << r)) {
            plan->sections[packed++] = cand[left_n + r];
        }
    }

    plan->count = packed;
    plan->room_capacity = room_capacity;
    plan->seats_used = best_seats;
    plan->seats_wasted = room_capacity - best_seats;
    plan->total_score = best_score;

    free(left_states);
    free(right_states);
    free(scratch);
    return true;
}

// Algorithm: Filters eligible sections for timeslot_id in O(N), invokes Greedy or DnC room planner, and optionally commits removals.
static bool allocate_room_internal(ExamEngine* eng, uint8_t timeslot_id, uint32_t room_capacity,
                                   bool commit_removal, bool use_dnc, RoomPlan* out_plan, CmpCtx* ctx) {
    ctx_reset(ctx);
    if (!eng || !out_plan || room_capacity == 0 || eng->count == 0) return false;
    HighResTimer start = timer_start();

    ExamSection* cand = malloc(eng->count * sizeof(ExamSection));
    if (!cand) return false;

    size_t n = 0;
    for (size_t i = 0; i < eng->count; i++) {
        if (eng->sections[i].timeslot_id == timeslot_id &&
            eng->sections[i].seat_count <= room_capacity) {
            cand[n++] = eng->sections[i];
        }
    }

    if (n == 0) {
        free(cand);
        return false;
    }

    memset(out_plan, 0, sizeof(*out_plan));
    bool ok = use_dnc
        ? build_room_dnc(cand, n, room_capacity, out_plan, ctx)
        : build_room_greedy(cand, n, room_capacity, out_plan, ctx);

    if (ok && commit_removal) {
        for (size_t i = 0; i < out_plan->count; i++) {
            engine_remove_section(eng, out_plan->sections[i].course_id, NULL);
        }
    }

    free(cand);
    if (ctx) ctx->elapsed_ms = elapsed_ms_since(start);
    return ok;
}

// Algorithm: Public entry point assigning exam sections to a room using the O(n log n) in-place Greedy heuristic.
bool engine_allocate_room_greedy(ExamEngine* eng, uint8_t timeslot_id, uint32_t room_capacity,
                                 bool commit_removal, RoomPlan* out_plan, CmpCtx* ctx) {
    return allocate_room_internal(eng, timeslot_id, room_capacity, commit_removal, false, out_plan, ctx);
}

// Algorithm: Public entry point assigning exam sections to a room using exact O(2^(n/2)) Meet-in-the-Middle Divide-and-Conquer.
bool engine_allocate_room_dnc(ExamEngine* eng, uint8_t timeslot_id, uint32_t room_capacity,
                              bool commit_removal, RoomPlan* out_plan, CmpCtx* ctx) {
    return allocate_room_internal(eng, timeslot_id, room_capacity, commit_removal, true, out_plan, ctx);
}
