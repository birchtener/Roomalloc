# ITE 14 Oral Defense — Role-by-Role Presentation Scripts & Q&A Guide
*Matched Slide-for-Slide to `Exam Section & Room Assignment Engine.pptx` (14 Slides | 20-Minute Defense)*

---

## Presentation Flow & Time Budget (20 Minutes Total)

| Segment | Slides | Speaker | Target Time |
|---|---|---|---:|
| Opening, Team & Opaque Architecture | Slides 1 – 3 | **Role C** (Hash & Integration Lead) | 2.5 min |
| Searching & Runtime Decision Framework | Slides 4 – 5 | **Role A** (Search Architect) | 3.0 min |
| Sorting, Empirical Results & Growth Curves | Slides 6 – 8 | **Role B** (Sort & Measure Engineer) | 4.0 min |
| Open-Addressing Hashing & Load-Factor Sweep | Slides 9 – 10 | **Role C** (Hash & Integration Lead) | 3.0 min |
| Greedy vs. Meet-in-the-Middle DnC & Master Complexity | Slides 11 – 12 | **Role D** (DnC & Greedy Analyst) | 3.5 min |
| Live Console Demo, Optimization Gains & Q&A Handoff | Slides 13 – 14 | **Role C** (Lead) + **All Roles** | 4.0 min |

---

# ROLE C — Hash & Integration Lead
**Owned Files:** `include/engine.h`, `core/engine.c`, `core/hash.c`, `app/main.c`
**Assigned Slides:** Slides 1, 2, 3 (Opening) | Slides 9, 10 (Hashing) | Slides 13, 14 (Live Demo & Closing)

## Part 1 Script — Opening & Architecture (Slides 1 – 3)

### Slide 1: Title Slide (`Exam Section & Room Assignment Engine`)
> **Script:**
> "Good morning/afternoon everyone. Today we are presenting **Roomalloc** — our **Exam Section & Room Assignment Engine** built in strict C11 for our ITE 14 Course Project.
>
> Our goal is to solve a real-world university problem: managing exam sections across subjects, finding classes by ID or seat count, sorting schedules, and packing whole exam classes into auditoriums with zero wasted seats. Everything we show today compares multiple algorithm implementations with real experimental proof, alongside formal Big-O, Big-Theta, and Big-Omega bounds verified against live benchmark numbers."

### Slide 2: Project Ownership (`Team Role Accountability`)
> **Script:**
> "Our team divided the engine into four clearly owned modules:
> - **Role A** is our Search Architect owning `core/search.c`.
> - **Role B** is our Sort & Measure Engineer owning `core/sort.c` and the benchmark harness `app/bench.c`.
> - I am **Role C**, the Hash & Integration Lead owning the public boundary `include/engine.h`, the core pool `core/engine.c`, the hash table `core/hash.c`, and the interactive console `app/main.c`.
> - And **Role D** is our Divide-and-Conquer & Greedy Analyst owning `core/allocator.c`."

### Slide 3: System Architecture & Encapsulation
> **[Point to the 5-row structure table and the Layman Note at the bottom]**
>
> **Script:**
> "Before diving into individual algorithms, notice how our architecture enforces **opaque encapsulation** through `include/engine.h`. Client programs like `main.c` and `bench.c` only ever see an opaque pointer `ExamEngine*`. They cannot directly modify our internal array or hash table.
>
> In layman terms, `engine.h` is like a **car dashboard** — drivers use the steering wheel and pedals without ever reaching inside to push the pistons in `core/internal.h`. This protects critical invariants like `is_sorted_by_seats` and hash table index sync.
>
> Looking at our five core structures:
> 1. `ExamSection` is a compact **36-byte** fixed record holding `course_id`, `course_code`, `seat_count`, `priority_score`, `timeslot_id`, and `proctors_req`.
> 2. `HashSlot` is private inside `internal.h` and shrunk to just **16 bytes** — 3.5x smaller than duplicating the full record — giving us high CPU cache density for $O(1)$ CRUD.
> 3. `ExamEngine` manages our 2x-growing dynamic array, sorted flag, and hash table.
> 4. `RoomPlan` holds up to 32 assigned sections plus seats used, wasted, and total priority.
> 5. `CmpCtx` is our instrumentation hook logging comparisons, swaps, probes, auxiliary bytes, and high-resolution milliseconds on every API call.
>
> Now I'll hand it over to **Role A** to explain our Search architecture and runtime decision framework."

---

## Part 2 Script — Hashing & Load-Factor Sweep (Slides 9 – 10)

### Slide 9: Open-Addressing Hash Table Design
> **Script:**
> "Thank you, Role B. Now let's look at how we achieve **$O(1)$ average-time CRUD** by `course_id` in `core/hash.c`.
>
> In layman terms, think of our hash table as a wall of numbered lockers where a math formula instantly tells you which locker holds a course ID. We made four key engineering decisions:
> 1. **Murmur3 32-bit Finalizer:** Even if course IDs are sequential like `2000, 2001, 2002`, Murmur3 scrambles the bits uniformly so keys don't clump together, and our power-of-two table size lets us wrap indices with a single bitwise AND instead of slow modulo division.
> 2. **Compact 16-Byte `HashSlot`:** Instead of copying the 36-byte `ExamSection` into the hash table, each slot only stores `course_id`, `array_idx`, and `state` — cutting hash memory by **3.5x**.
> 3. **Single-Pass Insert & Lazy Tombstones:** When a course is deleted, we mark its slot as `SLOT_TOMBSTONE` — like leaving a *'was used'* sticky note on a locker so future lookups don't stop probing too early — and future inserts reuse the earliest tombstone. We also pair this with **swap-with-last** array compaction so deletion is $O(1)$ instead of $O(n)$ shifting.
> 4. **Auto-Rehash at 0.70 Effective Load** and **Selectable Probing**: We implemented both **Linear Probing** (`stride = 1`) and **Double Hashing** (odd secondary step `(h >> 16) | 1`). Because an odd step is always coprime to a power-of-two table size, Double Hashing is mathematically guaranteed to visit every slot while eliminating primary clustering."

### Slide 10: Hash Load-Factor Sweep (`α = 0.25 → 0.90`)
> **[Point to the 7.4x callout and the Linear vs. Double Hashing chart]**
>
> **Script:**
> "To prove this empirically, we turned off auto-rehash on a fixed 4,096-slot table and swept the load factor $\alpha$ from **0.25 all the way to 0.90**.
>
> Under **Linear Probing**, primary clustering causes a traffic-jam effect: unsuccessful lookups grow quadratically as $\frac{1}{2}(1 + \frac{1}{(1-\alpha)^2})$, exploding to **74.75 probes** at 90% full.
>
> Under **Double Hashing**, colliding keys scatter with custom jump sizes, so unsuccessful lookups grow gently as $\frac{1}{1-\alpha}$. At $\alpha = 0.90$, theory predicts **9.99 probes** and we measured **10.12 probes** — a **7.4x reduction**! Even after deleting 10% of keys to stress-test tombstones, 100% of remaining keys were found accurately (`PostDelOK = YES`). That directly justifies using **Double Hashing** as our default with a **0.70 auto-rehash threshold**.
>
> Next, **Role D** will present our Greedy vs. Divide-and-Conquer room allocator."

---

## Part 3 Script — Live Demo & Closing (Slides 13 – 14)

### Slide 13: 5-Minute Live Demo Walkthrough
> **Script:**
> "Let's now switch to our live terminal for a quick 5-step demonstration:
> 1. **Launch `exam_demo.exe`**: Notice it starts clean and clutter-free (`Dev Metrics: OFF`) — schedulers only see aligned tables and bordered cards. We can load our 12 CSC/ITE sample sections or generate custom random sections on the fly.
> 2. **O(1) CRUD**: We'll add a section, look it up by ID, update its seat count, and export to CSV in the `export/` folder.
> 3. **Toggle Developer Mode (`Option 10`)**: We'll flip `Developer Metrics: ON` so evaluators can see live comparisons, swaps, probes, load factor $\alpha$, and exact sub-millisecond timings.
> 4. **Sort & Assign Room**: We'll run `QuickIntro` sort, adaptive binary search, and compare **Greedy (295/300, 5 wasted)** side-by-side against **Optimal MitM DnC (300/300, 0 wasted)**.
> 5. **Run `exam_bench.exe`**: Finally, we'll run the full benchmark harness live to show our multi-$n$ growth curves and load-factor sweeps."

### Slide 14: Measured Optimization Gains & Closing
> **Script:**
> "To wrap up, our optimizations delivered four major verified gains — all compiled with zero warnings under strict C11 and zero memory leaks:
> - **38.8% fewer Heap Sort comparisons** via Floyd's bottom-up sift-down,
> - **7.4x fewer Hash miss probes** at $\alpha = 0.90$ via Double Hashing,
> - **8.2x less DnC memory** via dominance pruning and two-pointer combine, and
> - **87.2% fewer search comparisons** at $q = 160$ via our calibrated decision rule.
>
> Thank you! We are ready for the live demo and your technical questions."

## Role C — Anticipated Panel Q&A (with Detailed Layman + Technical Answers)
1. **Q: Why didn't you use Separate Chaining (linked lists) for the hash table?**
   - *Answer:* Separate chaining requires a separate `malloc` per inserted node and pointer chasing that hurts CPU cache performance. Open addressing keeps everything in one contiguous flat array (16 bytes per slot — 4 slots per cache line), and with Double Hashing + 0.70 auto-rehash we avoid clustering while keeping memory compact and leak-free.
2. **Q: Why must the Double Hashing step size be odd (`(h >> 16) | 1`)?**
   - *Answer:* Our table size $m$ is always a power of two (even). If the step size were even, it would only visit half (or fewer) of the slots and could miss empty slots. Any odd number is coprime to $2^k$, mathematically guaranteeing that probing visits all $m$ slots before repeating.
3. **Q: What happens if you delete a key and set the slot to `SLOT_EMPTY` instead of `SLOT_TOMBSTONE`?**
   - *Answer:* It would break probe chains! If Key B collided with Key A and was placed further down the chain, setting Key A's slot to `EMPTY` would make lookups for Key B stop early and falsely report "not found." A tombstone tells lookups to keep stepping while letting new inserts reuse the slot.
4. **Q: How does deleting a section stay $O(1)$ if `sections[]` is an array?**
   - *Answer:* Normally deleting from the middle of an array shifts all remaining elements left in $O(n)$. Instead, we copy the very last element into the removed slot, decrement `count`, and call `ht_update_index` once for that moved key — keeping removal $O(1)$ average!
5. **Q: What happens if someone switches from Double Hashing to Linear Probing when data is already loaded?**
   - *Answer:* `engine_set_probe_strategy` immediately calls `ht_rehash` on the existing table so every entry is repositioned along the new probe sequence — zero broken lookups.
6. **Q: Why keep `ExamEngine` opaque in `engine.h`?**
   - *Answer:* Information hiding guarantees callers can never accidentally mutate `sections[]` without updating `is_sorted_by_seats` or synchronizing `hash_table[]`.
7. **Q: Why does `main.c` start empty instead of pre-loading hardcoded data?**
   - *Answer:* Starting empty lets users import their own CSV, enter sections manually, or use our custom random generator with dynamically defined subject codes and ranges — while still offering the 12-section CSC/ITE sample in Option 9 for quick demos.
8. **Q: How do you prevent memory leaks across the whole engine?**
   - *Answer:* Every `malloc`/`calloc` has a deterministic `free`: temporary buffers in `sort.c` and `allocator.c` are freed before returning, and `engine_destroy` frees `hash_table`, `sections`, and the `ExamEngine` struct itself.

---

# ROLE A — Search Architect
**Owned File:** `core/search.c`
**Assigned Slides:** Slides 4, 5

## Script — Searching & Runtime Decision Framework (Slides 4 – 5)

### Slide 4: Iterative vs. Recursive Binary Search
> **[Point to the two comparison cards: Iterative 1.3210 ms vs. Recursive 1.3393 ms, and the Edge-Case PASS banner]**
>
> **Script:**
> "Thank you, Role C. My responsibility is the search module in `core/search.c`, which finds exam sections matching a target seat count within an optional `+/-` tolerance.
>
> We implemented both **Linear Search** — which scans sequentially in $O(n)$ on unsorted data — and **Lower-Bound Binary Search**, which divides a sorted array in half each step via $T(n) = T(n/2) + \Theta(1) = \Theta(\log_2 n)$.
>
> Three engineering details make our Binary Search rock-solid:
> 1. **Precondition Guard:** If the engine is empty or `is_sorted_by_seats` is false, Binary Search immediately returns `-1` instead of silently returning garbage.
> 2. **Deterministic Duplicate Parity:** Because we use a *lower-bound* loop (`hi = mid` when `seat_count >= lo_seat`), Binary Search always finds the **leftmost** duplicate — returning the exact same index as Linear Search.
> 3. **Iterative vs. Recursive Empirical Proof:** Over 20,000 queries at $n = 2,000$, both averaged **11.78 comparisons per query**, but **Iterative Binary Search** ran in **1.3210 ms** using **$O(1)$ stack space**, compared to **1.3393 ms** and **$O(\log n)$ call-stack frames** for Recursive. That's why Iterative is our production default.
>
> All edge cases — empty pool, single-element hit/miss, unsorted guard, duplicates, and missing keys — are automatically verified as **PASS**."

### Slide 5: Runtime Decision Framework (`n = 2,000`)
> **[Point to the 3 big KPI boxes: `q* = 25.5`, `87.2% fewer`, `3.1x faster`, and the break-even chart]**
>
> **Script:**
> "Now, how does the engine decide *automatically* between Linear and Binary Search? That's handled by `search_decide(n, query_count, is_sorted)`.
>
> In layman terms: if you have a messy stack of papers and only need to look up 5 items, just scan the pile — don't waste time alphabetizing it. But if you need 30 or 100 lookups, sorting once pays for itself immediately!
>
> Formally:
> - If $n \le 16$ or $q = 0$, we always pick **Linear** because CPU cache prefetching beats binary search branches on tiny arrays.
> - If the data is **already sorted**, we immediately pick **Binary**.
> - If the data is **unsorted**, we compare the estimated linear batch cost $q \cdot \frac{n}{2}$ against the calibrated Introsort + binary batch cost $1.15\,n\log_2 n + q(\log_2 n + 1)$.
>
> At $n = 2,000$, this yields a theoretical break-even of **$q^* = 25.5$ queries**. Our 50-trial benchmark confirms it: at $q = 30$, adaptive mode flips to Binary and immediately cuts comparisons from 34,698 down to 23,805. By $q = 160$, it cuts comparisons by **87.2%** (25,234 vs. 197,584) and runs **3.1x faster** in wall-clock time (`0.0995 ms` vs. `0.3110 ms`).
>
> Now I'll pass it to **Role B** to explain our five sorting algorithms and growth-curve proofs."

## Role A — Anticipated Panel Q&A (with Detailed Layman + Technical Answers)
1. **Q: Why did you write `mid = lo + (hi - lo) / 2` instead of `(lo + hi) / 2`?**
   - *Answer:* If `lo` and `hi` are very large `size_t` values, adding `lo + hi` can overflow past the maximum integer limit. Subtracting `hi - lo` first is mathematically identical and completely overflow-safe.
2. **Q: Why does your lower-bound Binary Search not stop immediately when `sections[mid].seat_count == target`?**
   - *Answer:* If there are duplicate seat counts (like two 150-seat classes at indices 8 and 9), stopping early could land on index 9 instead of 8. Narrowing `hi = mid` guarantees we always converge to the leftmost match (index 8), matching Linear Search deterministically.
3. **Q: Why is `1.15` in your `search_decide` formula?**
   - *Answer:* Pure $n \log_2 n$ underestimates real QuickSort/Introsort comparisons (our measured Introsort ratio is ~1.07x $n \log_2 n$, plus swap overhead). Using `1.15` calibrates the decision model to real empirical sort cost rather than an idealized textbook formula.
4. **Q: Why did Adaptive Search take 0.0929 ms vs. Linear 0.0509 ms at `q = 30`, even though Adaptive had fewer comparisons?**
   - *Answer:* Great observation! At `q = 30`, Adaptive already wins in *comparison count* (23,805 vs. 34,698), but sorting also swaps 36-byte structs in memory whereas Linear Search only reads `seat_count` sequentially. By `q = 80`, Binary Search dominates in both comparisons (75% fewer) and wall-clock time (`0.0938 ms` vs. `0.1546 ms`).
5. **Q: What prevents integer underflow when `tolerance > target_seats`?**
   - *Answer:* We compute `lo_seat = (target_seats > tolerance) ? (uint32_t)(target_seats - tolerance) : 0U;` and widen `hi_seat` to `uint32_t`, so `uint16_t` can never wrap around below 0 or above 65,535.
6. **Q: How did you compute `log2(n)` in `search_decide` without linking `-lm`?**
   - *Answer:* We wrote a tiny O(log n) `fast_log2(size_t n)` in `core/internal.h` using bit-length + a 3-term series on the fractional mantissa, accurate to `< 0.03%` with zero external math library dependency.
7. **Q: What happens to the hash table if `engine_find_sections_batch` decides to sort the array?**
   - *Answer:* Sorting moves structs to new indices, so `engine_find_sections_batch` sets `did_sort = true` and calls `ht_sync_indices(eng)` right afterward to keep every hash slot pointing to the right row.
8. **Q: When is Linear Search actually better than Binary Search?**
   - *Answer:* Three cases: (1) unsorted data with fewer than $q^*$ queries, (2) tiny arrays ($n \le 16$) where linear cache scan beats branchy binary search, or (3) when you expect the target near index 0 ($\Omega(1)$).

---

# ROLE B — Sort & Measure Engineer
**Owned Files:** `core/sort.c`, `app/bench.c`
**Assigned Slides:** Slides 6, 7, 8

## Script — Sorting, Empirical Results & Growth Curves (Slides 6 – 8)

### Slide 6: Sorting Algorithms & Optimizations
> **[Point to the 5-row sorting architecture table]**
>
> **Script:**
> "Thank you, Role A. I implemented our sorting engine in `core/sort.c` and our empirical benchmark harness in `app/bench.c`. All sorts order `sections[]` by `(seat_count ASC, course_id ASC)` with zero memory leaks and full `CmpCtx` instrumentation.
>
> Rather than stopping at textbook code, we applied targeted algorithmic optimizations to all four required sorts — and added a 5th variant (Iterative Merge Sort) for direct iterative-vs-recursive comparison:
> 1. **Insertion Sort:** Shift-based inner loop that skips self-writes when already in place — $\Omega(n)$ on sorted data, $O(n^2)$ worst, $O(1)$ space.
> 2. **Recursive Ping-Pong Merge Sort:** Allocates one buffer and alternates `src`/`dst` roles at every level — eliminating per-level `memcpy` and cutting memory traffic in half while staying stable $\Theta(n \log n)$.
> 3. **Iterative Bottom-Up Merge Sort:** Merges runs of width 1, 2, 4, 8... from the bottom up with **$O(1)$ call stack**, giving us direct iterative-vs-recursive evidence.
> 4. **Floyd's Bottom-Up Heap Sort:** Uses hole-shifting and Floyd's bounce-free sift-down (1 comparison per level instead of 2), cutting comparisons by **38.8%** while staying strictly **$O(1)$ space**.
> 5. **Introsort Quick Sort:** Combines Median-of-Three pivots, an insertion cutoff at $n \le 16$, smaller-first recursion ($O(\log n)$ stack), and a $2\lfloor\log_2 n\rfloor$ Heap Sort fallback — giving Quick Sort speed with an $O(n \log n)$ worst-case safety net!"

### Slide 7: Sorting Empirical Results (`n = 4,000`)
> **[Point to the 3 winner cards: Random `0.2077 ms`, Sorted `0.0070 ms`, Reverse `0.0903 ms`]**
>
> **Script:**
> "Here are our live benchmark results at $n = 4,000$ across **Random**, **Sorted**, and **Reverse** inputs — every single run verified `OK = YES` with averaged high-resolution timings:
> - On **Random** data, **QuickIntro** is fastest at **0.2077 ms**, closely followed by **Floyd Heap** (`0.2151 ms`), **Iterative Merge** (`0.2399 ms`), and **Recursive Merge** (`0.2592 ms`). Notice Iterative Merge beats Recursive Merge on random data while using zero recursion stack!
> - On **Sorted** data, **Insertion Sort** dominates at **0.0070 ms** with exactly `n - 1 = 3,999` comparisons and 0 swaps.
> - On **Reverse** data, Insertion Sort degrades to `7,998,000` comparisons (`14.4370 ms`), while **QuickIntro** finishes in **0.0903 ms** — over **150x faster** than Insertion Sort!"

### Slide 8: Sorting Growth-Curve Alignment
> **[Point to the flat Ratio columns across `n = 1,000` to `8,000`]**
>
> **Script:**
> "Finally, for **Theoretical-Empirical Alignment**, we swept $n$ across `1,000`, `2,000`, `4,000`, and `8,000` random sections and divided measured comparisons by the theoretical reference curve:
> - For **Insertion Sort** divided by $\frac{1}{4}n^2$, the ratio stays locked at **`1.010 → 1.015 → 1.008 → 1.011`** — an 8x increase in $n$ produces a 64x increase in work, proving $\Theta(n^2)$ empirically.
> - For **MergeRec**, **MergeIter**, **Floyd Heap**, and **QuickIntro** divided by $n\log_2 n$, every ratio stays flat between **`0.88` and `1.08`** across an 8x growth in $n$ — directly confirming Master Theorem Case 2: $T(n) = 2T(n/2) + \Theta(n) = \Theta(n \log_2 n)$.
>
> Now I'll hand it back to **Role C** to present our Hash Table design and load-factor results."

## Role B — Anticipated Panel Q&A (with Detailed Layman + Technical Answers)
1. **Q: How does Floyd's Bottom-Up Sift-Down reduce Heap Sort comparisons by 38.8%?**
   - *Answer:* Textbook Heap Sort checks both children AND checks whether the parent is already larger at every single level (2 comparisons/level). Because the bottom element swapped to the root is almost always small and belongs near a leaf anyway, Floyd's sinks the hole straight to a leaf using only 1 comparison/level (picking the bigger child), then bubbles the displaced element up just 1–2 steps.
2. **Q: Why is Ping-Pong Merge Sort faster than textbook Merge Sort?**
   - *Answer:* Textbook Merge Sort merges into `tmp` and then calls `memcpy(arr, tmp, ...)` at every recursion level. Ping-Pong swaps the roles of `arr` and `tmp` on each level/pass, eliminating all per-level write-back copies and cutting memory traffic in half.
3. **Q: Why did you upgrade Quick Sort to Introsort?**
   - *Answer:* Pure Quick Sort has an $O(n^2)$ worst case on adversarial inputs (even Median-of-Three has killer sequences). Tracking recursion depth and switching to `sort_heap` after $2\lfloor\log_2 n\rfloor$ levels guarantees $O(n \log n)$ worst-case time with zero overhead on normal inputs.
4. **Q: How do you guarantee Quick Sort uses only $O(\log n)$ stack space?**
   - *Answer:* After partitioning, we always recurse on the **smaller** subarray and loop iteratively on the **larger** subarray (tail-call elimination). Since the smaller half is at most $n/2$, stack depth can never exceed $\log_2 n$.
5. **Q: Why did Insertion Sort do exactly 3,999 comparisons on Sorted and 7,998,000 on Reverse at $n = 4,000$?**
   - *Answer:* Sorted: each of the $n - 1$ elements is compared once with its left neighbor ($4000 - 1 = 3,999 = \Omega(n)$). Reverse: element $i$ shifts past all $i$ previous elements, summing $\frac{n(n-1)}{2} = \frac{4000 \times 3999}{2} = 7,998,000 = O(n^2)$.
6. **Q: Which sorting algorithm is stable, and why does stability matter?**
   - *Answer:* Insertion Sort and both Merge Sorts are stable (they preserve original relative order on equal keys). Heap Sort and Quick Sort are unstable because long-range swaps can reorder equal items.
7. **Q: Why did you switch from `clock()` to `QueryPerformanceCounter` / `timespec_get`?**
   - *Answer:* Windows `clock()` has 1 ms resolution, so sub-millisecond $O(n \log n)$ sorts printed `0.000 ms`. High-resolution timers + multi-trial averaging give exact 4-decimal timings like `0.2077 ms` while keeping 100% C11 portability.
8. **Q: Why is Merge Sort's AuxBytes 144,000 at $n = 4,000$, while Heap and Quick are 0?**
   - *Answer:* Each `ExamSection` is 36 bytes, and $4,000 \times 36 = 144,000$ bytes for Merge Sort's single auxiliary buffer (freed immediately after sorting). Heap and Quick sort in-place (`0` heap bytes).

---

# ROLE D — Divide-and-Conquer & Greedy Analyst
**Owned File:** `core/allocator.c`
**Assigned Slides:** Slides 11, 12

## Script — Room Allocation & Master Complexity (Slides 11 – 12)

### Slide 11: Greedy vs. Meet-in-the-Middle DnC
> **[Point to the Greedy `295/300` vs. DnC `300/300` comparison cards and the `n = 28` callout]**
>
> **Script:**
> "Thank you, Role C. We formulated **Single-Room Exam Packing (`RoomPlan`)** as a constrained **0/1 Knapsack / Subset-Sum** problem: given all exam classes scheduled in the same timeslot and one room of capacity $C$, pick whole classes (without splitting any class) that maximize seats used $\le C$, breaking ties by highest priority score.
>
> We implemented and benchmarked two paradigms:
> 1. **In-Place Greedy Largest-Fit-First:** Sorts candidates descending using in-place Heap Sort (`0` extra sort bytes) and packs greedily in $\Theta(n \log n)$. It's blazingly fast, but because it cannot backtrack, it misses the optimum — in our 300-seat demo, it grabs a 200-seat class + 95-seat class = **295/300 (5 wasted seats)**, completely missing four smaller classes (`120 + 65 + 60 + 55`) that fill **300/300**!
> 2. **Optimized Meet-in-the-Middle Divide-and-Conquer:** Instead of brute-forcing $2^n$ subsets (268 million at $n = 28$), we divide the $m \le 32$ candidates into two halves of at most 16. Rather than doing a slow $O(n \cdot 2^{n/2})$ post-sort and binary search, we applied **three optimizations**:
>    - **Sorted Merge-Generation:** Builds each half's subset sums already in sorted order in linear time.
>    - **Exact Dominance Pruning:** Whenever two subsets in a half have the exact same seat total, we keep *only* the one with higher priority — 100% lossless, capping each half to $\min(2^{m/2}, C + 1)$ entries.
>    - **Two-Pointer Linear Combine:** Slides two pointers inward in $O(|L| + |R|)$ linear time.
>
> That drops complexity to **$O(\min(2^{n/2}, n \cdot C))$**. At $n = 28, C = 500$, brute force would check 268 million subsets; our optimized MitM uses just **8,569 comparisons**, **18 KB RAM**, and **0.024 ms** to achieve **0 wasted seats**! For university timeslots ($n \le 32$), DnC is clearly superior; Greedy remains an instant fallback if $n \gg 32$."

### Slide 12: Master Complexity Reference
> **[Gesture across the complete Ω / Θ / O / Aux Space table]**
>
> **Script:**
> "Slide 12 summarizes the complete asymptotic profile of every module in `Roomalloc` — from $\Omega(1)$ best-case lookups and $\Theta(\log n)$ binary search, to $\Theta(n \log n)$ Introsort, Floyd Heap, and Ping-Pong Merge Sort, down to $\Theta(\frac{1}{1-\alpha})$ Double Hashing and $O(\min(2^{n/2}, n \cdot C))$ Meet-in-the-Middle room allocation. Every single bound in this table has been reconciled against live operation counts in `exam_bench.exe`.
>
> I'll now hand it back to **Role C** to lead our live demonstration and closing summary."

## Role D — Anticipated Panel Q&A (with Detailed Layman + Technical Answers)
1. **Q: Why is room packing a 0/1 Knapsack problem instead of Fractional Knapsack?**
   - *Answer:* In Fractional Knapsack, you can cut an item in half — which is why Greedy works optimally there. In exam scheduling, you cannot split one class across two separate rooms; each section is either 100% in the room (`1`) or not (`0`), making it NP-hard 0/1 Knapsack where Greedy is only a heuristic.
2. **Q: How is Dominance Pruning guaranteed to be 100% exact (never losing the optimal answer)?**
   - *Answer:* Our objective maximizes `seats_used` first, then `total_score`. If two subsets in the left half both sum to exactly 120 seats, one with priority 30 and one with priority 45, the priority-30 subset can *never* beat the priority-45 subset regardless of what we pair it with from the right half. Discarding it is mathematically lossless!
3. **Q: How does the Two-Pointer Combine work without missing any valid pair?**
   - *Answer:* Both halves are strictly ascending in `seats` (and deduplicated to max priority per seat total). As pointer `i` increases `left[i].seats`, the maximum fitting `right[j-1].seats` can only decrease, so `j` only ever moves backward once — scanning all optimal pairs in $O(|L| + |R|)$ linear time.
4. **Q: Why did DnC auxiliary memory stay flat at 18,036 bytes for $n = 20, 24,$ and $28$ when $C = 500$?**
   - *Answer:* Because dominance pruning caps each half to at most `min(2^(m/2), room_capacity + 1)`. For `C = 500`, each half has at most `501` entries (`3 * 501 * 12 bytes = 18,036 bytes`), preventing exponential memory blowup!
5. **Q: What happens if a timeslot has MORE than 32 eligible sections?**
   - *Answer:* We cap `m` at `MAX_ROOM_SECTIONS (32)` so each half fits in a 16-bit mask (`2^16 = 65,536` max states). Before capping, we sort candidates descending by `(seat_count, priority_score)` using in-place Heap Sort so DnC optimizes over the 32 most impactful sections.
6. **Q: How do you reconstruct which sections were selected by DnC?**
   - *Answer:* Each `SubsetState` stores a 32-bit `mask` where bit `p` is `1` if item `p` was included. Once the winning `(best_lmask, best_rmask)` pair is found, a simple 32-iteration loop copies the selected `ExamSection` records into `RoomPlan`.
7. **Q: Why use Meet-in-the-Middle instead of standard $O(n \cdot C)$ Dynamic Programming?**
   - *Answer:* Standard DP scales poorly when room capacity $C$ is huge (e.g., 50,000 stadium seats), whereas Meet-in-the-Middle is independent of $C$ ($O(2^{n/2})$). By adding dominance pruning, our solver gets **the best of both worlds**: $O(\min(2^{n/2}, n \cdot C))$!
8. **Q: When would you actually choose Greedy over DnC in production?**
   - *Answer:* Only if a single timeslot had hundreds of candidate classes ($n \gg 32$) AND a huge capacity where approximate packing in microseconds is preferred over capping at 32. For normal university exam pools ($n \le 32$), DnC is both exact and instantaneous (`0.024 ms`).
