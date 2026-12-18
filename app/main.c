#include "engine.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

static const char* kSubjectCodes[] = {
    "CSC102", "CSC103", "CSC104", "ITE10", "ITE11", "ITE12",
    "ITE13",  "ITE14",  "ITE15",  "ITE16", "ITE17", "ITE18"
};
static const size_t kSubjectCount = sizeof(kSubjectCodes) / sizeof(kSubjectCodes[0]);

// Algorithm: Safe line reader trimming UTF-8 BOM and trailing CR/LF in O(L) time; returns false on EOF.
static bool read_line(const char* prompt, char* buf, size_t buf_sz) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)buf_sz, stdin)) {
        return false;
    }
    if ((unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, strlen(buf + 3) + 1);
    }
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
        buf[--len] = '\0';
    }
    return true;
}

// Algorithm: Validated unsigned integer parser supporting optional default value on empty input.
static bool read_uint(const char* prompt, uint32_t min_val, uint32_t max_val,
                      bool allow_default, uint32_t def_val, uint32_t* out_val) {
    char line[128];
    for (;;) {
        if (!read_line(prompt, line, sizeof(line))) {
            return false;
        }
        const char* p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') {
            if (allow_default) {
                *out_val = def_val;
                return true;
            }
            printf("  Please enter a value between %u and %u.\n", min_val, max_val);
            continue;
        }
        char* end = NULL;
        errno = 0;
        unsigned long v = strtoul(p, &end, 10);
        while (end && *end && isspace((unsigned char)*end)) end++;
        if (errno != 0 || end == p || *end != '\0' || v < min_val || v > max_val) {
            printf("  Invalid input. Enter a whole number in [%u, %u].\n", min_val, max_val);
            continue;
        }
        *out_val = (uint32_t)v;
        return true;
    }
}

// Algorithm: Aligned developer-metrics printer displaying CmpCtx counters only when show_dev is enabled.
static void print_dev_metrics(bool show_dev, const char* op, const CmpCtx* ctx, const ExamEngine* eng) {
    if (!show_dev || !ctx) return;
    printf("\n  [Dev Metrics: %s]\n", op);
    printf("  %-12s | %-10s | %-10s | %-10s | %-7s | %-10s\n",
           "Comparisons", "Swaps", "Probes", "Aux Bytes", "Alpha", "Time (ms)");
    printf("  -------------+------------+------------+------------+---------+-----------\n");
    printf("  %-12llu | %-10llu | %-10llu | %-10zu | %-7.3f | %-10.4f\n",
           (unsigned long long)ctx->comparisons,
           (unsigned long long)ctx->swaps,
           (unsigned long long)ctx->probes,
           ctx->aux_bytes,
           eng ? engine_load_factor(eng) : 0.0,
           ctx->elapsed_ms);
}

// Algorithm: Deterministic O(n) fixture loader populating 12 exam sections using the specified CSC/ITE subject codes across two timeslots.
static size_t seed_exam_sections(ExamEngine* eng) {
    const uint16_t preset_seats[] = {
        200, 150, 150, 120, 95, 85, 75, 65, 60, 55,
        180, 140
    };
    size_t added = 0;

    for (size_t i = 0; i < kSubjectCount; i++) {
        ExamSection sec;
        memset(&sec, 0, sizeof(sec));
        sec.course_id = (uint32_t)(2000 + i);
        snprintf(sec.course_code, sizeof(sec.course_code), "%s", kSubjectCodes[i]);
        sec.seat_count = preset_seats[i];
        sec.priority_score = (uint16_t)(10 + (i % 4) * 5);
        sec.timeslot_id = (uint8_t)(i < 10 ? 1 : 2);
        sec.proctors_req = (uint8_t)(1 + sec.seat_count / 60);
        if (engine_add_section(eng, sec, NULL)) {
            added++;
        }
    }
    return added;
}

// Algorithm: Linear O(n) scan finding the next unused course_id above all existing sections for collision-free random generation.
static uint32_t next_available_course_id(const ExamEngine* eng) {
    uint32_t max_id = 3000;
    size_t n = engine_section_count(eng);
    const ExamSection* arr = engine_get_sections(eng);
    for (size_t i = 0; i < n; i++) {
        if (arr[i].course_id >= max_id) {
            max_id = arr[i].course_id + 1;
        }
    }
    return max_id;
}

// Algorithm: Aligned single-record card printer for clean user-facing inspection of an ExamSection.
static void print_section_card(const ExamSection* s) {
    printf("  +-------------------+------------------------+\n");
    printf("  | %-17s | %-22u |\n", "Course ID", s->course_id);
    printf("  | %-17s | %-22s |\n", "Subject Code", s->course_code);
    printf("  | %-17s | %-22u |\n", "Seat Count", s->seat_count);
    printf("  | %-17s | %-22u |\n", "Priority Score", s->priority_score);
    printf("  | %-17s | %-22u |\n", "Timeslot", s->timeslot_id);
    printf("  | %-17s | %-22u |\n", "Proctors Needed", s->proctors_req);
    printf("  +-------------------+------------------------+\n");
}

// Algorithm: Linear O(k) formatter printing an aligned RoomPlan summary and optional developer instrumentation metrics.
static void print_plan_summary(const char* label, const RoomPlan* plan) {
    printf("  %-18s | %6u / %-6u | %7u | %8u | %zu section(s)\n",
           label, plan->seats_used, plan->room_capacity,
           plan->seats_wasted, plan->total_score, plan->count);
    printf("    Assigned: ");
    for (size_t i = 0; i < plan->count; i++) {
        printf("%s(%u)%s", plan->sections[i].course_code, plan->sections[i].seat_count,
               (i + 1 < plan->count) ? ", " : "");
    }
    printf("\n");
}

// Algorithm: Interactive O(k) random data generator with user-definable scope (count, IDs, custom subjects, seat/priority/timeslot/proctor ranges).
static void menu_generate_random_sections(ExamEngine* eng, bool show_dev) {
    uint32_t count = 10, dist = 1, min_seats = 25, max_seats = 220;
    uint32_t min_prio = 5, max_prio = 30, min_ts = 1, max_ts = 4;
    uint32_t base_id = next_available_course_id(eng);
    uint32_t seed = 0;

    printf("\n--- Generate Custom Random Sections ---\n");
    if (!read_uint("  Number of sections (1..10000) [10]: ", 1, 10000, true, 10, &count)) return;

    char id_prompt[96];
    snprintf(id_prompt, sizeof(id_prompt), "  Starting Course ID (1..4000000000) [%u]: ", base_id);
    if (!read_uint(id_prompt, 1, 4000000000U, true, base_id, &base_id)) return;

    // Allow custom comma-separated subject codes or default CSC/ITE list
    char subj_line[512];
    const char* custom_ptrs[64];
    size_t custom_count = 0;
    if (!read_line("  Subject codes (comma-separated, Enter = CSC/ITE defaults): ", subj_line, sizeof(subj_line))) return;
    if (subj_line[0] != '\0') {
        char* p = subj_line;
        while (*p && custom_count < 64) {
            while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
            if (!*p) break;
            char* start = p;
            while (*p && *p != ',') p++;
            char* end = p;
            while (end > start && isspace((unsigned char)*(end - 1))) end--;
            if (*p == ',') p++;
            *end = '\0';
            if (start[0] != '\0') {
                custom_ptrs[custom_count++] = start;
            }
        }
    }
    const char* const* pool = (custom_count > 0) ? custom_ptrs : kSubjectCodes;
    size_t pool_count = (custom_count > 0) ? custom_count : kSubjectCount;

    printf("  Seat order: 1 = Random  |  2 = Ascending  |  3 = Descending\n");
    if (!read_uint("  Select order [1]: ", 1, 3, true, 1, &dist)) return;
    if (!read_uint("  Minimum seats (1..65535) [25]: ", 1, 65535, true, 25, &min_seats)) return;
    if (!read_uint("  Maximum seats (min..65535) [220]: ", min_seats, 65535, true,
                   (max_seats < min_seats ? min_seats : max_seats), &max_seats)) return;
    if (!read_uint("  Minimum priority score (0..65535) [5]: ", 0, 65535, true, 5, &min_prio)) return;
    if (!read_uint("  Maximum priority score (min..65535) [30]: ", min_prio, 65535, true,
                   (max_prio < min_prio ? min_prio : max_prio), &max_prio)) return;
    if (!read_uint("  Minimum timeslot (1..255) [1]: ", 1, 255, true, 1, &min_ts)) return;
    if (!read_uint("  Maximum timeslot (min..255) [4]: ", min_ts, 255, true,
                   (max_ts < min_ts ? min_ts : max_ts), &max_ts)) return;
    if (show_dev) {
        if (!read_uint("  RNG Seed (0 = current time) [0]: ", 0, 4000000000U, true, 0, &seed)) return;
    }

    srand(seed == 0 ? (unsigned int)time(NULL) : seed);
    uint32_t seat_span = (max_seats > min_seats) ? (max_seats - min_seats) : 0U;
    uint32_t prio_span = (max_prio > min_prio) ? (max_prio - min_prio) : 0U;
    uint32_t ts_span = (max_ts > min_ts) ? (max_ts - min_ts) : 0U;

    size_t added = 0;
    uint32_t cur_id = base_id;
    CmpCtx agg;
    memset(&agg, 0, sizeof(agg));

    for (uint32_t i = 0; i < count; i++) {
        ExamSection sec;
        memset(&sec, 0, sizeof(sec));
        while (engine_lookup_course(eng, cur_id, NULL, NULL)) {
            cur_id++;
        }
        sec.course_id = cur_id++;

        const char* subj = pool[i % pool_count];
        uint32_t sec_num = (i / (uint32_t)pool_count) + 1U;
        if (count <= pool_count) {
            snprintf(sec.course_code, sizeof(sec.course_code), "%.23s", subj);
        } else {
            snprintf(sec.course_code, sizeof(sec.course_code), "%.11s-S%u", subj, sec_num);
        }

        if (seat_span == 0U) {
            sec.seat_count = (uint16_t)min_seats;
        } else if (dist == 2) {
            sec.seat_count = (uint16_t)(min_seats + (uint32_t)(((uint64_t)i * seat_span) / (count > 1 ? count - 1 : 1)));
        } else if (dist == 3) {
            sec.seat_count = (uint16_t)(max_seats - (uint32_t)(((uint64_t)i * seat_span) / (count > 1 ? count - 1 : 1)));
        } else {
            sec.seat_count = (uint16_t)(min_seats + ((uint32_t)rand() % (seat_span + 1U)));
        }
        sec.priority_score = (uint16_t)(min_prio + (prio_span > 0 ? ((uint32_t)rand() % (prio_span + 1U)) : 0U));
        sec.timeslot_id = (uint8_t)(min_ts + (ts_span > 0 ? ((uint32_t)rand() % (ts_span + 1U)) : 0U));
        sec.proctors_req = (uint8_t)(1 + sec.seat_count / 60);

        CmpCtx ctx;
        if (engine_add_section(eng, sec, &ctx)) {
            added++;
            agg.probes += ctx.probes;
            agg.elapsed_ms += ctx.elapsed_ms;
        }
    }

    printf("\n  [OK] Generated %zu section(s) using %zu subject code(s) (seats %u..%u, timeslots %u..%u).\n",
           added, pool_count, min_seats, max_seats, min_ts, max_ts);
    print_dev_metrics(show_dev, "Generate Random Sections", &agg, eng);
}

// Algorithm: Linear O(n) formatted table printer displaying all ExamSection records cleanly aligned.
static void menu_list_sections(const ExamEngine* eng) {
    size_t n = engine_section_count(eng);
    if (n == 0) {
        printf("\n  No exam sections found. Use Option 1 or 9 to add sections.\n");
        return;
    }
    const ExamSection* arr = engine_get_sections(eng);
    printf("\n  %-5s | %-10s | %-12s | %6s | %8s | %8s | %8s\n",
           "#", "Course ID", "Subject", "Seats", "Priority", "Timeslot", "Proctors");
    printf("  ------+------------+--------------+--------+----------+----------+---------\n");
    for (size_t i = 0; i < n; i++) {
        printf("  %-5zu | %-10u | %-12s | %6u | %8u | %8u | %8u\n",
               i + 1, arr[i].course_id, arr[i].course_code,
               arr[i].seat_count, arr[i].priority_score,
               arr[i].timeslot_id, arr[i].proctors_req);
    }
    printf("  Total: %zu section(s)\n", n);
}

// Algorithm: Interactive CREATE handler supporting either manual entry or random section generation.
static void menu_create_section(ExamEngine* eng, bool show_dev) {
    printf("\n--- Add Exam Section(s) ---\n");
    printf("  1. Enter section manually\n");
    printf("  2. Generate random section(s)\n");
    uint32_t mode = 1;
    if (!read_uint("  Choose option [1]: ", 1, 2, true, 1, &mode)) return;
    if (mode == 2) {
        menu_generate_random_sections(eng, show_dev);
        return;
    }

    ExamSection sec;
    memset(&sec, 0, sizeof(sec));
    uint32_t v = 0;
    char code[64];

    if (!read_uint("  Course ID (e.g. 3001): ", 1, 4000000000U, false, 0, &v)) return;
    sec.course_id = v;

    if (!read_line("  Subject Code (e.g. ITE14): ", code, sizeof(code))) return;
    if (code[0] == '\0') {
        snprintf(sec.course_code, sizeof(sec.course_code), "SUBJ%u", sec.course_id);
    } else {
        snprintf(sec.course_code, sizeof(sec.course_code), "%.23s", code);
    }

    if (!read_uint("  Seat Count (1..65535): ", 1, 65535, false, 0, &v)) return;
    sec.seat_count = (uint16_t)v;
    if (!read_uint("  Priority Score (0..65535) [10]: ", 0, 65535, true, 10, &v)) return;
    sec.priority_score = (uint16_t)v;
    if (!read_uint("  Timeslot (1..255) [1]: ", 1, 255, true, 1, &v)) return;
    sec.timeslot_id = (uint8_t)v;
    if (!read_uint("  Proctors Needed (1..255) [2]: ", 1, 255, true, 2, &v)) return;
    sec.proctors_req = (uint8_t)v;

    CmpCtx ctx;
    if (engine_add_section(eng, sec, &ctx)) {
        printf("\n  [OK] Added %s (ID: %u, Seats: %u, Timeslot: %u).\n",
               sec.course_code, sec.course_id, sec.seat_count, sec.timeslot_id);
    } else {
        printf("\n  [ERROR] Could not add Course ID %u (ID may already exist).\n", sec.course_id);
    }
    print_dev_metrics(show_dev, "Create Section", &ctx, eng);
}

// Algorithm: Interactive READ handler performing O(1) average hash lookup by course_id.
static void menu_lookup_section(const ExamEngine* eng, bool show_dev) {
    uint32_t cid = 0;
    printf("\n--- Find Section by Course ID ---\n");
    if (!read_uint("  Course ID: ", 1, 4000000000U, false, 0, &cid)) return;

    ExamSection found;
    CmpCtx ctx;
    if (engine_lookup_course(eng, cid, &found, &ctx)) {
        printf("\n");
        print_section_card(&found);
    } else {
        printf("\n  No section found with Course ID %u.\n", cid);
    }
    print_dev_metrics(show_dev, "Hash Lookup", &ctx, eng);
}

// Algorithm: Interactive UPDATE handler modifying an existing ExamSection in O(1) average time.
static void menu_update_section(ExamEngine* eng, bool show_dev) {
    uint32_t cid = 0;
    printf("\n--- Update Section ---\n");
    if (!read_uint("  Course ID to update: ", 1, 4000000000U, false, 0, &cid)) return;

    ExamSection cur;
    if (!engine_lookup_course(eng, cid, &cur, NULL)) {
        printf("\n  No section found with Course ID %u.\n", cid);
        return;
    }

    printf("\n");
    print_section_card(&cur);
    printf("  Press Enter to keep any current value.\n");

    char buf[64];
    char prompt[128];
    snprintf(prompt, sizeof(prompt), "  Subject Code [%s]: ", cur.course_code);
    if (!read_line(prompt, buf, sizeof(buf))) return;
    if (buf[0] != '\0') {
        snprintf(cur.course_code, sizeof(cur.course_code), "%.23s", buf);
    }

    uint32_t v = 0;
    snprintf(prompt, sizeof(prompt), "  Seat Count [%u]: ", cur.seat_count);
    if (!read_uint(prompt, 1, 65535, true, cur.seat_count, &v)) return;
    cur.seat_count = (uint16_t)v;

    snprintf(prompt, sizeof(prompt), "  Priority Score [%u]: ", cur.priority_score);
    if (!read_uint(prompt, 0, 65535, true, cur.priority_score, &v)) return;
    cur.priority_score = (uint16_t)v;

    snprintf(prompt, sizeof(prompt), "  Timeslot [%u]: ", cur.timeslot_id);
    if (!read_uint(prompt, 1, 255, true, cur.timeslot_id, &v)) return;
    cur.timeslot_id = (uint8_t)v;

    snprintf(prompt, sizeof(prompt), "  Proctors Needed [%u]: ", cur.proctors_req);
    if (!read_uint(prompt, 1, 255, true, cur.proctors_req, &v)) return;
    cur.proctors_req = (uint8_t)v;

    CmpCtx ctx;
    if (engine_update_section(eng, cur, &ctx)) {
        printf("\n  [OK] Updated Course ID %u (%s, %u seats).\n",
               cur.course_id, cur.course_code, cur.seat_count);
    } else {
        printf("\n  [ERROR] Update failed for Course ID %u.\n", cid);
    }
    print_dev_metrics(show_dev, "Update Section", &ctx, eng);
}

// Algorithm: Interactive DELETE handler removing an ExamSection via tombstone + swap-with-last in O(1) average time.
static void menu_delete_section(ExamEngine* eng, bool show_dev) {
    uint32_t cid = 0;
    printf("\n--- Remove Section ---\n");
    if (!read_uint("  Course ID to remove: ", 1, 4000000000U, false, 0, &cid)) return;

    CmpCtx ctx;
    if (engine_remove_section(eng, cid, &ctx)) {
        printf("\n  [OK] Removed Course ID %u (%zu section(s) remaining).\n",
               cid, engine_section_count(eng));
    } else {
        printf("\n  No section found with Course ID %u.\n", cid);
    }
    print_dev_metrics(show_dev, "Remove Section", &ctx, eng);
}

// Algorithm: Interactive Sort menu dispatching any of the five instrumented sorting algorithms.
static void menu_sort_sections(ExamEngine* eng, bool show_dev) {
    printf("\n--- Sort Sections by Seat Count ---\n");
    printf("  1. Insertion Sort\n");
    printf("  2. Merge Sort (Recursive)\n");
    printf("  3. Merge Sort (Iterative)\n");
    printf("  4. Heap Sort\n");
    printf("  5. Quick Sort (Recommended)\n");

    uint32_t choice = 5;
    if (!read_uint("  Select method [5]: ", 1, 5, true, 5, &choice)) return;

    const SortAlgo algos[] = {SORT_INSERTION, SORT_MERGE, SORT_MERGE_ITER, SORT_HEAP, SORT_QUICK};
    const char* names[] = {"Insertion Sort", "Merge Sort (Rec)", "Merge Sort (Iter)", "Heap Sort (Floyd)", "Quick Sort (Intro)"};

    CmpCtx ctx;
    engine_sort_sections(eng, algos[choice - 1], &ctx);
    printf("\n  [OK] Sorted %zu section(s) by seat count using %s.\n",
           engine_section_count(eng), names[choice - 1]);
    print_dev_metrics(show_dev, names[choice - 1], &ctx, eng);
}

// Algorithm: Interactive Search menu supporting Linear, Binary (Iter/Rec), and Adaptive runtime dispatch.
static void menu_search_seats(ExamEngine* eng, bool show_dev) {
    printf("\n--- Search Section by Seat Count ---\n");
    uint32_t target = 0, tol = 0, mode = 4;
    if (!read_uint("  Target Seat Count: ", 0, 65535, false, 0, &target)) return;
    if (!read_uint("  Allowed +/- Tolerance [0]: ", 0, 65535, true, 0, &tol)) return;

    if (show_dev) {
        printf("  Method: 1 = Linear  |  2 = Binary (Iter)  |  3 = Binary (Rec)  |  4 = Auto [4]\n");
        if (!read_uint("  Select method [4]: ", 1, 4, true, 4, &mode)) return;
    }

    CmpCtx ctx;
    int idx = -1;
    const char* label = "Auto Search";
    if (mode == 1) {
        label = "Linear Search";
        idx = engine_search_linear(eng, (uint16_t)target, (uint16_t)tol, &ctx);
    } else if (mode == 2) {
        label = "Binary Search (Iter)";
        idx = engine_search_binary(eng, (uint16_t)target, (uint16_t)tol, &ctx);
    } else if (mode == 3) {
        label = "Binary Search (Rec)";
        idx = engine_search_binary_recursive(eng, (uint16_t)target, (uint16_t)tol, &ctx);
    } else {
        SearchMode decided = search_decide(engine_section_count(eng), 1, engine_is_sorted(eng));
        label = (decided == SEARCH_BINARY) ? "Auto -> Binary Search" : "Auto -> Linear Search";
        idx = engine_find_section_by_seats(eng, (uint16_t)target, (uint16_t)tol, &ctx);
    }

    if (idx >= 0) {
        const ExamSection* s = &engine_get_sections(eng)[idx];
        printf("\n  [FOUND] Match at row #%d:\n", idx + 1);
        print_section_card(s);
    } else if ((mode == 2 || mode == 3) && !engine_is_sorted(eng)) {
        printf("\n  [NOTICE] Sections must be sorted first to use Binary Search (use Option 6).\n");
    } else {
        printf("\n  No section found with seats in [%u..%u].\n",
               (target > tol ? target - tol : 0U), target + tol);
    }
    print_dev_metrics(show_dev, label, &ctx, eng);
}

// Algorithm: Interactive Room Allocator comparing Greedy vs. exact Meet-in-the-Middle DnC with aligned output.
static void menu_allocate_room(ExamEngine* eng, bool show_dev) {
    uint32_t ts = 1, cap = 300, commit = 0;
    printf("\n--- Assign Exam Room ---\n");
    if (!read_uint("  Timeslot (1..255) [1]: ", 1, 255, true, 1, &ts)) return;
    if (!read_uint("  Room Capacity (1..100000) [300]: ", 1, 100000, true, 300, &cap)) return;
    if (!read_uint("  Remove assigned sections from pool? (0 = No, 1 = Yes) [0]: ", 0, 1, true, 0, &commit)) return;

    RoomPlan g_plan, d_plan;
    CmpCtx g_ctx, d_ctx;
    bool g_ok = engine_allocate_room_greedy(eng, (uint8_t)ts, cap, false, &g_plan, &g_ctx);
    bool d_ok = engine_allocate_room_dnc(eng, (uint8_t)ts, cap, commit != 0, &d_plan, &d_ctx);

    if (!g_ok && !d_ok) {
        printf("\n  No eligible sections in Timeslot %u fit within %u seats.\n", ts, cap);
        return;
    }

    printf("\n  %-18s | %-15s | %7s | %8s | %s\n",
           "Strategy", "Seats Used", "Wasted", "Priority", "Count");
    printf("  -------------------+-----------------+---------+----------+--------------\n");
    if (g_ok) print_plan_summary("Greedy (Fast)", &g_plan);
    if (d_ok) print_plan_summary(commit ? "Optimal (Saved)" : "Optimal (Exact)", &d_plan);

    if (show_dev) {
        printf("\n  [Dev Metrics: Room Allocation]\n");
        printf("  %-18s | %-12s | %-12s | %-10s\n",
               "Strategy", "Comparisons", "Aux Bytes", "Time (ms)");
        printf("  -------------------+--------------+--------------+-----------\n");
        if (g_ok) {
            printf("  %-18s | %-12llu | %-12zu | %-10.4f\n",
                   "Greedy O(n log n)", (unsigned long long)g_ctx.comparisons, g_ctx.aux_bytes, g_ctx.elapsed_ms);
        }
        if (d_ok) {
            printf("  %-18s | %-12llu | %-12zu | %-10.4f\n",
                   "DnC MitM O(2^n/2)", (unsigned long long)d_ctx.comparisons, d_ctx.aux_bytes, d_ctx.elapsed_ms);
        }
    }
}

// Algorithm: Creates the export/ directory if it does not already exist (cross-platform Windows/POSIX).
static void ensure_export_dir(void) {
#ifdef _WIN32
    (void)_mkdir("export");
#else
    (void)mkdir("export", 0755);
#endif
}

// Algorithm: Interactive CSV export handler writing all sections into export/<filename>.csv in O(n) time.
static void menu_export_csv(const ExamEngine* eng, bool show_dev) {
    if (engine_section_count(eng) == 0) {
        printf("\n  No sections to export. Add or generate sections first.\n");
        return;
    }

    char name[192];
    printf("\n--- Export Sections to CSV (export/ folder) ---\n");
    if (!read_line("  Filename [sections.csv]: ", name, sizeof(name))) return;
    if (name[0] == '\0') {
        snprintf(name, sizeof(name), "sections.csv");
    }

    // Append .csv if not already present
    size_t len = strlen(name);
    bool has_csv = (len >= 4 &&
                    tolower((unsigned char)name[len - 4]) == '.' &&
                    tolower((unsigned char)name[len - 3]) == 'c' &&
                    tolower((unsigned char)name[len - 2]) == 's' &&
                    tolower((unsigned char)name[len - 1]) == 'v');

    ensure_export_dir();
    char full_path[256];
    bool has_dir = (strchr(name, '/') != NULL || strchr(name, '\\') != NULL);
    if (has_dir) {
        snprintf(full_path, sizeof(full_path), "%s%s", name, has_csv ? "" : ".csv");
    } else {
        snprintf(full_path, sizeof(full_path), "export/%s%s", name, has_csv ? "" : ".csv");
    }

    CmpCtx ctx;
    size_t saved = engine_save_csv(eng, full_path, &ctx);
    if (saved > 0) {
        printf("\n  [OK] Exported %zu section(s) to '%s'.\n", saved, full_path);
    } else {
        printf("\n  [ERROR] Failed to write CSV file '%s'.\n", full_path);
    }
    print_dev_metrics(show_dev, "CSV Export", &ctx, eng);
}

// Algorithm: Interactive data management menu supporting random generation, CSV import, CSV export, and sample seeding.
static void menu_load_data(ExamEngine* eng, bool show_dev) {
    printf("\n--- Data: Generate / Import / Export ---\n");
    printf("  1. Generate custom random sections\n");
    printf("  2. Import from CSV file\n");
    printf("  3. Export to CSV file (export/ folder)\n");
    printf("  4. Load 12 sample sections (CSC/ITE)\n");
    uint32_t choice = 1;
    if (!read_uint("  Select option [1]: ", 1, 4, true, 1, &choice)) return;

    if (choice == 1) {
        menu_generate_random_sections(eng, show_dev);
    } else if (choice == 2) {
        char path[256];
        if (!read_line("  CSV file path: ", path, sizeof(path))) return;
        CmpCtx ctx;
        size_t loaded = engine_load_csv(eng, path, &ctx);
        printf("\n  [OK] Imported %zu section(s) from '%s'.\n", loaded, path);
        print_dev_metrics(show_dev, "CSV Import", &ctx, eng);
    } else if (choice == 3) {
        menu_export_csv(eng, show_dev);
    } else {
        size_t added = seed_exam_sections(eng);
        printf("\n  [OK] Loaded %zu sample section(s) (%zu total).\n", added, engine_section_count(eng));
    }
}

// Algorithm: Scripted verification demo presenting search edge cases, hash operations, and room allocation in aligned tables.
static void run_automated_demo(void) {
    ExamEngine* eng = engine_create(64);
    if (!eng) return;

    seed_exam_sections(eng);
    printf("\n==============================================================================\n");
    printf("  ROOMALLOC AUTOMATED VERIFICATION DEMO\n");
    printf("  Sample Pool: %zu CSC/ITE Sections  |  Load Factor: %.3f  |  Probing: %s\n",
           engine_section_count(eng), engine_load_factor(eng),
           engine_get_probe_strategy(eng) == PROBE_DOUBLE ? "Double Hashing" : "Linear Probing");
    printf("==============================================================================\n");

    // 1. Search & Edge-Case Verification Table
    CmpCtx ctx;
    ExamEngine* empty = engine_create(16);
    int r_empty_lin = engine_search_linear(empty, 100, 0, &ctx);
    CmpCtx c_empty_lin = ctx;
    int r_empty_bin = engine_search_binary(empty, 100, 0, &ctx);
    CmpCtx c_empty_bin = ctx;

    ExamSection single = {9999, "ITE14", 80, 15, 1, 2};
    engine_add_section(empty, single, NULL);
    int r_single_lin = engine_search_linear(empty, 80, 0, &ctx);
    CmpCtx c_single_lin = ctx;
    int r_single_bin = engine_search_binary(empty, 80, 0, &ctx);
    CmpCtx c_single_bin = ctx;
    int r_single_miss = engine_search_binary(empty, 42, 0, &ctx);
    CmpCtx c_single_miss = ctx;
    engine_destroy(empty);

    int r_unsorted = engine_search_binary(eng, 150, 0, &ctx);
    CmpCtx c_unsorted = ctx;

    CmpCtx sort_ctx;
    engine_sort_sections(eng, SORT_QUICK, &sort_ctx);

    int r_dup_lin = engine_search_linear(eng, 150, 0, &ctx);
    CmpCtx c_dup_lin = ctx;
    int r_dup_bin = engine_search_binary(eng, 150, 0, &ctx);
    CmpCtx c_dup_bin = ctx;
    int r_dup_rec = engine_search_binary_recursive(eng, 150, 0, &ctx);
    CmpCtx c_dup_rec = ctx;
    int r_missing = engine_search_binary(eng, 999, 0, &ctx);
    CmpCtx c_missing = ctx;

    printf("\n  [1] Search & Edge-Case Verification\n");
    printf("  %-22s | %-13s | %6s | %8s | %6s | %9s | %s\n",
           "Test Case", "Method", "Result", "Expected", "Comps", "Time (ms)", "Status");
    printf("  -----------------------+---------------+--------+----------+--------+-----------+-------\n");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Empty Pool (100)", "Linear", r_empty_lin, "-1",
           (unsigned long long)c_empty_lin.comparisons, c_empty_lin.elapsed_ms, r_empty_lin == -1 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Empty Pool (100)", "Binary", r_empty_bin, "-1",
           (unsigned long long)c_empty_bin.comparisons, c_empty_bin.elapsed_ms, r_empty_bin == -1 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Single Hit (80)", "Linear", r_single_lin, "0",
           (unsigned long long)c_single_lin.comparisons, c_single_lin.elapsed_ms, r_single_lin == 0 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Single Hit (80)", "Binary", r_single_bin, "0",
           (unsigned long long)c_single_bin.comparisons, c_single_bin.elapsed_ms, r_single_bin == 0 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Single Missing (42)", "Binary", r_single_miss, "-1",
           (unsigned long long)c_single_miss.comparisons, c_single_miss.elapsed_ms, r_single_miss == -1 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Unsorted Guard (150)", "Binary", r_unsorted, "-1",
           (unsigned long long)c_unsorted.comparisons, c_unsorted.elapsed_ms, r_unsorted == -1 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Duplicate Key (150)", "Linear", r_dup_lin, "first",
           (unsigned long long)c_dup_lin.comparisons, c_dup_lin.elapsed_ms, r_dup_lin >= 0 ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Duplicate Key (150)", "Binary (Iter)", r_dup_bin, "match",
           (unsigned long long)c_dup_bin.comparisons, c_dup_bin.elapsed_ms, r_dup_bin == r_dup_lin ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Duplicate Key (150)", "Binary (Rec)", r_dup_rec, "match",
           (unsigned long long)c_dup_rec.comparisons, c_dup_rec.elapsed_ms, r_dup_rec == r_dup_lin ? "PASS" : "FAIL");
    printf("  %-22s | %-13s | %6d | %8s | %6llu | %9.4f | %s\n",
           "Missing Key (999)", "Binary", r_missing, "-1",
           (unsigned long long)c_missing.comparisons, c_missing.elapsed_ms, r_missing == -1 ? "PASS" : "FAIL");
    printf("  Sorted with QuickSort (Intro): comps=%llu, swaps=%llu, time=%.4f ms\n",
           (unsigned long long)sort_ctx.comparisons, (unsigned long long)sort_ctx.swaps, sort_ctx.elapsed_ms);

    // 2. Hash Table Verification Table
    ExamSection found;
    memset(&found, 0, sizeof(found));
    CmpCtx c_look, c_del, c_relook;
    bool ok_look = engine_lookup_course(eng, 2005, &found, &c_look);
    bool ok_del = engine_remove_section(eng, 2005, &c_del);
    bool still_exists = engine_lookup_course(eng, 2005, NULL, &c_relook);

    printf("\n  [2] Hash Table Verification (Lookup & Tombstone Removal)\n");
    printf("  %-20s | %-9s | %-8s | %-11s | %6s | %9s | %s\n",
           "Operation", "Course ID", "Subject", "Outcome", "Probes", "Time (ms)", "Status");
    printf("  ---------------------+-----------+----------+-------------+--------+-----------+-------\n");
    printf("  %-20s | %-9u | %-8s | %-11s | %6llu | %9.4f | %s\n",
           "Lookup Existing", 2005U, ok_look ? found.course_code : "-",
           ok_look ? "Found" : "Missing", (unsigned long long)c_look.probes, c_look.elapsed_ms,
           ok_look ? "PASS" : "FAIL");
    printf("  %-20s | %-9u | %-8s | %-11s | %6llu | %9.4f | %s\n",
           "Delete (Tombstone)", 2005U, ok_look ? found.course_code : "-",
           ok_del ? "Removed" : "Failed", (unsigned long long)c_del.probes, c_del.elapsed_ms,
           ok_del ? "PASS" : "FAIL");
    printf("  %-20s | %-9u | %-8s | %-11s | %6llu | %9.4f | %s\n",
           "Re-Lookup Deleted", 2005U, "-",
           still_exists ? "Still Found" : "Not Found", (unsigned long long)c_relook.probes, c_relook.elapsed_ms,
           !still_exists ? "PASS" : "FAIL");

    // 3. Room Allocation Comparison Table
    RoomPlan g_plan, d_plan;
    CmpCtx g_ctx, d_ctx;
    bool g_ok = engine_allocate_room_greedy(eng, 1, 300, false, &g_plan, &g_ctx);
    bool d_ok = engine_allocate_room_dnc(eng, 1, 300, true, &d_plan, &d_ctx);

    printf("\n  [3] Room Allocation Comparison (Timeslot 1, Capacity 300)\n");
    printf("  %-18s | %-15s | %7s | %8s | %s\n",
           "Strategy", "Seats Used", "Wasted", "Priority", "Count");
    printf("  -------------------+-----------------+---------+----------+--------------\n");
    if (g_ok) print_plan_summary("Greedy (Fast)", &g_plan);
    if (d_ok) print_plan_summary("Optimal (Saved)", &d_plan);

    printf("\n  %-18s | %-12s | %-12s | %-10s\n",
           "Strategy", "Comparisons", "Aux Bytes", "Time (ms)");
    printf("  -------------------+--------------+--------------+-----------\n");
    if (g_ok) {
        printf("  %-18s | %-12llu | %-12zu | %-10.4f\n",
               "Greedy O(n log n)", (unsigned long long)g_ctx.comparisons, g_ctx.aux_bytes, g_ctx.elapsed_ms);
    }
    if (d_ok) {
        printf("  %-18s | %-12llu | %-12zu | %-10.4f\n",
               "DnC MitM O(2^n/2)", (unsigned long long)d_ctx.comparisons, d_ctx.aux_bytes, d_ctx.elapsed_ms);
    }
    printf("  Remaining unassigned sections: %zu\n", engine_section_count(eng));
    engine_destroy(eng);
}

// Algorithm: Developer options submenu controlling instrumentation visibility, hash probing mode, and scripted verification.
static void menu_developer_options(ExamEngine* eng, bool* show_dev) {
    for (;;) {
        const char* probe_name = (engine_get_probe_strategy(eng) == PROBE_DOUBLE)
            ? "Double Hashing" : "Linear Probing";
        printf("\n--- Developer Options ---\n");
        printf("  1. Developer Metrics : [%s]  (show probes, comps, swaps, memory, ms)\n",
               *show_dev ? "ON" : "OFF");
        printf("  2. Hash Probing Mode : [%s]\n", probe_name);
        printf("  3. Run Automated Verification Demo\n");
        printf("  0. Back to Main Menu\n");

        uint32_t choice = 0;
        if (!read_uint("  Select option (0-3): ", 0, 3, false, 0, &choice)) return;

        if (choice == 0) {
            return;
        } else if (choice == 1) {
            *show_dev = !(*show_dev);
            printf("\n  [OK] Developer Metrics turned %s.\n", *show_dev ? "ON" : "OFF");
        } else if (choice == 2) {
            ProbeStrategy next = (engine_get_probe_strategy(eng) == PROBE_DOUBLE)
                ? PROBE_LINEAR : PROBE_DOUBLE;
            engine_set_probe_strategy(eng, next);
            printf("\n  [OK] Hash probing switched to %s (table rehashed).\n",
                   next == PROBE_DOUBLE ? "Double Hashing" : "Linear Probing");
        } else if (choice == 3) {
            run_automated_demo();
        }
    }
}

// Algorithm: Dynamic user-friendly CRUD and scheduling console driver (supports optional CSV path or --demo flag).
int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--demo") == 0) {
        run_automated_demo();
        return 0;
    }

    ExamEngine* eng = engine_create(64);
    if (!eng) {
        fprintf(stderr, "Failed to initialize ExamEngine.\n");
        return 1;
    }

    bool show_dev = false;
    if (argc > 1) {
        size_t n = engine_load_csv(eng, argv[1], NULL);
        printf("Loaded %zu exam section(s) from '%s'.\n", n, argv[1]);
    } else {
        printf("Started with an empty schedule (0 sections). Use Option 1 or 9 to add, generate, or import sections.\n");
    }

    for (;;) {
        printf("\n================================================================\n");
        printf("  EXAM ROOM SCHEDULER\n");
        printf("  Sections: %-5zu | Order: %-8s | Dev Metrics: %s\n",
               engine_section_count(eng),
               engine_is_sorted(eng) ? "Sorted" : "Unsorted",
               show_dev ? "ON" : "OFF");
        if (show_dev) {
            printf("  [Dev] Load Factor: %-6.3f | Probing: %s\n",
                   engine_load_factor(eng),
                   engine_get_probe_strategy(eng) == PROBE_DOUBLE ? "Double Hashing" : "Linear Probing");
        }
        printf("================================================================\n");
        printf("  [SECTION MANAGEMENT]\n");
        printf("   1. Add Section(s)               4. Update Section\n");
        printf("   2. View All Sections            5. Remove Section\n");
        printf("   3. Find Section by ID\n\n");
        printf("  [SCHEDULING & TOOLS]\n");
        printf("   6. Sort Sections                9. Data (Gen / Import / Export)\n");
        printf("   7. Search by Seat Count        10. Developer Options\n");
        printf("   8. Assign Room (Greedy / DnC)   0. Exit\n");

        uint32_t choice = 0;
        if (!read_uint("\nSelect option (0-10): ", 0, 10, false, 0, &choice)) {
            printf("\nGoodbye!\n");
            break;
        }

        switch (choice) {
            case 0:
                printf("Goodbye!\n");
                engine_destroy(eng);
                return 0;
            case 1:
                menu_create_section(eng, show_dev);
                break;
            case 2:
                menu_list_sections(eng);
                break;
            case 3:
                menu_lookup_section(eng, show_dev);
                break;
            case 4:
                menu_update_section(eng, show_dev);
                break;
            case 5:
                menu_delete_section(eng, show_dev);
                break;
            case 6:
                menu_sort_sections(eng, show_dev);
                break;
            case 7:
                menu_search_seats(eng, show_dev);
                break;
            case 8:
                menu_allocate_room(eng, show_dev);
                break;
            case 9:
                menu_load_data(eng, show_dev);
                break;
            case 10:
                menu_developer_options(eng, &show_dev);
                break;
            default:
                break;
        }
    }

    engine_destroy(eng);
    return 0;
}
