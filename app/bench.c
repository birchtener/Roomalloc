#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// Algorithm: High-resolution wall-clock timestamp helper returning exact fractional milliseconds.
static double now_ms(void) {
#ifdef _WIN32
    static double freq_ms = 0.0;
    if (freq_ms == 0.0) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        freq_ms = (double)freq.QuadPart / 1000.0;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / freq_ms;
#else
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
#endif
}

typedef enum {
    DIST_RANDOM,
    DIST_SORTED,
    DIST_REVERSE
} InputDist;

// Algorithm: O(log n) high-precision log2(n) helper for theoretical growth-curve ratios without requiring -lm.
static double bench_log2(size_t n) {
    if (n <= 1) return 1.0;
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

// Algorithm: Deterministic O(n) generator creating random, strictly sorted, or strictly reverse-sorted ExamSection datasets.
static void populate_sections(ExamEngine* eng, size_t n, InputDist dist) {
    srand(42U);
    for (size_t i = 0; i < n; i++) {
        ExamSection sec;
        memset(&sec, 0, sizeof(sec));
        if (dist == DIST_SORTED) {
            sec.course_id = (uint32_t)(10000 + i);
            sec.seat_count = (uint16_t)(20 + (i * 450) / (n > 0 ? n : 1));
        } else if (dist == DIST_REVERSE) {
            sec.course_id = (uint32_t)(10000 + (n - 1 - i));
            sec.seat_count = (uint16_t)(470 - (i * 450) / (n > 0 ? n : 1));
        } else {
            sec.course_id = (uint32_t)(10000 + i);
            sec.seat_count = (uint16_t)(20 + (rand() % 450));
        }
        snprintf(sec.course_code, sizeof(sec.course_code), "EX%zu", i);
        sec.priority_score = (uint16_t)(1 + (i % 20));
        sec.timeslot_id = (uint8_t)(i % 4);
        sec.proctors_req = 2;
        engine_add_section(eng, sec, NULL);
    }
}

// Algorithm: Linear O(n) invariant checker verifying non-decreasing (seat_count, course_id) order.
static bool verify_sorted(const ExamEngine* eng) {
    const ExamSection* arr = engine_get_sections(eng);
    size_t n = engine_section_count(eng);
    for (size_t i = 1; i < n; i++) {
        if (arr[i - 1].seat_count > arr[i].seat_count) return false;
        if (arr[i - 1].seat_count == arr[i].seat_count &&
            arr[i - 1].course_id > arr[i].course_id) {
            return false;
        }
    }
    return true;
}

// Algorithm: Benchmarks all five sorting variants across random, sorted, and reverse distributions with averaged clock() timings.
static void bench_sorting(size_t n) {
    const char* algo_names[] = {"Insertion", "MergeRec", "MergeIter", "HeapFloyd", "QuickIntro"};
    const SortAlgo algos[] = {SORT_INSERTION, SORT_MERGE, SORT_MERGE_ITER, SORT_HEAP, SORT_QUICK};
    const char* dist_names[] = {"Random", "Sorted", "Reverse"};
    const InputDist dists[] = {DIST_RANDOM, DIST_SORTED, DIST_REVERSE};

    printf("=== Sorting Benchmark (n = %zu) ===\n", n);
    printf("%-11s %-8s %12s %12s %10s %10s %-4s\n",
           "Algorithm", "Dist", "Comparisons", "Swaps", "AuxBytes", "Time(ms)", "OK");

    for (size_t d = 0; d < 3; d++) {
        for (size_t a = 0; a < 5; a++) {
            // Repeat fast O(n log n) sorts to resolve sub-millisecond timings cleanly.
            size_t trials;
            if (algos[a] == SORT_INSERTION && dists[d] != DIST_SORTED) {
                trials = (n >= 8000) ? 1 : ((n >= 4000) ? 2 : 5);
            } else {
                trials = (n >= 8000) ? 10 : 20;
            }
            CmpCtx last_ctx;
            memset(&last_ctx, 0, sizeof(last_ctx));
            bool ok = true;

            double total_sort_ms = 0.0;
            for (size_t t = 0; t < trials; t++) {
                ExamEngine* eng = engine_create(n * 2);
                populate_sections(eng, n, dists[d]);

                CmpCtx ctx;
                engine_sort_sections(eng, algos[a], &ctx);
                if (!verify_sorted(eng)) ok = false;
                total_sort_ms += ctx.elapsed_ms;
                last_ctx = ctx;
                engine_destroy(eng);
            }
            double avg_ms = total_sort_ms / (double)trials;

            printf("%-11s %-8s %12llu %12llu %10zu %10.4f %-4s\n",
                   algo_names[a], dist_names[d],
                   (unsigned long long)last_ctx.comparisons,
                   (unsigned long long)last_ctx.swaps,
                   last_ctx.aux_bytes, avg_ms, ok ? "YES" : "NO");
        }
    }
    printf("\n");
}

// Algorithm: Multi-n growth-curve sweep reconciling measured operation counts against theoretical n^2 and n*log2(n) curves.
static void bench_sorting_growth_curves(void) {
    const size_t sizes[] = {500, 1000, 2000, 4000, 8000, 16000};
    const char* algo_names[] = {"Insertion", "MergeRec", "MergeIter", "HeapFloyd", "QuickIntro"};
    const SortAlgo algos[] = {SORT_INSERTION, SORT_MERGE, SORT_MERGE_ITER, SORT_HEAP, SORT_QUICK};

    printf("=== Sorting Growth-Curve Alignment (Random Input: n = 500..16,000) ===\n");
    printf("%-11s %-6s %12s %12s %12s %10s\n",
           "Algorithm", "n", "Comparisons", "TheoryRef", "Ratio", "Time(ms)");

    for (size_t a = 0; a < 5; a++) {
        for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
            size_t n = sizes[s];
            size_t trials;
            if (algos[a] == SORT_INSERTION) {
                trials = (n >= 16000) ? 1 : ((n >= 4000) ? 2 : 5);
            } else {
                trials = (n >= 16000) ? 5 : 10;
            }
            double total_ms = 0.0;
            CmpCtx last_ctx;
            memset(&last_ctx, 0, sizeof(last_ctx));
            for (size_t t = 0; t < trials; t++) {
                ExamEngine* eng = engine_create(n * 2);
                populate_sections(eng, n, DIST_RANDOM);

                CmpCtx ctx;
                engine_sort_sections(eng, algos[a], &ctx);
                total_ms += ctx.elapsed_ms;
                last_ctx = ctx;
                engine_destroy(eng);
            }
            double ref = (algos[a] == SORT_INSERTION)
                ? ((double)n * (double)n * 0.25)
                : ((double)n * bench_log2(n));
            double ratio = (ref > 0.0) ? ((double)last_ctx.comparisons / ref) : 0.0;

            printf("%-11s %-6zu %12llu %12.0f %12.3f %10.4f\n",
                   algo_names[a], n,
                   (unsigned long long)last_ctx.comparisons,
                   ref, ratio, total_ms / (double)trials);
        }
    }
    printf("\n");
}

// Algorithm: Automated verification suite for all search edge cases (empty, single, unsorted guard, duplicates, missing).
static void bench_search_edge_cases(void) {
    bool edge_ok = true;
    ExamEngine* e = engine_create(16);
    if (engine_search_linear(e, 100, 0, NULL) != -1) edge_ok = false;
    if (engine_search_binary(e, 100, 0, NULL) != -1) edge_ok = false;
    if (engine_search_binary_recursive(e, 100, 0, NULL) != -1) edge_ok = false;

    ExamSection s1 = {1, "A1", 80, 10, 1, 1};
    ExamSection s2 = {2, "A2", 50, 10, 1, 1};
    ExamSection s3 = {3, "A3", 80, 12, 1, 1};
    engine_add_section(e, s1, NULL);
    if (engine_search_linear(e, 80, 0, NULL) != 0) edge_ok = false;
    if (engine_search_binary(e, 80, 0, NULL) != 0) edge_ok = false;
    if (engine_search_binary_recursive(e, 80, 0, NULL) != 0) edge_ok = false;
    if (engine_search_binary(e, 99, 0, NULL) != -1) edge_ok = false;

    engine_add_section(e, s2, NULL); // breaks sorted order
    engine_add_section(e, s3, NULL);
    if (engine_search_binary(e, 80, 0, NULL) != -1) edge_ok = false; // unsorted guard
    engine_sort_sections(e, SORT_QUICK, NULL);
    int dup_lin = engine_search_linear(e, 80, 0, NULL);
    int dup_bin = engine_search_binary(e, 80, 0, NULL);
    int dup_rec = engine_search_binary_recursive(e, 80, 0, NULL);
    if (dup_lin != 1 || dup_bin != 1 || dup_rec != 1) edge_ok = false;
    engine_destroy(e);

    printf("=== Search Edge-Case Verification Suite ===\n");
    printf("Edge-Case Suite (empty/single/unsorted-guard/duplicate/missing): %s\n\n", edge_ok ? "PASS" : "FAIL");
}

// Algorithm: Compares iterative vs. recursive binary search and sweeps unsorted break-even query counts for a given n.
static void bench_search_breakeven(size_t n) {
    printf("=== Search Benchmark: Iterative vs. Recursive Binary & Break-Even (n = %zu) ===\n", n);

    // 1. Iterative vs. Recursive Binary Search (20,000 queries on sorted n)
    ExamEngine* sorted_eng = engine_create(n * 2);
    populate_sections(sorted_eng, n, DIST_RANDOM);
    engine_sort_sections(sorted_eng, SORT_QUICK, NULL);

    const size_t q_bench = 20000;
    uint64_t iter_comps = 0, rec_comps = 0;
    double t0 = now_ms();
    for (size_t k = 0; k < q_bench; k++) {
        CmpCtx c;
        uint16_t tgt = (uint16_t)(20 + ((k * 37) % 500));
        engine_search_binary(sorted_eng, tgt, 0, &c);
        iter_comps += c.comparisons;
    }
    double iter_ms = now_ms() - t0;

    t0 = now_ms();
    for (size_t k = 0; k < q_bench; k++) {
        CmpCtx c;
        uint16_t tgt = (uint16_t)(20 + ((k * 37) % 500));
        engine_search_binary_recursive(sorted_eng, tgt, 0, &c);
        rec_comps += c.comparisons;
    }
    double rec_ms = now_ms() - t0;
    printf("Binary Search (%zu queries): Iterative avg_comps=%.2f time=%.4f ms | Recursive avg_comps=%.2f time=%.4f ms\n",
           q_bench, (double)iter_comps / (double)q_bench, iter_ms,
           (double)rec_comps / (double)q_bench, rec_ms);
    engine_destroy(sorted_eng);

    // 2. Unsorted Batch Break-Even Sweep (averaged over trials for exact sub-millisecond timing)
    const size_t query_counts[] = {1, 5, 10, 20, 25, 30, 40, 80, 160};
    const size_t bench_trials = (n >= 8000) ? 15 : ((n >= 4000) ? 25 : 50);
    double log2_n = bench_log2(n);
    double q_star = (1.15 * (double)n * log2_n) / ((double)n * 0.5 - (log2_n + 1.0));
    printf("Unsorted Batch Break-Even (n = %zu, theory q* = %.1f, %zu-trial avg):\n", n, q_star, bench_trials);
    printf("%-8s %-10s %14s %14s %11s %12s\n",
           "Queries", "Decided", "LinearComps", "AdaptiveComps", "Linear(ms)", "Adaptive(ms)");

    for (size_t i = 0; i < sizeof(query_counts) / sizeof(query_counts[0]); i++) {
        size_t q = query_counts[i];
        uint16_t* targets = malloc(q * sizeof(uint16_t));
        if (!targets) return;
        for (size_t k = 0; k < q; k++) {
            targets[k] = (k % 2 == 0) ? (uint16_t)(20 + ((k * 37) % 450)) : (uint16_t)(600 + k);
        }

        uint64_t lin_comps = 0;
        double lin_total_ms = 0.0;
        ExamEngine* lin_eng = engine_create(n * 2);
        populate_sections(lin_eng, n, DIST_RANDOM);
        for (size_t tr = 0; tr < bench_trials; tr++) {
            double lt0 = now_ms();
            uint64_t trial_comps = 0;
            for (size_t k = 0; k < q; k++) {
                CmpCtx c;
                engine_search_linear(lin_eng, targets[k], 0, &c);
                trial_comps += c.comparisons;
            }
            lin_total_ms += (now_ms() - lt0);
            lin_comps = trial_comps;
        }
        engine_destroy(lin_eng);

        SearchMode decided = SEARCH_LINEAR;
        uint64_t adp_comps = 0;
        double adp_total_ms = 0.0;
        for (size_t tr = 0; tr < bench_trials; tr++) {
            ExamEngine* adp_eng = engine_create(n * 2);
            populate_sections(adp_eng, n, DIST_RANDOM);
            decided = search_decide(n, q, engine_is_sorted(adp_eng));
            CmpCtx adp_ctx;
            engine_find_sections_batch(adp_eng, targets, q, 0, NULL, &adp_ctx);
            adp_total_ms += adp_ctx.elapsed_ms;
            adp_comps = adp_ctx.comparisons;
            engine_destroy(adp_eng);
        }

        printf("%-8zu %-10s %14llu %14llu %11.4f %12.4f\n",
               q, (decided == SEARCH_BINARY) ? "BINARY" : "LINEAR",
               (unsigned long long)lin_comps,
               (unsigned long long)adp_comps,
               lin_total_ms / (double)bench_trials,
               adp_total_ms / (double)bench_trials);
        free(targets);
    }
    printf("\n");
}

// Algorithm: Comparative hash-table load-factor sweep comparing Linear Probing vs. Double Hashing across alpha in [0.25, 0.90] for a given table capacity.
static void bench_hash_strategy(ProbeStrategy strategy, const char* label, size_t table_cap) {
    const double alphas[] = {0.25, 0.40, 0.55, 0.70, 0.80, 0.90};

    printf("=== Hash Load-Factor Sweep: %s (Table Size m = %zu) ===\n", label, table_cap);
    printf("%-7s %-7s %9s %9s %10s %10s %11s %-9s\n",
           "TargetA", "ActualA", "InsProbes", "HitProbes", "MissProbes", "TheoryMiss", "PostDelMiss", "PostDelOK");

    for (size_t a = 0; a < sizeof(alphas) / sizeof(alphas[0]); a++) {
        size_t count = (size_t)(alphas[a] * (double)table_cap);
        ExamEngine* eng = engine_create(table_cap);
        engine_set_probe_strategy(eng, strategy);
        engine_set_auto_rehash(eng, false);

        uint64_t ins_probes = 0;
        for (size_t i = 0; i < count; i++) {
            ExamSection sec;
            memset(&sec, 0, sizeof(sec));
            sec.course_id = (uint32_t)(50000 + i * 3);
            snprintf(sec.course_code, sizeof(sec.course_code), "HT%zu", i);
            sec.seat_count = (uint16_t)(30 + (i % 200));
            sec.priority_score = 10;
            sec.timeslot_id = 1;
            sec.proctors_req = 1;

            CmpCtx c;
            engine_add_section(eng, sec, &c);
            ins_probes += c.probes;
        }

        double actual_alpha = engine_load_factor(eng);

        uint64_t hit_probes = 0;
        for (size_t i = 0; i < count; i++) {
            CmpCtx c;
            engine_lookup_course(eng, (uint32_t)(50000 + i * 3), NULL, &c);
            hit_probes += c.probes;
        }

        uint64_t miss_probes = 0;
        size_t miss_trials = 500;
        for (size_t i = 0; i < miss_trials; i++) {
            CmpCtx c;
            engine_lookup_course(eng, (uint32_t)(900000 + i), NULL, &c);
            miss_probes += c.probes;
        }

        size_t del_count = count / 10;
        for (size_t i = 0; i < del_count; i++) {
            engine_remove_section(eng, (uint32_t)(50000 + i * 3), NULL);
        }
        bool chain_ok = true;
        for (size_t i = del_count; i < count; i++) {
            if (!engine_lookup_course(eng, (uint32_t)(50000 + i * 3), NULL, NULL)) {
                chain_ok = false;
                break;
            }
        }
        uint64_t post_del_miss = 0;
        for (size_t i = 0; i < miss_trials; i++) {
            CmpCtx c;
            engine_lookup_course(eng, (uint32_t)(950000 + i), NULL, &c);
            post_del_miss += c.probes;
        }

        double one_minus_a = 1.0 - actual_alpha;
        double theory_miss = (strategy == PROBE_LINEAR)
            ? (0.5 * (1.0 + 1.0 / (one_minus_a * one_minus_a)))
            : (1.0 / one_minus_a);

        printf("%-7.2f %-7.3f %9.2f %9.2f %10.2f %10.2f %11.2f %-9s\n",
               alphas[a], actual_alpha,
               (double)ins_probes / (double)count,
               (double)hit_probes / (double)count,
               (double)miss_probes / (double)miss_trials,
               theory_miss,
               (double)post_del_miss / (double)miss_trials,
               chain_ok ? "YES" : "NO");

        engine_destroy(eng);
    }
    printf("\n");
}

// Algorithm: Comparative benchmark evaluating Greedy vs. O(2^(n/2)) Meet-in-the-Middle DnC optimality, memory, and runtime across n.
static void bench_room_allocator(void) {
    const size_t sizes[] = {8, 12, 16, 20, 24, 28, 32};
    const uint32_t room_cap = 500;

    printf("=== Room Allocation Benchmark: Greedy vs. Optimized MitM DnC (Capacity = %u, n = 8..32) ===\n", room_cap);
    printf("%-4s | %-15s %9s %9s %9s | %-15s %9s %9s %9s\n",
           "n", "Greedy Used/W", "G_Comps", "G_AuxB", "G_Time",
           "DnC Used/W", "D_Comps", "D_AuxB", "D_Time");

    for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
        size_t n = sizes[s];
        ExamEngine* eng = engine_create(n * 2);
        srand(100U + (unsigned int)n);
        for (size_t i = 0; i < n; i++) {
            ExamSection sec;
            memset(&sec, 0, sizeof(sec));
            sec.course_id = (uint32_t)(7000 + i);
            snprintf(sec.course_code, sizeof(sec.course_code), "RM%zu", i);
            sec.seat_count = (uint16_t)(45 + (rand() % 180));
            sec.priority_score = (uint16_t)(5 + (i % 15));
            sec.timeslot_id = 1;
            sec.proctors_req = 2;
            engine_add_section(eng, sec, NULL);
        }

        RoomPlan g_plan, d_plan;
        CmpCtx g_ctx, d_ctx;
        const size_t trials = (n >= 28) ? 15 : 50;
        double g_total_ms = 0.0;
        for (size_t t = 0; t < trials; t++) {
            engine_allocate_room_greedy(eng, 1, room_cap, false, &g_plan, &g_ctx);
            g_total_ms += g_ctx.elapsed_ms;
        }
        double g_ms = g_total_ms / (double)trials;

        double d_total_ms = 0.0;
        for (size_t t = 0; t < trials; t++) {
            engine_allocate_room_dnc(eng, 1, room_cap, false, &d_plan, &d_ctx);
            d_total_ms += d_ctx.elapsed_ms;
        }
        double d_ms = d_total_ms / (double)trials;

        char g_buf[32], d_buf[32];
        snprintf(g_buf, sizeof(g_buf), "%u / %u", g_plan.seats_used, g_plan.seats_wasted);
        snprintf(d_buf, sizeof(d_buf), "%u / %u", d_plan.seats_used, d_plan.seats_wasted);

        printf("%-4zu | %-15s %9llu %9zu %9.4f | %-15s %9llu %9zu %9.4f\n",
               n, g_buf, (unsigned long long)g_ctx.comparisons, g_ctx.aux_bytes, g_ms,
               d_buf, (unsigned long long)d_ctx.comparisons, d_ctx.aux_bytes, d_ms);

        engine_destroy(eng);
    }
    printf("\n");
}

// Algorithm: Top-level benchmark runner executing all four rubric empirical evaluation suites across multiple n variants.
int main(void) {
    const size_t sort_sizes[] = {1000, 2000, 4000, 8000};
    for (size_t i = 0; i < sizeof(sort_sizes) / sizeof(sort_sizes[0]); i++) {
        bench_sorting(sort_sizes[i]);
    }

    bench_sorting_growth_curves();

    bench_search_edge_cases();
    const size_t search_sizes[] = {1000, 2000, 4000, 8000};
    for (size_t i = 0; i < sizeof(search_sizes) / sizeof(search_sizes[0]); i++) {
        bench_search_breakeven(search_sizes[i]);
    }

    const size_t hash_caps[] = {2048, 4096, 8192};
    for (size_t i = 0; i < sizeof(hash_caps) / sizeof(hash_caps[0]); i++) {
        bench_hash_strategy(PROBE_LINEAR, "Linear Probing", hash_caps[i]);
        bench_hash_strategy(PROBE_DOUBLE, "Double Hashing", hash_caps[i]);
    }

    bench_room_allocator();
    return 0;
}
