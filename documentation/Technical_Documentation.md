# Exam Section & Room Assignment Engine (`Roomalloc`)
## Technical Documentation, Complexity Derivations & Empirical Verification

> **Document Purpose:** This document provides the complete technical specification for every data structure and algorithm in the `Roomalloc` C11 engine (`ExamEngine`). Every section pairs formal mathematical definitions, step-by-step execution logic, and asymptotic derivations ($\mathcal{O}, \Theta, \Omega$) with verified benchmark data and plain-language **Layman Notes** for quick comprehension. Every module is explicitly mapped to the **ITE 14 Analytic Grading Rubric (CO2: 75%, CO3: 25%)**.

---

## 1. Foundations: Asymptotic Notation, Architecture & Rubric Alignment

### 1.1 Asymptotic Notation

Asymptotic notation characterizes how an algorithm's runtime or memory scales as input size $n$ grows large, independent of CPU speed or compiler constants.

- **Big-O, $\mathcal{O}(g(n))$ — Asymptotic Upper Bound:** $f(n) \in \mathcal{O}(g(n))$ if there exist positive constants $c$ and $n_0$ such that $0 \le f(n) \le c \cdot g(n)$ for all $n \ge n_0$.
  > **Layman Note:** The *worst-case ceiling* — the algorithm will never grow slower than this rate.
- **Big-Omega, $\Omega(g(n))$ — Asymptotic Lower Bound:** $f(n) \in \Omega(g(n))$ if there exist positive constants $c$ and $n_0$ such that $0 \le c \cdot g(n) \le f(n)$ for all $n \ge n_0$.
  > **Layman Note:** The *best-case floor* — the algorithm always requires at least this much work.
- **Big-Theta, $\Theta(g(n))$ — Asymptotic Tight Bound:** $f(n) \in \Theta(g(n))$ if $f(n) \in \mathcal{O}(g(n))$ and $f(n) \in \Omega(g(n))$.
  > **Layman Note:** The *exact growth rate* — both the ceiling and the floor match.

### 1.2 Opaque Modular Architecture (Rubric Criterion 6 — CO2 5% / CO3 5% / PO3)

The codebase enforces strict **information hiding** via an opaque handle (`typedef struct ExamEngine ExamEngine;`) declared in `include/engine.h`. Client drivers (`app/main.c`, `app/bench.c`) never access internal arrays, hash slots, or flags directly; all mutations flow through the public API so invariants (`is_sorted_by_seats`, hash index synchronization, and memory lifecycle) remain guaranteed.

> **Layman Note:** Think of `engine.h` like a car dashboard — drivers use the steering wheel and pedals (public functions) without touching the engine pistons directly (`core/internal.h`).

| Structure | Location | Role & Memory Layout | Key Operations |
|---|---|---|---|
| `ExamSection` | `include/engine.h` | Fixed-size record (36 bytes): `course_id` (`uint32_t`), `course_code[24]`, `seat_count` (`uint16_t`), `priority_score` (`uint16_t`), `timeslot_id` (`uint8_t`), `proctors_req` (`uint8_t`). | Stored contiguously in `sections[]`; copied by value during sorting and room allocation. |
| `HashSlot` | `core/internal.h` | Compact **16-byte** slot holding only `array_idx`, `course_id`, and `state` (`EMPTY`, `OCCUPIED`, `TOMBSTONE`) — **3.5x smaller** than duplicating `ExamSection`. | Enables $O(1)$ average CRUD lookup, update, and swap-with-last deletion with high L1/L2 cache density. |
| `ExamEngine` | `core/internal.h` | Opaque container holding dynamic array `sections` (2x geometric growth), `is_sorted_by_seats`, open-addressing `hash_table`, `auto_rehash`, and `probe_strategy`. | Amortized $O(1)$ create; $O(1)$ avg read/update/delete; synchronized across sorts via `ht_sync_indices`. |
| `RoomPlan` | `include/engine.h` | Fixed output container holding up to `MAX_ROOM_SECTIONS` (32) assigned sections, `room_capacity`, `seats_used`, `seats_wasted`, and `total_score`. | Populated by Greedy or Meet-in-the-Middle Divide-and-Conquer allocators. |
| `CmpCtx` | `include/engine.h` | Instrumentation struct tracking `comparisons`, `swaps`, `probes`, `aux_bytes`, and high-resolution `elapsed_ms` (QPC on Windows / C11 `timespec_get` on POSIX). | Passed to every public API call for reproducible empirical verification. |

### 1.3 Rubric Criterion Mapping

| Rubric Criterion | Weight | CO / PO | Primary Source Files |
|---|---|---|---|
| 1. Searching & Runtime Decision Framework | 20 pts | CO2 / PO1, PO2 | `core/search.c`, `app/bench.c` |
| 2. Sorting Implementations & Empirical Instrumentation | 20 pts | CO2 / PO2 | `core/sort.c`, `app/bench.c` |
| 3. Hashing & Load-Factor Evaluation | 15 pts | CO2 / PO2 | `core/hash.c`, `core/engine.c`, `app/bench.c` |
| 4. Divide-and-Conquer vs. Greedy Comparative Analysis | 15 pts | CO2 / PO1, PO2 | `core/allocator.c`, `app/bench.c` |
| 5. Asymptotic Derivations & Theoretical-Empirical Alignment | 20 pts | CO3 / PO1 | This document + `app/bench.c` growth curves |
| 6. Modular Architecture, Technical Report & Oral Defense | 10 pts | CO2, CO3 / PO3 | `include/engine.h`, `app/main.c`, `README.md`, slide deck |

---

## 2. Searching & Runtime Decision Framework (`core/search.c`)
*Rubric Criterion 1 — 20 pts (CO2 / PO1, PO2)*

The search module locates the first `ExamSection` whose `seat_count` falls within the closed interval $[\text{target} - \text{tolerance},\; \text{target} + \text{tolerance}]$. Overflow-safe 32-bit bounds prevent `uint16_t` underflow/overflow.

### 2.1 Linear Search (`engine_search_linear`)

**Formal Definition:** A sequential scan inspecting indices $i = 0, 1, \dots, n - 1$ until an element satisfies $\text{lo\_seat} \le \text{seat\_count} \le \text{hi\_seat}$ or the array ends.

> **Layman Note:** Checking every exam folder one by one from the front of the stack until you spot one that fits.

1. Guard against empty pool (`count == 0`); return `-1` immediately.
2. Compute safe bounds: $\text{lo\_seat} = \max(0, \text{target} - \text{tolerance})$ and $\text{hi\_seat} = \text{target} + \text{tolerance}$.
3. Iterate $i = 0 \dots n - 1$, incrementing `ctx->comparisons` on each check.
4. Return the first matching index $i$, or `-1` if absent.

- **Complexity:** Best $\Omega(1)$ (match at index 0) | Average $\Theta(n/2) = \Theta(n)$ | Worst $\mathcal{O}(n)$ (missing or at index $n-1$) | Aux Space $\mathcal{O}(1)$.

### 2.2 Lower-Bound Binary Search: Iterative vs. Recursive (`engine_search_binary`, `engine_search_binary_recursive`)

**Formal Definition:** A divide-and-conquer search over a monotonically non-decreasing array that halves the half-open interval $[\text{lo}, \text{hi})$ at each step to find the smallest index where $\text{seat\_count} \ge \text{lo\_seat}$.

> **Layman Note:** Opening a sorted directory to the middle, discarding the half that cannot contain the number, and repeating until one exact spot remains. Because it finds the *leftmost* spot, it always returns the exact same first duplicate as Linear Search.

1. **Precondition Guard:** If `count == 0` or `!is_sorted_by_seats`, return `-1` immediately.
2. Initialize $\text{lo} = 0$, $\text{hi} = \text{count}$.
3. Compute overflow-safe midpoint $\text{mid} = \text{lo} + (\text{hi} - \text{lo}) / 2$. If `sections[mid].seat_count < lo_seat`, narrow to $[\text{mid} + 1, \text{hi})$; else narrow to $[\text{lo}, \text{mid})$.
4. Upon convergence ($\text{lo} = \text{hi}$), verify $\text{lo} < \text{count}$ and `sections[lo].seat_count <= hi_seat`. Return `lo` or `-1`.

**Recurrence & CO2 Iterative vs. Recursive Trade-off:**
$$T(n) = T(n/2) + \Theta(1) \implies T(n) = \Theta(\log_2 n)$$

- **Iterative (`engine_search_binary`):** $\mathcal{O}(1)$ auxiliary space, zero call-frame overhead.
- **Recursive (`engine_search_binary_recursive`):** $\mathcal{O}(\log n)$ call-stack space, identical comparison count (`11.78` avg comps over 20,000 queries at $n = 2000$: **1.3210 ms** iterative vs. **1.3393 ms** recursive).
- **CO2 Justification:** Iterative Binary Search is preferred in production because it eliminates recursion stack frames while matching recursive readability and exact comparison counts.

### 2.3 Calibrated Runtime Decision Framework (`search_decide`)

When $q$ batch queries arrive on an **unsorted** dataset of size $n$, sorting first is only beneficial when the one-time Introsort cost plus $q$ binary searches is cheaper than $q$ linear scans:

> **Layman Note:** If you only have a few lookups, scanning the unsorted pile is faster than organizing it. Once you have enough lookups (around 26–30 at $n=2000$), sorting once pays for itself and every subsequent lookup is nearly instant.

- **Guard:** If $n \le 16$ or $q = 0$, return `SEARCH_LINEAR` (sequential cache prefetching beats branch-heavy binary search on tiny arrays).
- **Already Sorted:** If `is_sorted == true`, return `SEARCH_BINARY` immediately.
- **Calibrated Cost Model (using high-precision `fast_log2(n)`):**
  $$\text{Linear Cost} \approx q \cdot \frac{n}{2} \quad \text{vs.} \quad \text{Sort + Binary Cost} \approx 1.15\, n \log_2 n + q(\log_2 n + 1)$$
  $$\text{Break-even } q^* \approx \frac{1.15\, n \log_2 n}{\frac{n}{2} - (\log_2 n + 1)}$$

At $n = 2000$ ($\log_2 2000 \approx 10.966$), $q^* \approx 25.5$ queries.

**Empirical Break-Even Verification ($n = 2000$, Unsorted, 50-trial avg, Edge-Case Suite: PASS):**

| Queries ($q$) | Decided Mode | Linear Comps | Adaptive Comps | Linear (ms) | Adaptive (ms) |
|---:|---|---:|---:|---:|---:|
| 1 | `LINEAR` | 469 | 469 | 0.0006 | 0.0006 |
| 5 | `LINEAR` | 5,333 | 5,333 | 0.0078 | 0.0069 |
| 10 | `LINEAR` | 12,820 | 12,820 | 0.0199 | 0.0171 |
| 20 | `LINEAR` | 23,878 | 23,878 | 0.0369 | 0.0360 |
| 25 | `LINEAR` | 28,526 | 28,526 | 0.0457 | 0.0398 |
| 30 | `BINARY` | 34,698 | 23,805 | 0.0509 | 0.0929 |
| 40 | `BINARY` | 47,562 | 23,915 | 0.0709 | 0.0929 |
| 80 | `BINARY` | 98,316 | 24,355 | 0.1546 | 0.0938 |
| 160 | `BINARY` | 197,584 | 25,234 | 0.3110 | 0.0995 |

At $q = 30$, adaptive mode immediately cuts comparisons by **31.4%** (`23,805` vs `34,698`); by $q = 160$, it cuts comparisons by **87.2%** and runs **3.1x faster** (`0.0995 ms` vs `0.3110 ms`).

---

## 3. Sorting Algorithms & Empirical Instrumentation (`core/sort.c`)
*Rubric Criterion 2 — 20 pts (CO2 / PO2)*

All five sorting variants order `eng->sections` lexicographically by `(seat_count ASC, course_id ASC)`. Upon completion, `engine_sort_sections` sets `is_sorted_by_seats = true` and runs `ht_sync_indices` in $\mathcal{O}(n)$ average time to keep hash table indices synchronized.

### 3.1 Insertion Sort (`SORT_INSERTION`)
Maintains a sorted prefix `arr[0..i-1]`, shifting greater elements right and inserting `key` into the vacated slot (skipping self-writes when `j == i`).
> **Layman Note:** Like sorting playing cards in your hand — pick up the next card and slide it into its proper place among the cards you already sorted.

- **Derivations:** Best (Sorted): $\sum_{i=1}^{n-1} 1 = n - 1 = \Omega(n)$. Worst (Reverse): $\sum_{i=1}^{n-1} i = \frac{n(n-1)}{2} = \mathcal{O}(n^2)$. Average: $\Theta(n^2/4) = \Theta(n^2)$. Aux Space: $\mathcal{O}(1)$.

### 3.2 Ping-Pong Merge Sort: Recursive vs. Iterative (`SORT_MERGE`, `SORT_MERGE_ITER`)
Allocates one auxiliary buffer of size $n \times \text{sizeof(ExamSection)}$ (zero memory leaks) and alternates `src`/`dst` roles at each pass/level to **eliminate per-level `memcpy`**, cutting memory traffic in half.
> **Layman Note:** Recursive Merge Sort splits the deck in half from the top down and zips halves back together; Iterative Merge Sort starts with pairs of 1 card, merges them into sorted runs of 2, 4, 8, ... from the bottom up without using any recursion stack.

- **Recurrence (Master Theorem Case 2, $a=2, b=2, d=1$):**
  $$T(n) = 2T(n/2) + \Theta(n) \implies T(n) = \Theta(n \log_2 n) \quad \text{(best, average, worst)}$$
- **CO2 Iterative vs. Recursive Trade-off:** Both execute ~42,824–42,850 comparisons and allocate 144,000 bytes at $n = 4000$, but `SORT_MERGE_ITER` uses **$\mathcal{O}(1)$ stack space** (vs. $\mathcal{O}(\log n)$) and runs slightly faster on random data (`0.2399 ms` vs. `0.2592 ms`).

### 3.3 Floyd's Bottom-Up Heap Sort (`SORT_HEAP`)
Phase 1 builds a max-heap in $\mathcal{O}(n)$ via hole-shifting `sift_down_hole`. Phase 2 extracts the maximum to the tail and uses **Floyd's bounce-free sift-down** (`sift_down_floyd`): sinks the hole straight to a leaf using only **1 comparison per level** (choosing the larger child), then sifts the displaced element up (typically 1–2 levels).
> **Layman Note:** Organize the array like a tournament bracket so the largest item sits on top. Pull the winner to the end, let the strongest runner-up move up the bracket directly, and tuck the last item into its proper spot — cutting comparisons nearly in half compared to standard Heap Sort.

- **Complexity:** Build-Heap $\mathcal{O}(n)$ + $(n-1)$ Floyd extractions $\approx n \log_2 n + \mathcal{O}(n) = \Theta(n \log_2 n)$ in all cases | Aux Space: $\mathcal{O}(1)$.

### 3.4 Introsort Quick Sort (`SORT_QUICK`)
Combines **Median-of-Three** pivot selection, two-way Hoare-style partitioning, an insertion-sort cutoff (`n <= 16`), smaller-first recursion ($\mathcal{O}(\log n)$ stack), and an **Introsort depth guard** ($2\lfloor \log_2 n \rfloor$) that automatically falls back to `sort_heap` on adversarial inputs.
> **Layman Note:** Pick a fair middle divider, put smaller items left and larger items right, switch to Insertion Sort for tiny groups, and automatically switch to Heap Sort if splits ever become lopsided — giving Quick Sort speed with a worst-case safety net.

- **Complexity:** Balanced partition $T(n) = 2T(n/2) + \Theta(n) = \Theta(n \log_2 n)$; worst-case guaranteed $\mathcal{O}(n \log_2 n)$ via Introsort fallback (pure Quick Sort without fallback is $\mathcal{O}(n^2)$) | Stack Space: $\mathcal{O}(\log n)$.

### 3.5 Verified Sorting Benchmarks ($n = 4000$, All OK = YES, Zero Memory Leaks)

| Algorithm | Distribution | Comparisons | Swaps / Writes | Aux Bytes | Time (ms) | OK |
|---|---|---:|---:|---:|---:|:---:|
| Insertion | Random | 4,031,085 | 4,027,091 | 0 | 6.2059 | YES |
| MergeRec | Random | 42,824 | 47,904 | 144,000 | 0.2592 | YES |
| MergeIter | Random | 42,850 | 47,936 | 144,000 | 0.2399 | YES |
| HeapFloyd | Random | 50,071 | 45,585 | 0 | 0.2151 | YES |
| QuickIntro | Random | 51,853 | 18,513 | 0 | 0.2077 | YES |
| Insertion | Sorted | 3,999 | 0 | 0 | 0.0070 | YES |
| MergeRec | Sorted | 23,728 | 47,904 | 144,000 | 0.1844 | YES |
| MergeIter | Sorted | 24,208 | 47,936 | 144,000 | 0.2203 | YES |
| HeapFloyd | Sorted | 51,422 | 47,474 | 0 | 0.2279 | YES |
| QuickIntro | Sorted | 35,752 | 510 | 0 | 0.0645 | YES |
| Insertion | Reverse | 7,998,000 | 7,998,000 | 0 | 14.4370 | YES |
| MergeRec | Reverse | 24,176 | 47,904 | 144,000 | 0.1405 | YES |
| MergeIter | Reverse | 23,728 | 47,936 | 144,000 | 0.1527 | YES |
| HeapFloyd | Reverse | 46,972 | 42,998 | 0 | 0.2031 | YES |
| QuickIntro | Reverse | 60,922 | 6,986 | 0 | 0.0903 | YES |

### 3.6 Multi-$n$ Growth-Curve Alignment (Rubric Criterion 5 — CO3 20%)

Reconciling measured random-input comparisons against theoretical references ($\frac{1}{4}n^2$ for Insertion Sort; $n \log_2 n$ for $\Theta(n \log n)$ sorts) yields flat asymptotic ratios across an 8x increase in $n$:

| Algorithm | $n = 1000$ (Ratio / ms) | $n = 2000$ (Ratio / ms) | $n = 4000$ (Ratio / ms) | $n = 8000$ (Ratio / ms) |
|---|---|---|---|---|
| Insertion ($\frac{1}{4}n^2$) | 252,450 (`1.010` / 0.3475 ms) | 1,015,141 (`1.015` / 1.4837 ms) | 4,031,085 (`1.008` / 6.2265 ms) | 16,180,314 (`1.011` / 25.2544 ms) |
| MergeRec ($n\log_2 n$) | 8,716 (`0.875` / 0.0637 ms) | 19,415 (`0.885` / 0.1330 ms) | 42,824 (`0.895` / 0.2524 ms) | 93,589 (`0.902` / 0.4935 ms) |
| MergeIter ($n\log_2 n$) | 8,735 (`0.877` / 0.0567 ms) | 19,436 (`0.886` / 0.1119 ms) | 42,850 (`0.895` / 0.2512 ms) | 93,667 (`0.903` / 0.4623 ms) |
| HeapFloyd ($n\log_2 n$) | 10,539 (`1.058` / 0.0371 ms) | 23,033 (`1.050` / 0.0926 ms) | 50,071 (`1.046` / 0.2112 ms) | 108,202 (`1.043` / 0.4791 ms) |
| QuickIntro ($n\log_2 n$) | 10,469 (`1.051` / 0.0372 ms) | 23,475 (`1.070` / 0.0947 ms) | 51,853 (`1.083` / 0.2077 ms) | 111,198 (`1.072` / 0.4624 ms) |

---

## 4. Open-Addressing Hash Table & Load-Factor Evaluation (`core/hash.c`)
*Rubric Criterion 3 — 15 pts (CO2 / PO2)*

**Formal Definition:** A power-of-two table of size $m$ mapping 32-bit `course_id` keys via the Murmur3 32-bit avalanche finalizer $h(k)$, storing compact 16-byte `HashSlot` records (`array_idx`, `course_id`, `state`), resolving collisions via selectable **Linear Probing** or **Double Hashing**, and handling deletions via **lazy tombstones** (`SLOT_TOMBSTONE`).

> **Layman Note:** Think of a row of numbered lockers where a math formula picks your locker. Under **Linear Probing**, if your locker is taken you check the very next locker (which causes traffic-jam clusters). Under **Double Hashing**, a second formula gives you a custom jump size so colliding items scatter cleanly instead of piling up. When an item is deleted, a "was used" sticky note (tombstone) stays behind so later lookups don't stop too early.

### 4.1 Step-by-Step Operations
1. **Single-Pass Insert (`ht_insert`):** If `auto_rehash` is enabled and effective load $(n + t + 1) / m \ge 0.70$, rebuilds the table (doubling $m$ if active load $n/m \ge 0.50$, else purging tombstones in-place). Probes along `(idx + stride) & (m - 1)` where `stride = 1` (Linear) or `((h >> 16) | 1)` (Double Hashing — always odd, guaranteed coprime with $2^k$), rejecting duplicates and reusing the earliest tombstone.
2. **Lookup (`ht_find_slot`):** Probes along the active stride; stops on `SLOT_EMPTY` (absent) or matching `SLOT_OCCUPIED` (found), stepping past `SLOT_TOMBSTONE`.
3. **Update (`engine_update_section`):** Locates `array_idx` via `ht_find_slot`, updates `eng->sections[array_idx]` in $\mathcal{O}(1)$ average time, and preserves/updates `is_sorted_by_seats`.
4. **Delete (`ht_remove` + `engine_remove_section`):** Marks the slot `SLOT_TOMBSTONE` and swaps the removed array element with the last element in `sections[]` in $\mathcal{O}(1)$ time, updating the moved key's `array_idx`.

### 4.2 Theoretical vs. Empirical Load-Factor Sweep ($\alpha \in [0.25, 0.90]$, $m = 4096$)

- **Linear Probing Unsuccessful Probes:** $E_{\text{miss, linear}} \approx \frac{1}{2}\left(1 + \frac{1}{(1-\alpha)^2}\right)$ (quadratic blowup from primary clustering).
- **Double Hashing Unsuccessful Probes:** $E_{\text{miss, double}} \approx \frac{1}{1-\alpha}$ (eliminates primary and secondary clustering).

| Target $\alpha$ | Linear Ins/Hit | Linear Miss (Theory) | Linear Post-Del Miss | Double Ins/Hit | Double Miss (Theory) | Double Post-Del Miss | PostDelOK |
|---:|---:|---:|---:|---:|---:|---:|:---:|
| 0.25 | 1.19 | 1.41 (1.39) | 1.40 | 1.15 | 1.34 (1.33) | 1.34 | YES |
| 0.40 | 1.36 | 1.97 (1.89) | 1.95 | 1.28 | 1.64 (1.67) | 1.66 | YES |
| 0.55 | 1.62 | 2.96 (2.97) | 2.92 | 1.46 | 2.09 (2.22) | 2.13 | YES |
| 0.70 | 2.20 | 5.81 (6.05) | 5.57 | 1.72 | 3.16 (3.33) | 3.06 | YES |
| 0.80 | 2.92 | 10.48 (12.98) | 11.08 | 1.99 | 5.07 (5.00) | 4.79 | YES |
| 0.90 | 6.02 | **74.75** (50.40) | 76.74 | **2.58** | **10.12** (9.99) | **9.77** | YES |

**CO2/CO3 Conclusion:** At $\alpha = 0.90$, Double Hashing cuts unsuccessful lookup probes by **7.4x** (`10.12` vs `74.75`), closely tracking the theoretical $\frac{1}{1-\alpha} = 9.99$, while preserving 100% probe-chain integrity after 10% tombstone deletions.

---

## 5. Room Allocation: Greedy vs. Divide-and-Conquer (`core/allocator.c`)
*Rubric Criterion 4 — 15 pts (CO2 / PO1, PO2)*

**Constrained Subproblem (0/1 Knapsack / Subset-Sum with Tie-Breaking):** Given $n$ candidate exam sections in a target `timeslot_id` and a room of capacity $C$, choose a subset of sections (up to 32) maximizing `seats_used` $\le C$ (minimizing wasted seats $C - \text{seats\_used}$), breaking ties by highest `total_score` (`priority_score`).

> **Layman Note:** Packing whole exam classes into one auditorium to leave as few empty chairs as possible, without ever splitting a class across two rooms.

### 5.1 In-Place Greedy Largest-Fit-First (`engine_allocate_room_greedy`)
1. Filter sections matching `timeslot_id` with `seat_count <= C`.
2. Sort candidates in-place descending by `(seat_count DESC, priority_score DESC, course_id ASC)` using descending Heap Sort (**0 auxiliary sort bytes**).
3. Scan once: pack each section if `used + seat_count <= C`.

- **Complexity:** $\Theta(n \log_2 n)$ time | $\mathcal{O}(1)$ sort aux space | **Heuristic** (cannot backtrack; in the 300-seat demo it packs `200 + 95 = 295`, wasting 5 seats, missing `120 + 65 + 60 + 55 = 300`).

### 5.2 Optimized Meet-in-the-Middle Divide-and-Conquer (`engine_allocate_room_dnc`)
1. **Divide:** If $n > 32$, prioritize the top 32 candidates by descending size/priority, then split into `left_n = m / 2` and `right_n = m - left_n`.
2. **Conquer (Sorted Merge-Generation + Exact Dominance Pruning):** For each half, build subset sums iteratively in strictly ascending `seats` order by merging $S$ and $S + \text{item}$ in linear time. Whenever two subsets have identical `seats`, keep only the one with higher `priority_score`. This is **100% lossless** and caps each half's size at $\min(2^{m/2}, C + 1)$.
3. **Combine (Two-Pointer Linear Scan):** Walk `left` forward and `right` backward in $\mathcal{O}(|L| + |R|)$ linear time — eliminating both post-sorting and binary search!

> **Layman Note:** Instead of testing all $2^n$ combinations (over 268 million at $n=28$), split the classes into two small halves, build sorted lists of unique seat totals (keeping only the highest-priority combo for each seat count), and slide two fingers inward from opposite ends to find the exact best fit in microseconds.

- **Complexity:** $\mathcal{O}(\min(2^{n/2},\; n \cdot C))$ time | $\mathcal{O}(\min(2^{n/2},\; C))$ aux space | **Exact Optimal**.

### 5.3 Verified Optimality vs. Runtime Comparison ($C = 500$, 50-trial avg)

| Candidates ($n$) | Greedy Used / Waste | Greedy Comps | Greedy Aux (B) | Greedy Time (ms) | DnC Used / Waste | DnC Comps | DnC Aux (B) | DnC Time (ms) |
|---:|---|---:|---:|---:|---|---:|---:|---:|
| 8 | 458 / 42 | 35 | 0 | 0.0004 | **498 / 2** | 135 | 576 | 0.0012 |
| 12 | 499 / 1 | 62 | 0 | 0.0004 | **500 / 0** | 420 | 2,304 | 0.0017 |
| 16 | 500 / 0 | 99 | 0 | 0.0005 | **500 / 0** | 1,280 | 9,216 | 0.0045 |
| 20 | 486 / 14 | 137 | 0 | 0.0005 | **500 / 0** | 1,799 | 18,036 | 0.0114 |
| 24 | 490 / 10 | 171 | 0 | 0.0006 | **500 / 0** | 3,807 | 18,036 | 0.0171 |
| 28 | 498 / 2 | 216 | 0 | 0.0008 | **500 / 0** | 8,569 | 18,036 | 0.0236 |

**Domain Justification:** For university exam scheduling where a single timeslot typically has $n \le 32$ eligible sections per room tier, optimized Meet-in-the-Middle DnC achieves **0 wasted seats in 0.024 ms** (sub-millisecond!), making exact optimality practical; Greedy serves as an instant $\Theta(n \log n)$ fallback when $n \gg 32$.

---

## 6. Master Complexity Reference

| Algorithm / Operation | Best ($\Omega$) | Average ($\Theta$) | Worst ($\mathcal{O}$) | Aux Space |
|---|---|---|---|---|
| Linear Search | $\Omega(1)$ | $\Theta(n)$ | $\mathcal{O}(n)$ | $\mathcal{O}(1)$ |
| Binary Search (Iterative) | $\Omega(1)$ | $\Theta(\log n)$ | $\mathcal{O}(\log n)$ | $\mathcal{O}(1)$ |
| Binary Search (Recursive) | $\Omega(1)$ | $\Theta(\log n)$ | $\mathcal{O}(\log n)$ | $\mathcal{O}(\log n)$ stack |
| Insertion Sort | $\Omega(n)$ | $\Theta(n^2)$ | $\mathcal{O}(n^2)$ | $\mathcal{O}(1)$ |
| Merge Sort (Recursive Ping-Pong) | $\Omega(n \log n)$ | $\Theta(n \log n)$ | $\mathcal{O}(n \log n)$ | $\Theta(n)$ + $\mathcal{O}(\log n)$ stack |
| Merge Sort (Iterative Bottom-Up) | $\Omega(n \log n)$ | $\Theta(n \log n)$ | $\mathcal{O}(n \log n)$ | $\Theta(n)$ + $\mathcal{O}(1)$ stack |
| Heap Sort (Floyd Bottom-Up) | $\Omega(n \log n)$ | $\Theta(n \log n)$ | $\mathcal{O}(n \log n)$ | $\mathcal{O}(1)$ |
| Quick Sort (Introsort) | $\Omega(n \log n)$ | $\Theta(n \log n)$ | $\mathcal{O}(n \log n)$ | $\mathcal{O}(\log n)$ stack |
| Hash CRUD (Linear Probing) | $\Omega(1)$ | $\Theta(\frac{1}{2}(1 + \frac{1}{1-\alpha}))$ hit | $\mathcal{O}(m)$ | $\mathcal{O}(m)$ (16 B/slot) |
| Hash CRUD (Double Hashing) | $\Omega(1)$ | $\Theta(\frac{1}{1-\alpha})$ miss | $\mathcal{O}(m)$ | $\mathcal{O}(m)$ (16 B/slot) |
| Greedy RoomPlan (In-Place) | $\Omega(n \log n)$ | $\Theta(n \log n)$ | $\mathcal{O}(n \log n)$ | $\mathcal{O}(1)$ sort aux |
| DnC RoomPlan (Optimized MitM) | $\Omega(2^{n/2})$ | $\Theta(\min(2^{n/2}, nC))$ | $\mathcal{O}(\min(2^{n/2}, nC))$ | $\mathcal{O}(\min(2^{n/2}, C))$ |

---

## 7. Interactive Application & Team Role Accountability

- **Interactive Console (`app/main.c`):** Provides full **CRUD** (`Add Manual/Random`, `View All`, `Find by ID`, `Update`, `Remove`), 5-algorithm Sorting, Adaptive Seat Search, Greedy vs. DnC Room Allocation, CSV Import, CSC/ITE Random Data Generator (`CSC102`–`CSC104`, `ITE10`–`ITE18`), and a toggleable **Developer Options** menu (`Dev Metrics ON/OFF`, `Double Hashing / Linear Probing`, and `Automated Verification Demo`).
- **Role A (Search Architect):** `core/search.c` — Linear, Iterative & Recursive Binary Search, calibrated `search_decide`, and edge-case verification.
- **Role B (Sort & Measure Engineer):** `core/sort.c`, `app/bench.c` — Insertion, Recursive/Iterative Ping-Pong Merge, Floyd Heap, Introsort Quick Sort, high-resolution `CmpCtx` harness, and multi-$n$ growth curves.
- **Role C (Hash & Integration Lead):** `include/engine.h`, `core/engine.c`, `core/hash.c`, `app/main.c` — Opaque architecture, compact 16-byte `HashSlot`, Double Hashing vs. Linear Probing, tombstone lifecycle, CRUD menu, and CSV ingestion.
- **Role D (Divide-and-Conquer & Greedy Analyst):** `core/allocator.c` — 0/1 Knapsack RoomPlan formulation, in-place Greedy heuristic, and $O(\min(2^{n/2}, nC))$ Meet-in-the-Middle DnC solver.
