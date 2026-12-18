#include "internal.h"
#include <stdlib.h>
#include <string.h>

#define QUICK_INSERTION_CUTOFF 16

// Algorithm: Constant-time O(1) in-place exchange of two ExamSection records with swap instrumentation.
static inline void swap_sections(ExamSection* a, ExamSection* b, CmpCtx* ctx) {
    if (a == b) return;
    ExamSection tmp = *a;
    *a = *b;
    *b = tmp;
    if (ctx) ctx->swaps++;
}

// Algorithm: Iterative Insertion Sort shifting greater elements right; Omega(n) sorted, Theta(n^2) average/worst, O(1) space.
static void sort_insertion(ExamSection* arr, size_t n, CmpCtx* ctx) {
    for (size_t i = 1; i < n; i++) {
        ExamSection key = arr[i];
        size_t j = i;
        while (j > 0 && cmp_section_seats(&arr[j - 1], &key, ctx) > 0) {
            arr[j] = arr[j - 1];
            if (ctx) ctx->swaps++;
            j--;
        }
        if (j != i) {
            arr[j] = key;
        }
    }
}

// Algorithm: Linear O(n) stable two-way merge from src[0..mid) and src[mid..n) directly into dst[0..n) with zero write-back copy.
static void merge_into(ExamSection* dst, const ExamSection* src, size_t mid, size_t n, CmpCtx* ctx) {
    size_t i = 0;
    size_t j = mid;
    size_t k = 0;

    while (i < mid && j < n) {
        if (cmp_section_seats(&src[i], &src[j], ctx) <= 0) {
            dst[k++] = src[i++];
        } else {
            dst[k++] = src[j++];
        }
        if (ctx) ctx->swaps++;
    }
    while (i < mid) {
        dst[k++] = src[i++];
        if (ctx) ctx->swaps++;
    }
    while (j < n) {
        dst[k++] = src[j++];
        if (ctx) ctx->swaps++;
    }
}

// Algorithm: Top-down recursive ping-pong Merge Sort alternating src/dst roles to eliminate per-level memcpy; Theta(n log n) time, O(n) aux.
static void sort_merge_pingpong(ExamSection* dst, ExamSection* src, size_t n, CmpCtx* ctx) {
    if (n < 2) return;
    size_t mid = n / 2;
    sort_merge_pingpong(src, dst, mid, ctx);
    sort_merge_pingpong(src + mid, dst + mid, n - mid, ctx);
    merge_into(dst, src, mid, n, ctx);
}

// Algorithm: Recursive Merge Sort allocating one O(n) auxiliary buffer, copying once for ping-pong recursion, and freeing cleanly.
static bool sort_merge_recursive(ExamSection* arr, size_t n, CmpCtx* ctx) {
    if (n < 2) return true;
    size_t bytes = n * sizeof(ExamSection);
    ExamSection* tmp = malloc(bytes);
    if (!tmp) return false;
    if (ctx) ctx->aux_bytes += bytes;

    memcpy(tmp, arr, bytes);
    sort_merge_pingpong(arr, tmp, n, ctx);
    free(tmp);
    return true;
}

// Algorithm: Bottom-up iterative ping-pong Merge Sort with O(1) call stack, Theta(n log n) worst/average/best time, and O(n) aux space.
static bool sort_merge_iterative(ExamSection* arr, size_t n, CmpCtx* ctx) {
    if (n < 2) return true;
    size_t bytes = n * sizeof(ExamSection);
    ExamSection* tmp = malloc(bytes);
    if (!tmp) return false;
    if (ctx) ctx->aux_bytes += bytes;

    ExamSection* src = arr;
    ExamSection* dst = tmp;

    for (size_t width = 1; width < n; width <<= 1) {
        for (size_t left = 0; left < n; left += 2 * width) {
            size_t mid = left + width;
            if (mid > n) mid = n;
            size_t right = left + 2 * width;
            if (right > n) right = n;

            if (mid < right) {
                merge_into(dst + left, src + left, mid - left, right - left, ctx);
            } else {
                memcpy(dst + left, src + left, (right - left) * sizeof(ExamSection));
            }
        }
        ExamSection* swap_buf = src;
        src = dst;
        dst = swap_buf;
    }

    if (src != arr) {
        memcpy(arr, src, bytes);
    }
    free(tmp);
    return true;
}

// Algorithm: Hole-shifting max-heap sift-down for bottom-up heap construction in O(log n) worst time and O(1) space.
static void sift_down_hole(ExamSection* arr, size_t n, size_t root, CmpCtx* ctx) {
    ExamSection val = arr[root];
    size_t hole = root;
    while (2 * hole + 1 < n) {
        size_t child = 2 * hole + 1;
        if (child + 1 < n && cmp_section_seats(&arr[child + 1], &arr[child], ctx) > 0) {
            child++;
        }
        if (cmp_section_seats(&arr[child], &val, ctx) <= 0) {
            break;
        }
        arr[hole] = arr[child];
        if (ctx) ctx->swaps++;
        hole = child;
    }
    arr[hole] = val;
}

// Algorithm: Floyd's bounce-free bottom-up sift-down sinking the hole to a leaf (1 cmp/level) then sifting val up; halves extraction comparisons.
static void sift_down_floyd(ExamSection* arr, size_t heap_n, ExamSection val, CmpCtx* ctx) {
    size_t hole = 0;
    while (2 * hole + 2 < heap_n) {
        size_t child = 2 * hole + 1;
        if (cmp_section_seats(&arr[child + 1], &arr[child], ctx) > 0) {
            child++;
        }
        arr[hole] = arr[child];
        if (ctx) ctx->swaps++;
        hole = child;
    }
    if (2 * hole + 1 < heap_n) {
        size_t child = 2 * hole + 1;
        arr[hole] = arr[child];
        if (ctx) ctx->swaps++;
        hole = child;
    }

    while (hole > 0) {
        size_t parent = (hole - 1) / 2;
        if (cmp_section_seats(&arr[parent], &val, ctx) >= 0) {
            break;
        }
        arr[hole] = arr[parent];
        if (ctx) ctx->swaps++;
        hole = parent;
    }
    arr[hole] = val;
}

// Algorithm: In-place Heap Sort using Floyd's O(n) heapify and bounce-free extraction in Theta(n log n) worst/average time and O(1) space.
static void sort_heap(ExamSection* arr, size_t n, CmpCtx* ctx) {
    if (n < 2) return;
    for (size_t i = n / 2; i > 0; i--) {
        sift_down_hole(arr, n, i - 1, ctx);
    }
    for (size_t end = n - 1; end > 0; end--) {
        ExamSection last = arr[end];
        arr[end] = arr[0];
        if (ctx) ctx->swaps++;
        sift_down_floyd(arr, end, last, ctx);
    }
}

// Algorithm: Introsort (Median-of-Three Quick Sort with insertion cutoff, smaller-first recursion, and Heap Sort depth fallback) guaranteeing O(n log n) worst-case and O(log n) stack.
static void introsort_loop(ExamSection* arr, size_t n, size_t depth_limit, CmpCtx* ctx) {
    while (n > QUICK_INSERTION_CUTOFF) {
        if (depth_limit == 0) {
            sort_heap(arr, n, ctx);
            return;
        }
        depth_limit--;

        size_t mid = n / 2;
        if (cmp_section_seats(&arr[mid], &arr[0], ctx) < 0) {
            swap_sections(&arr[0], &arr[mid], ctx);
        }
        if (cmp_section_seats(&arr[n - 1], &arr[0], ctx) < 0) {
            swap_sections(&arr[0], &arr[n - 1], ctx);
        }
        if (cmp_section_seats(&arr[n - 1], &arr[mid], ctx) < 0) {
            swap_sections(&arr[mid], &arr[n - 1], ctx);
        }

        swap_sections(&arr[mid], &arr[n - 2], ctx);
        ExamSection pivot = arr[n - 2];

        size_t i = 0;
        size_t j = n - 2;
        for (;;) {
            while (cmp_section_seats(&arr[++i], &pivot, ctx) < 0) {}
            while (cmp_section_seats(&arr[--j], &pivot, ctx) > 0) {}
            if (i >= j) break;
            swap_sections(&arr[i], &arr[j], ctx);
        }
        swap_sections(&arr[i], &arr[n - 2], ctx);

        size_t left_n = i;
        size_t right_n = n - i - 1;
        if (left_n < right_n) {
            introsort_loop(arr, left_n, depth_limit, ctx);
            arr += i + 1;
            n = right_n;
        } else {
            introsort_loop(arr + i + 1, right_n, depth_limit, ctx);
            n = left_n;
        }
    }
    sort_insertion(arr, n, ctx);
}

// Algorithm: Computes Introsort recursion depth budget 2*floor(log2(n)) and launches introsort_loop in O(n log n) worst-case time.
void internal_quick_sort(ExamSection* arr, size_t n, CmpCtx* ctx) {
    if (n < 2) return;
    size_t depth = 0;
    for (size_t m = n; m > 1; m >>= 1) {
        depth++;
    }
    introsort_loop(arr, n, 2 * depth, ctx);
}

// Algorithm: Dispatches the chosen sorting algorithm with clock() timing, marks sorted state on success, and resynchronizes hash table array indices.
void engine_sort_sections(ExamEngine* eng, SortAlgo algo, CmpCtx* ctx) {
    ctx_reset(ctx);
    if (!eng) return;
    if (eng->count < 2) {
        eng->is_sorted_by_seats = true;
        return;
    }

    bool ok = true;
    HighResTimer start = timer_start();
    switch (algo) {
        case SORT_INSERTION:
            sort_insertion(eng->sections, eng->count, ctx);
            break;
        case SORT_MERGE:
            ok = sort_merge_recursive(eng->sections, eng->count, ctx);
            break;
        case SORT_MERGE_ITER:
            ok = sort_merge_iterative(eng->sections, eng->count, ctx);
            break;
        case SORT_HEAP:
            sort_heap(eng->sections, eng->count, ctx);
            break;
        case SORT_QUICK:
            internal_quick_sort(eng->sections, eng->count, ctx);
            break;
    }
    if (ctx) ctx->elapsed_ms = elapsed_ms_since(start);

    if (ok) {
        eng->is_sorted_by_seats = true;
        ht_sync_indices(eng);
    }
}
