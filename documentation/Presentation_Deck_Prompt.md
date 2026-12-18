# ITE 14 Course Project — Presentation Slide Deck Outline (`Roomalloc`)
*15–20 Minute Oral Defense | 14 Slides | Aligned to CO2 (75%) & CO3 (25%) Analytic Grading Rubric*

> **Instructions for Slide Generation:** Create a clean, modern 16:9 academic engineering presentation using a Deep Navy (`#0F172A`), Royal Blue (`#1E3A8A`), Sky Accent (`#0284C7`), Emerald (`#10B981`), and Light Slate (`#F8FAFC`) palette. Include crisp charts and tables from the exact data below. Keep every slide scannable with a highlighted **Layman Takeaway** box so both technical graders and general audiences grasp every concept immediately. Do not add page footers or unnecessary watermarks.

---

## Slide 1: Title Slide
- **Title:** Exam Section & Room Assignment Engine (`Roomalloc`)
- **Subtitle:** Data Structures & Algorithmic Decision-Making in C11: Search, Sort, Hash, Greedy & Divide-and-Conquer
- **Course:** ITE 14 Course Project — Oral Defense & Live Demo
- **Team Roles:** Role A (Search Architect) | Role B (Sort & Measure Engineer) | Role C (Hash & Integration Lead) | Role D (DnC & Greedy Analyst)

---

## Slide 2: Real-World Problem & System Architecture
- **Rubric Alignment:** Criterion 6 — Modular Architecture & Encapsulation (CO2 5%, CO3 5% / PO3)
- **Real-World Anchor:** University exam scheduling across CSC/ITE subjects (`CSC102`–`CSC104`, `ITE10`–`ITE18`) requiring fast CRUD lookups, sorted seat queries, and zero-waste auditorium packing.
- **Opaque Architecture (`include/engine.h`):**
  - `ExamEngine` is an **opaque handle** — drivers (`app/main.c`, `app/bench.c`) cannot mutate internal arrays or hash slots directly.
  - Core structs: `ExamSection` (36 B), compact `HashSlot` (16 B — 3.5x smaller), `RoomPlan` (up to 32 sections), `CmpCtx` (comparisons, swaps, probes, aux bytes, exact sub-ms timing).
- **Layman Note:** *Like a car dashboard (`engine.h`) — users steer and accelerate safely without ever touching the engine pistons (`core/internal.h`).*

---

## Slide 3: Searching & Edge-Case Verification (`core/search.c`)
- **Rubric Alignment:** Criterion 1 — Searching & Runtime Decision Framework (20 pts, CO2 / PO1, PO2)
- **Implementations:**
  - **Linear Search:** $\Omega(1)$ best, $\Theta(n)$ avg, $\mathcal{O}(n)$ worst, $\mathcal{O}(1)$ space. Works on unsorted data.
  - **Lower-Bound Binary Search (Iterative & Recursive):** $T(n) = T(n/2) + \Theta(1) = \Theta(\log_2 n)$. Enforces `is_sorted_by_seats` precondition guard and deterministically returns the first duplicate.
- **CO2 Iterative vs. Recursive Evidence (20,000 queries, $n = 2000$):**
  - Both average **11.78 comparisons/query**; Iterative runs in **1.3210 ms** ($\mathcal{O}(1)$ stack) vs. Recursive **1.3393 ms** ($\mathcal{O}(\log n)$ stack).
- **Edge-Case Suite (`PASS`):** Empty pool, single hit/miss, unsorted binary guard (`-1`), duplicate parity, missing key.
- **Layman Note:** *Linear search flips through every page one by one; Binary search opens a sorted book to the middle and discards half each time.*

---

## Slide 4: Automated Runtime Search Decision (`search_decide`)
- **Rubric Alignment:** Criterion 1 (20 pts, CO2) & Criterion 5 (CO3)
- **Calibrated Cost Model:**
  - Small-$n$ guard: $n \le 16 \implies$ `SEARCH_LINEAR`.
  - Unsorted batch crossover: $q \cdot \frac{n}{2}$ vs. $1.15\,n\log_2 n + q(\log_2 n + 1) \implies q^* \approx 25.5$ at $n = 2000$.
- **Visual:** Line chart comparing `LinearComps` vs `AdaptiveComps` across $q \in \{1, 5, 10, 20, 25, 30, 40, 80, 160\}$.

| Queries ($q$) | Decided | Linear Comps | Adaptive Comps | Linear (ms) | Adaptive (ms) |
|---:|---|---:|---:|---:|---:|
| 1 | LINEAR | 469 | 469 | 0.0006 | 0.0006 |
| 10 | LINEAR | 12,820 | 12,820 | 0.0199 | 0.0171 |
| 25 | LINEAR | 28,526 | 28,526 | 0.0457 | 0.0398 |
| 30 | BINARY | 34,698 | 23,805 | 0.0509 | 0.0929 |
| 80 | BINARY | 98,316 | 24,355 | 0.1546 | 0.0938 |
| 160 | BINARY | 197,584 | 25,234 | 0.3110 | 0.0995 |

- **Layman Note:** *Don't alphabetize a messy stack for 5 lookups — just scan it. For 30+ lookups, sorting once saves up to 87% of comparisons and runs 3.1x faster.*

---

## Slide 5: Sorting Algorithms & Optimizations (`core/sort.c`)
- **Rubric Alignment:** Criterion 2 — Sorting Implementations & Empirical Instrumentation (20 pts, CO2 / PO2)
- **Five Instrumented Variants (Zero Memory Leaks):**
  1. **Insertion Sort:** $\Omega(n)$ sorted, $\Theta(n^2)$ random/reverse, $\mathcal{O}(1)$ space.
  2. **Recursive Ping-Pong Merge Sort:** $\Theta(n \log n)$ all cases, $\Theta(n)$ aux, zero per-level `memcpy`.
  3. **Iterative Bottom-Up Merge Sort:** $\Theta(n \log n)$ all cases, $\mathcal{O}(1)$ call stack (CO2 iterative vs. recursive!).
  4. **Floyd's Bottom-Up Heap Sort:** Hole-shifting + 1-cmp/level sink; cuts comparisons by **38.8%** vs standard Heap Sort, $\mathcal{O}(1)$ space.
  5. **Introsort Quick Sort:** Median-of-Three + insertion cutoff (`16`) + $2\lfloor\log_2 n\rfloor$ Heap Sort fallback ($\mathcal{O}(n \log n)$ worst-case guarantee).
- **Layman Note:** *Insertion Sort is great for nearly-sorted hands of cards; Merge guarantees steady speed; Floyd Heap saves memory; Introsort gives Quick Sort's speed with a worst-case safety net.*

---

## Slide 6: Empirical Sorting Results ($n = 4000$, 3 Distributions)
- **Rubric Alignment:** Criterion 2 (20 pts, CO2)
- **Visual:** Grouped bar chart of `Time (ms)` across Random, Sorted, and Reverse inputs.

| Algorithm | Random (Comps / ms) | Sorted (Comps / ms) | Reverse (Comps / ms) | Aux Bytes |
|---|---|---|---|---:|
| Insertion | 4,031,085 / 6.2059 ms | **3,999 / 0.0070 ms** | 7,998,000 / 14.4370 ms | 0 |
| MergeRec | **42,824** / 0.2592 ms | 23,728 / 0.1844 ms | 24,176 / 0.1405 ms | 144,000 |
| MergeIter | 42,850 / 0.2399 ms | 24,208 / 0.2203 ms | 23,728 / 0.1527 ms | 144,000 |
| HeapFloyd | 50,071 / 0.2151 ms | 51,422 / 0.2279 ms | 46,972 / 0.2031 ms | 0 |
| QuickIntro | 51,853 / **0.2077 ms** | 35,752 / 0.0645 ms | 60,922 / **0.0903 ms** | 0 |

- **Key Takeaway:** `QuickIntro` wins on Random and Reverse wall-clock time; `Insertion` dominates Sorted (`0.0070 ms`); `MergeIter` beats `MergeRec` on Random with $\mathcal{O}(1)$ stack.

---

## Slide 7: Sorting Growth-Curve Alignment (CO3 Proof)
- **Rubric Alignment:** Criterion 5 — Asymptotic Derivations & Theoretical-Empirical Alignment (20 pts, CO3 / PO1)
- **Visual:** Multi-$n$ scaling chart ($n = 1000, 2000, 4000, 8000$) showing constant `Measured / TheoryRef` ratios.
- **Measured Ratios (Random Input):**
  - **Insertion** vs. $\frac{1}{4}n^2$: `1.010` $\to$ `1.015` $\to$ `1.008` $\to$ `1.011` (exact quadratic scaling!)
  - **MergeRec / MergeIter** vs. $n\log_2 n$: `0.875` $\to$ `0.903` (Master Theorem Case 2 confirmed!)
  - **HeapFloyd** vs. $n\log_2 n$: `1.058` $\to$ `1.043` (down from ~2.0 in textbook Heap Sort!)
  - **QuickIntro** vs. $n\log_2 n$: `1.051` $\to$ `1.072` (balanced partitioning confirmed!)
- **Layman Note:** *When the ratio stays flat as input doubles 8x, our math formulas accurately predict real CPU behavior.*

---

## Slide 8: Open-Addressing Hash Table Design (`core/hash.c`)
- **Rubric Alignment:** Criterion 3 — Hashing & Load-Factor Evaluation (15 pts, CO2 / PO2)
- **Engineering Optimizations:**
  - **Murmur3 32-bit Avalanche Hash** on `course_id` with power-of-two bitmasking `h & (m - 1)`.
  - **Compact 16-byte `HashSlot`** (`array_idx`, `course_id`, `state`) — **3.5x smaller** than duplicating the 36-byte `ExamSection`.
  - **Single-Pass Insert** + **Lazy Tombstone Deletion** (`SLOT_TOMBSTONE`) + **$O(1)$ Swap-with-Last** array compaction + **Auto-Rehash at 0.70 effective load**.
  - **Selectable Probing:** **Linear Probing** (`stride = 1`) vs. **Double Hashing** (`stride = (h >> 16) | 1`, always odd $\implies$ full-table coverage).
- **Layman Note:** *Linear probing checks the next locker over (causing traffic jams); Double hashing gives each colliding key a custom step size so lockers stay evenly spread.*

---

## Slide 9: Hash Load-Factor Sweep ($\alpha \in [0.25, 0.90]$)
- **Rubric Alignment:** Criterion 3 (15 pts, CO2) & Criterion 5 (CO3)
- **Visual:** Line chart of Average Miss Probes vs. $\alpha$ comparing **Linear Probing**, **Double Hashing**, and their theoretical curves ($m = 4096$).

| Load Factor $\alpha$ | Linear Miss (Theory) | Double Miss (Theory) | Double Post-Del Miss | Chain Integrity |
|---:|---:|---:|---:|:---:|
| 0.25 | 1.41 (1.39) | 1.34 (1.33) | 1.34 | YES |
| 0.55 | 2.96 (2.97) | 2.09 (2.22) | 2.13 | YES |
| 0.70 | 5.81 (6.05) | 3.16 (3.33) | 3.06 | YES |
| 0.80 | 10.48 (12.98) | 5.07 (5.00) | 4.79 | YES |
| 0.90 | **74.75** (50.40) | **10.12** (9.99) | **9.77** | YES |

- **Key Result:** Double Hashing delivers a **7.4x reduction** in miss probes at $\alpha = 0.90$ and matches $\frac{1}{1-\alpha} = 9.99$ almost identically!

---

## Slide 10: Room Allocation: Greedy vs. Divide-and-Conquer (`core/allocator.c`)
- **Rubric Alignment:** Criterion 4 — Divide-and-Conquer vs. Greedy Comparative Analysis (15 pts, CO2 / PO1, PO2)
- **Constrained Subproblem (0/1 Knapsack):** Pack whole exam sections in a timeslot into a room of capacity $C$ to minimize wasted seats, breaking ties by `priority_score`.
- **In-Place Greedy Largest-Fit-First:** Sorts descending via in-place Heap Sort (`0` aux bytes), scans linearly in $\Theta(n \log n)$. Fast, but cannot backtrack (demo: `200 + 95 = 295/300`, wastes 5 seats).
- **Optimized Meet-in-the-Middle DnC:**
  - Splits $m \le 32$ into two halves; generates **strictly sorted** subset sums with **exact max-score dominance pruning** per seat count; combines in **$\mathcal{O}(|L|+|R|)$ linear two-pointer scan**.
  - Improves complexity from $\mathcal{O}(n \cdot 2^{n/2})$ to **$\mathcal{O}(\min(2^{n/2}, n \cdot C))$** — finds `120 + 65 + 60 + 55 = 300/300` (0 waste!).
- **Layman Note:** *Greedy grabs the biggest classes first and gets stuck with empty chairs; Meet-in-the-Middle splits the list in half, drops inferior duplicates, and slides two pointers together to find the exact zero-waste fit.*

---

## Slide 11: Greedy vs. DnC Benchmark ($C = 500$, $n = 8 \dots 28$)
- **Rubric Alignment:** Criterion 4 (15 pts, CO2)
- **Visual:** Dual comparison chart — Wasted Seats (Greedy vs. DnC) and Comparisons across $n = 8, 12, 16, 20, 24, 28$.

| $n$ | Greedy Used/Waste | Greedy Comps | Greedy Time | DnC Used/Waste | DnC Comps | DnC Aux (B) | DnC Time |
|---:|---|---:|---:|---|---:|---:|---:|
| 8 | 458 / 42 | 35 | 0.0004 ms | **498 / 2** | 135 | 576 | 0.0012 ms |
| 12 | 499 / 1 | 62 | 0.0004 ms | **500 / 0** | 420 | 2,304 | 0.0017 ms |
| 20 | 486 / 14 | 137 | 0.0005 ms | **500 / 0** | 1,799 | 18,036 | 0.0114 ms |
| 24 | 490 / 10 | 171 | 0.0006 ms | **500 / 0** | 3,807 | 18,036 | 0.0171 ms |
| 28 | 498 / 2 | 216 | 0.0008 ms | **500 / 0** | 8,569 | 18,036 | 0.0236 ms |

- **Domain Justification:** For real university timeslots ($n \le 32$), DnC achieves **0 wasted seats in 0.024 ms** (8.2x less RAM and 2.5x fewer comps than unoptimized MitM); Greedy handles $n \gg 32$.

---

## Slide 12: Master Complexity Summary (CO3)
- **Rubric Alignment:** Criterion 5 (20 pts, CO3 / PO1)
- **Complete $\Omega / \Theta / \mathcal{O}$ / Space table** covering all 12 operations (Search, Sort, Hash, Allocator) directly reconciling theoretical bounds with our empirical benchmarks.

---

## Slide 13: Interactive Application & Live Demo Plan (`app/main.c`)
- **Rubric Alignment:** Criterion 6 — Live Demo & Defense (10 pts, CO2/CO3 / PO3)
- **User-Friendly Console Features:**
  - Full **CRUD** (`Add Manual / Random CSC-ITE Generator`, `View All`, `Find by ID`, `Update`, `Remove`).
  - **Aligned Tables & Detail Cards** with clean default UX (`Dev Metrics: OFF`).
  - **Developer Options (`Option 10`):** Toggle `Dev Metrics: ON` (live probes, comps, swaps, $\alpha$, exact ms), switch `Double Hashing / Linear Probing`, and run the **Automated Verification Demo** (`--demo`).
- **Live Demo Flow (5 mins):** Show User-Mode CRUD -> Toggle Dev Metrics ON -> Run Sort + Search -> Assign Room (Greedy 295/300 vs Optimal 300/300) -> Run `exam_bench.exe`.

---

## Slide 14: Conclusions, Key Optimizations & Q&A
- **Measured Optimization Wins:**
  - **Heap Sort (Floyd):** -38.8% comparisons vs. textbook sift-down.
  - **Hash Table (Double Hashing + 16 B slots):** 7.4x fewer miss probes at $\alpha = 0.90$, 3.5x less memory.
  - **DnC Room Allocator (Dominance Pruning + Two-Pointer):** 2.5x fewer comps, 8.2x less memory, 0 wasted seats in 0.024 ms.
  - **Zero Warnings & Zero Memory Leaks:** Compiled with `-std=c11 -Wall -Wextra -Werror -Wpedantic -O2`.
- **Ready for Q&A!**
