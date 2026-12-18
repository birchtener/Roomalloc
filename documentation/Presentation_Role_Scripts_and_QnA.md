# ITE 14 Oral Defense — Detailed Role-by-Role Presentation Scripts & Q&A Guide
*Matched Slide-for-Slide to `ITE14_Roomalloc_Presentation_Clean.pptx` (14 Slides | 20-Minute Defense & Live Demo)*

---

## Presentation Flow & Time Budget (20 Minutes Total)

| Segment | Slides | Speaker | Target Time |
|---|---|---|---:|
| Opening, Team Accountability & Opaque Architecture | Slides 1 – 2 | **Role C** (Hash & Integration Lead) | 2.5 min |
| Searching & Runtime Decision Framework | Slides 3 – 4 | **Role A** (Search Architect) | 3.0 min |
| Sorting Engine, Empirical Results & Growth Curves | Slides 5 – 7 | **Role B** (Sort & Measure Engineer) | 4.0 min |
| Open-Addressing Hashing & Load-Factor Sweep | Slides 8 – 9 | **Role C** (Hash & Integration Lead) | 3.0 min |
| Room Allocation, Benchmark & Master Complexity | Slides 10 – 12 | **Role D** (DnC & Greedy Analyst) | 3.5 min |
| Interactive Console Demo, Optimization Gains & Q&A | Slides 13 – 14 | **Role C** (Lead) + **All Roles** | 4.0 min |

**Role Time Totals:** Role A = `3.0 min` (Slides 3–4) | Role B = `4.0 min` (Slides 5–7) | Role C = `9.5 min` (Slides 1–2, 8–9, 13–14) | Role D = `3.5 min` (Slides 10–12).

---

# ROLE C — Hash & Integration Lead
**Owned Files:** `include/engine.h`, `core/engine.c`, `core/hash.c`, `app/main.c`
**Assigned Slides:** Slides 1 – 2 (Opening & Architecture) | Slides 8 – 9 (Hashing) | Slides 13 – 14 (Live Demo & Closing)

## Part 1 Script — Opening & Architecture (Slides 1 – 2)

### Slide 1: Title Slide & Team Role Accountability (`Exam Section & Room Assignment Engine`)
> **[Visual Cue: Stand confident on the title slide; gesture briefly to the two core pillars on the left and the Team Role Accountability card on the right as you introduce each member.]**
>
> **Spoken Script:**
> "Good morning/afternoon, everyone. Today we are presenting **Roomalloc** — our **Exam Section & Room Assignment Engine** engineered in strict C11 for our ITE 14 Course Project.
>
> University exam scheduling requires solving four algorithmic problems simultaneously: instant $O(1)$ record management by course ID, fast seat-range lookups, reliable multi-distribution sorting, and zero-waste auditorium packing where whole exam classes cannot be split across rooms.
>
> Throughout this defense, we back up every engineering choice with two pillars: **Comparative Implementation & Experimental Evidence** — benchmarking iterative versus recursive designs, probing strategies, and algorithmic paradigms with sub-millisecond precision — and **Asymptotic Derivations & Empirical Proof**, reconciling formal Big-O, Big-Theta, and Big-Omega bounds directly against live operation counters.
>
> Our team divided the codebase into four clearly owned modules:
> - **Role A**, our Search Architect, owns `core/search.c` and will cover **Slides 3 to 4**.
> - **Role B**, our Sort & Measure Engineer, owns `core/sort.c` and the benchmark harness `app/bench.c`, covering **Slides 5 to 7**.
> - I am **Role C**, the Hash & Integration Lead, owning `include/engine.h`, `core/engine.c`, `core/hash.c`, and the interactive console `app/main.c` — presenting **Slides 1–2, 8–9, and 13–14**.
> - Finally, **Role D**, our Divide-and-Conquer & Greedy Analyst, owns `core/allocator.c` and will present **Slides 10 to 12**."

**Detailed Report Explanation (Context for Slide 1):**
- **Strict C11 Standard:** Compiled with `-std=c11 -Wall -Wextra -Werror -Wpedantic` with zero warnings and zero memory leaks. No third-party libraries or external `-lm` math dependencies are required.
- **Why Comparative Evidence Matters:** Rather than presenting textbook algorithms in isolation, every module pairs at least two competing approaches (Linear vs. Binary, Iterative vs. Recursive Binary, 5 Sorting variants, Linear Probing vs. Double Hashing, Greedy vs. Meet-in-the-Middle DnC) and proves which wins under real workload constraints.

---

### Slide 2: System Architecture & Opaque Encapsulation
> **[Visual Cue: Trace the three-box pipeline at the top (`Client Drivers` -> `Public Boundary (engine.h)` -> `Private Core (internal.h)`), then walk down the 5-row structure table and highlight the Layman Note at the bottom.]**
>
> **Spoken Script:**
> "Slide 2 illustrates our system architecture and strict **opaque encapsulation**.
>
> Our real-world domain manages university exam sections across CSC and ITE subjects — `CSC102` through `CSC104` and `ITE10` through `ITE18`. Notice the three-tier boundary at the top: client drivers like `app/main.c` and `app/bench.c` only ever include `include/engine.h` and hold an opaque pointer `ExamEngine*`. They can never directly touch our internal array or hash table inside `core/internal.h`.
>
> In layman terms, `engine.h` works like a **car dashboard**: drivers use the steering wheel and pedals — our public API functions — without ever reaching inside to push the pistons in `internal.h`. This guarantees critical invariants: for example, whenever any mutation occurs, the engine automatically maintains `is_sorted_by_seats` and keeps every hash slot synchronized with the array.
>
> Looking at our five core data structures:
> 1. **`ExamSection`** (public, **36 bytes**) is a compact, fixed-layout record holding `course_id`, `course_code[24]`, `seat_count`, `priority_score`, `timeslot_id`, and `proctors_req`. Its small size makes value-copying during sorting and allocation cache-friendly.
> 2. **`HashSlot`** (private in `internal.h`, **16 bytes**) stores only `array_idx`, `course_id`, and `state`. Instead of duplicating the 36-byte section inside the hash table, this compact layout is **3.5x smaller**, fitting 4 slots per 64-byte CPU cache line for fast $O(1)$ CRUD.
> 3. **`ExamEngine`** (opaque handle) coordinates our 2x-growing dynamic `sections[]` array, the `is_sorted_by_seats` flag, the open-addressing `hash_table[]`, and the active `probe_strategy`.
> 4. **`RoomPlan`** (public) holds up to 32 assigned sections along with `room_capacity`, `seats_used`, `seats_wasted`, and `total_score`.
> 5. **`CmpCtx`** (public) is our instrumentation context passed to every API call, recording exact `comparisons`, `swaps`, `probes`, `aux_bytes`, and high-resolution `elapsed_ms` via Windows `QueryPerformanceCounter` or C11 `timespec_get`.
>
> I will now hand the floor to **Role A** to walk through our Search architecture and adaptive decision framework."

**Detailed Report Explanation (Context for Slide 2):**
- **Why Opaque Pointers Prevent Subtle Bugs:** If client code could modify `sections[i].seat_count` directly, Binary Search would silently return wrong answers because `is_sorted_by_seats` would still read `true`. Similarly, if client code deleted from `sections[]` directly, `hash_table[]` indices would go stale. Routing all mutations through `engine.h` makes invalid states unrepresentable.
- **Memory Alignment Detail:** `ExamSection` packs `uint32_t course_id` (4 B), `char course_code[24]` (24 B), `uint16_t seat_count` (2 B), `uint16_t priority_score` (2 B), `uint16_t timeslot_id` (2 B), and `uint16_t proctors_req` (2 B) = **36 bytes** total with zero wasted padding.

---

## Part 2 Script — Open-Addressing Hashing & Load-Factor Sweep (Slides 8 – 9)

### Slide 8: Open-Addressing Hash Table Design (`core/hash.c`)
> **[Visual Cue: Walk through the 5 bulleted engineering decisions on Slide 8, finishing with the Layman Note on locker probing.]**
>
> **Spoken Script:**
> "Thank you, Role B. Now let's examine how `core/hash.c` delivers **$O(1)$ average-time CRUD** lookups by `course_id`.
>
> Rather than using linked-list separate chaining — which scatters small `malloc` nodes across RAM and hurts CPU cache locality — we engineered an **open-addressing flat hash table** with five deliberate design decisions:
> 1. **Murmur3 32-bit Finalizer:** University course IDs are often sequential, like `2000, 2001, 2002`. A naive modulo hash clusters them immediately. Our Murmur3 bit-mixer achieves uniform avalanche across all 32 bits, and because our table capacity $m$ is always a power of two, index wrapping uses a single fast bitwise AND: `h(k) & (m - 1)`.
> 2. **Compact 16-Byte `HashSlot`:** Each slot stores only `(array_idx, course_id, state)` — **3.5x smaller** than duplicating the full `ExamSection` record, packing 4 full slots into every 64-byte L1 cache line.
> 3. **Single-Pass Insert with Tombstone Reuse:** Instead of probing once to check for duplicates and probing a second time to insert, our insert walks the probe sequence once, remembers the earliest `SLOT_TOMBSTONE` it passes, verifies the key does not already exist, and inserts right into that recycled slot.
> 4. **$O(1)$ Deletion & Auto-Rehash at $\alpha = 0.70$:** Deleting a key marks its hash slot as `SLOT_TOMBSTONE` so probe chains stay unbroken for keys placed further down the sequence. Simultaneously, we compact `sections[]` in $O(1)$ using **swap-with-last** (moving the final array element into the vacated index and updating its single hash pointer) instead of $O(n)$ array shifting. When effective load (`occupied + tombstones`) exceeds **0.70**, the table automatically rehashes and purges all tombstones.
> 5. **Selectable Probing Strategy:** We implemented both **Linear Probing** (`stride = 1`) and **Double Hashing**, where the secondary step is `(h >> 16) | 1`. Because any odd number is mathematically coprime to a power-of-two table size $2^k$, Double Hashing is guaranteed to visit every slot in the table while eliminating primary clustering.
>
> In layman terms, Linear Probing checks the very next locker over — creating traffic jams — whereas Double Hashing gives every colliding key its own custom jump size so lockers stay evenly spread."

**Detailed Report Explanation (Context for Slide 8):**
- **Effective Load Factor Formula:** $\alpha_{\text{eff}} = \frac{\text{count} + \text{tombstones}}{\text{capacity}}$. Triggering rehash on *effective* load (not just live `count`) ensures that heavy delete-and-insert workloads cannot fill the table with tombstones and degrade lookup speed to $O(m)$.
- **Live Strategy Switching:** Calling `engine_set_probe_strategy()` immediately rehashes existing entries into the newly selected probe sequence so live queries remain 100% consistent.

---

### Slide 9: Hash Load-Factor Sweep: Linear vs. Double Hashing
> **[Visual Cue: Point down the `α = 0.25 → 0.90` comparison table — especially the `0.70`, `0.80`, and `0.90` rows — and emphasize the `7.4x` callout banner.]**
>
> **Spoken Script:**
> "To prove the difference between Linear Probing and Double Hashing empirically, we disabled auto-rehash on a fixed **4,096-slot** table and swept the load factor $\alpha$ from **0.25 up to 0.90**, measuring average unsuccessful lookup probes and verifying post-deletion integrity after deleting 10% of keys.
>
> Watch what happens as the table fills up:
> - At low load ($\alpha = 0.25$), both strategies are nearly identical: **1.41 probes** for Linear vs. **1.34** for Double Hashing.
> - At our auto-rehash threshold ($\alpha = 0.70$), Linear Probing already climbs to **5.81 probes** (theory: `6.05`), while Double Hashing stays at just **3.16 probes** (theory: `3.33`).
> - At $\alpha = 0.90$, primary clustering causes Linear Probing to explode quadratically via $\frac{1}{2}(1 + \frac{1}{(1-\alpha)^2})$, reaching **74.75 probes** per miss!
> - Meanwhile, Double Hashing follows the uniform-hashing curve $\frac{1}{1-\alpha}$: theory predicts **9.99 probes**, and we measured **10.12 probes** — a **7.4x reduction** in miss probes!
>
> Crucially, after deleting 10% of inserted keys to stress-test tombstones, every single remaining key was retrieved with 100% accuracy (`PostDelOK = YES`) across all load factors. This experimental proof directly justifies choosing **Double Hashing** as our default strategy paired with an **$\alpha = 0.70$ auto-rehash threshold**.
>
> Now I'll hand it over to **Role D** to present our Room Allocation engine and Master Complexity summary."

**Detailed Report Explanation (Context for Slide 9):**
- **Why Linear Measured `74.75` vs. Theoretical `50.40` at $\alpha = 0.90$:** The textbook formula $\frac{1}{2}(1 + \frac{1}{(1-\alpha)^2})$ assumes infinite table size and independent uniform hashing; at 90% load on a finite 4,096-slot table, variance spikes sharply as giant contiguous clusters coalesce, making real-world Linear Probing *even worse* than its already-quadratic asymptotic expectation.
- **Why Double Hashing Tracks Theory So Closely (`10.12` vs `9.99`):** Independent secondary strides break up primary clusters, keeping actual probe behavior within 1.3% of the ideal $\frac{1}{1-\alpha}$ bound even at 90% capacity.

---

## Part 3 Script — Interactive Console Demo & Closing Summary (Slides 13 – 14)

### Slide 13: Interactive CRUD Console & Live Demo Plan
> **[Visual Cue: Briefly outline the left UX panel (`app/main.c`), then walk through the 5 numbered demo steps on the right before switching to the live terminal.]**
>
> **Spoken Script:**
> "Thank you, Role D. Before our final summary, Slide 13 outlines how we packaged the entire engine into a clean, user-friendly console application in `app/main.c` for real university schedulers — and our 5-step live defense walkthrough:
>
> First, notice our UX design: `exam_demo.exe` starts clean with **Developer Metrics OFF** by default, displaying aligned tables and bordered cards without raw algorithm counters cluttering the screen. It supports full $O(1)$ CRUD, manual entry or a custom random CSC/ITE generator, non-destructive updates where pressing Enter keeps existing fields, and CSV import/export. Whenever an instructor or evaluator wants to see under the hood, **Option 10 (Developer Options)** flips **Developer Metrics ON** live — revealing exact comparisons, swaps, probes, load factor $\alpha$, and sub-millisecond timings on every operation — and even lets us switch between Double Hashing and Linear Probing live.
>
> In our live demonstration right after Slide 14, we will run five steps:
> 1. **Launch `exam_demo.exe` & Load Data:** Start clean and load our 12 CSC/ITE sample sections via Option 9 (or generate custom sections via Option 1).
> 2. **$O(1)$ Hash CRUD & CSV Export:** Look up a section by `course_id` (Option 3), update its seat count (Option 4), and export the schedule to CSV in `export/`.
> 3. **Toggle Developer Metrics ON (Option 10):** Expose live operation counters and timings.
> 4. **Sort, Adaptive Search & Room Packing:** Sort with `QuickIntro`, run adaptive Binary Search, and compare **Greedy (295/300, 5 wasted)** side-by-side against **Optimal MitM DnC (300/300, 0 wasted)**.
> 5. **Execute `exam_bench.exe` Live:** Print the multi-$n$ growth curves, search break-even crossover, and hash load-factor sweeps live."

**Detailed Report Explanation (Context for Slide 13):**
- **Automated Verification Flag (`--demo`):** Running `exam_demo.exe --demo` executes a deterministic end-to-end showcase of all CRUD, search, sort, hash, and allocator routines — ideal as a fallback or rapid verification script during Q&A.
- **CSV I/O Robustness:** Exporting writes to the `export/` directory with standard headers (`course_id,course_code,seat_count,priority_score,timeslot_id,proctors_req`), and importing validates fields while populating both `sections[]` and `hash_table[]` in a single pass.

---

### Slide 14: Conclusions & Measured Optimization Gains
> **[Visual Cue: Point across the 4 headline KPI cards at the top (`-38.8%`, `7.4x`, `8.2x`, `-87.2%`), then summarize the Baseline vs. Optimized Impact table below.]**
>
> **Spoken Script:**
> "To conclude, Slide 14 summarizes the four verified engineering gains we achieved across `Roomalloc`, comparing every baseline implementation against our optimized final build:
> - **Heap Sort (Floyd's Bottom-Up Sift-Down):** Dropped comparisons at $n = 2,000$ from `37,660` down to `23,033` (`1.05x n log2 n`) — **38.8% fewer comparisons**.
> - **Hash Table (Double Hashing + 16-Byte Slots):** Cut miss probes at $\alpha = 0.90$ from `74.75` down to `10.12` and shrank slot size from 56 bytes to 16 bytes — **7.4x fewer probes and 3.5x less RAM**.
> - **DnC Room Allocator (Dominance Pruning + Two-Pointer Combine):** Cut comparisons at $n = 24$ from `9,466` down to `3,807` and capped memory from `147 KB` down to `18 KB` — **2.5x fewer comparisons and 8.2x less RAM**.
> - **Search Decision Model (`search_decide`):** Cut comparisons at $q = 160$ from `197,584` down to `25,234` — **87.2% fewer comparisons and 3.1x faster wall-clock execution**.
>
> All of this compiles under strict C11 with `-Wall -Wextra -Werror -Wpedantic`, zero warnings, zero memory leaks, and a 100% PASS verification suite.
>
> Thank you! We are now ready to launch the live demonstration and answer any technical questions from the panel."

**Detailed Report Explanation (Context for Slide 14):**
- **End-to-End Traceability:** Every single number in Slide 14's table is directly reproducible from `exam_bench.exe` without hardcoding or simulation — giving the panel full confidence in the integrity of our experimental methodology.

---

## Role C — Anticipated Panel Q&A (Layman + Technical Answers)
1. **Q: Why didn't you use Separate Chaining (linked lists) for the hash table?**
   - *Answer:* Separate chaining requires a separate `malloc` per inserted node and pointer chasing that causes CPU cache misses. Open addressing keeps everything in one contiguous flat array (16 bytes per slot — 4 slots per 64-byte cache line), and with Double Hashing + 0.70 auto-rehash we eliminate clustering while keeping memory compact and leak-free.
2. **Q: Why must the Double Hashing step size be odd (`(h >> 16) | 1`)?**
   - *Answer:* Our table size $m$ is always a power of two (even). If the step size were even, it would share a common factor with $m$ and only visit half (or fewer) of the slots, potentially missing empty slots. Any odd number is coprime to $2^k$, mathematically guaranteeing that probing visits all $m$ slots before repeating.
3. **Q: What happens if you delete a key and set the slot to `SLOT_EMPTY` instead of `SLOT_TOMBSTONE`?**
   - *Answer:* It would break probe chains! If Key B collided with Key A and was placed further down the chain, setting Key A's slot to `EMPTY` would cause lookups for Key B to stop early and falsely report "not found." A tombstone tells lookups to keep probing while letting future inserts reuse the slot.
4. **Q: How does deleting a section stay $O(1)$ if `sections[]` is an array?**
   - *Answer:* Normally deleting from the middle of an array shifts all remaining elements left in $O(n)$. Instead, we copy the very last element into the removed index, decrement `count`, and call `ht_update_index` once for that moved key — keeping removal $O(1)$ average!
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
**Assigned Slides:** Slides 3 – 4

## Script — Searching & Runtime Decision Framework (Slides 3 – 4)

### Slide 3: Searching & Iterative vs. Recursive Binary Search
> **[Visual Cue: Point first to the three architectural bullets on top, then to the two Empirical Evidence cards (`1.3210 ms` vs. `1.3393 ms`), and finally walk down the Verified Edge Case PASS table.]**
>
> **Spoken Script:**
> "Thank you, Role C. I am **Role A**, the Search Architect responsible for `core/search.c`, which locates exam sections matching a target seat count within an optional `+/-` tolerance range `[target - tol, target + tol]`.
>
> We implemented both **Linear Search** and **Lower-Bound Binary Search** (in both Iterative and Recursive variants):
> - **Linear Search (`engine_search_linear`)** scans sequentially over unsorted data with overflow-safe 32-bit range bounds: Best $\Omega(1)$, Average $\Theta(n)$, Worst $O(n)$, and $O(1)$ auxiliary space.
> - **Lower-Bound Binary Search** halves the search space each step via the recurrence $T(n) = T(n/2) + \Theta(1) \Rightarrow \Theta(\log_2 n)$. Crucially, it enforces an `is_sorted_by_seats` precondition guard — returning `-1` with 0 comparisons if called on unsorted data — and uses a lower-bound narrowing loop (`hi = mid` whenever `seat_count >= lo_seat`) so it always converges to the **exact leftmost duplicate**, matching Linear Search deterministically.
>
> To choose our production default, we ran **20,000 queries at $n = 2,000$** comparing Iterative vs. Recursive Binary Search:
> - Both averaged the exact same **11.78 comparisons per query**,
> - Yet **Iterative Binary Search** finished faster at **1.3210 ms** using strictly **$O(1)$ stack space**, whereas **Recursive Binary Search** took **1.3393 ms** and consumed **$O(\log n)$ call-stack frames**. Eliminating function-call frame overhead makes Iterative Binary our production default.
>
> Finally, our automated edge-case table at the bottom verifies **100% PASS** across every boundary condition: empty pool (`-1`), single-element hit and miss (`0 / -1` with zero off-by-one errors), unsorted array guard (`-1` with 0 comps), and duplicate keys (`150` returning index `8` across Linear, Iterative, and Recursive — with Binary using just `5` comparisons vs. Linear's `9`)."

**Detailed Report Explanation (Context for Slide 3):**
- **Overflow-Safe Range Bounds:** Because `seat_count` is `uint16_t`, subtracting `target - tol` directly in unsigned 16-bit math could underflow if `tol > target`. We widen to `uint32_t` and clamp `lo_seat = (target > tol) ? (uint32_t)(target - tol) : 0U`, guaranteeing safe range checks even for extreme tolerances.
- **Why Leftmost Duplicate Parity Matters:** In exam scheduling, multiple sections often share identical seat counts (e.g., 150 seats). Returning the leftmost match ensures that switching between Linear and Binary Search never changes program output — a critical correctness invariant for adaptive dispatch.

---

### Slide 4: Runtime Decision Framework (`search_decide`)
> **[Visual Cue: Point to the calibrated cost formula at the top, trace the `q = 1` through `q = 160` rows in the table (highlighting the flip from `LINEAR` to `BINARY` at `q = 30`), and finish on the three KPI cards (`q* = 25.5`, `-87.2%`, `3.1x Faster`).]**
>
> **Spoken Script:**
> "Now, how does `Roomalloc` decide *automatically* at runtime whether to scan linearly or sort once and run binary searches? That decision is handled by `search_decide(n, query_count, is_sorted)` on Slide 4.
>
> In layman terms: if you have a messy stack of exam papers and only need to look up 5 classes, just scan the pile — don't waste time sorting it first. But if you need 30 or 160 lookups, sorting once pays for itself dramatically.
>
> Formally, our calibrated cost model applies three rules:
> 1. If $n \le 16$ or $q = 0$, always pick **LINEAR**, because sequential CPU cache prefetching outperforms branchy binary search on tiny arrays.
> 2. If the array is **already sorted**, immediately pick **BINARY**.
> 3. If **unsorted**, compare expected Linear batch cost $q \cdot \frac{n}{2}$ against the calibrated Introsort + Binary batch cost $1.15 \cdot n\log_2 n + q(\log_2 n + 1)$.
>
> At $n = 2,000$, solving that inequality gives a theoretical break-even point of **$q^* = 25.5$ queries**. Look at our 50-trial empirical table:
> - For $q = 1, 10,$ and $25$, `search_decide` chooses **LINEAR** — avoiding unnecessary sort overhead.
> - At **$q = 30$** (just past $q^* = 25.5$), it flips to **BINARY** and immediately drops comparisons from `34,698` down to `23,805`.
> - By **$q = 80$**, Adaptive wins in both comparisons (`24,355` vs. `98,316`) and wall-clock time (`0.0938 ms` vs. `0.1546 ms`).
> - And by **$q = 160$**, Adaptive slashes comparisons by **87.2%** (`25,234` vs. `197,584`) and runs **3.1x faster** in real wall-clock time (`0.0995 ms` vs. `0.3110 ms`)!
>
> I'll now hand it over to **Role B** to present our five sorting algorithms, empirical benchmarks, and growth-curve proofs."

**Detailed Report Explanation (Context for Slide 4):**
- **Why `q = 30` has fewer comparisons (`23,805` vs `34,698`) but slightly higher ms (`0.0929` vs `0.0509`):** Comparisons are only part of wall-clock time; sorting also writes and swaps 36-byte `ExamSection` structs in memory, whereas Linear Search is read-only sequential scanning. Thus comparison break-even occurs at `q = 26`, while wall-clock break-even occurs around `q = 50–60`, and by `q = 160` the speedup reaches `3.1x`.
- **Calibrated Constant `1.15`:** Measured Introsort comparisons average `~1.07 * n log2 n`. Using `1.15` absorbs swap overhead and prevents premature sorting right at the boundary.

---

## Role A — Anticipated Panel Q&A (Layman + Technical Answers)
1. **Q: Why did you write `mid = lo + (hi - lo) / 2` instead of `(lo + hi) / 2`?**
   - *Answer:* If `lo` and `hi` are very large `size_t` values, adding `lo + hi` can overflow past the maximum integer limit. Subtracting `hi - lo` first is mathematically identical and completely overflow-safe.
2. **Q: Why does your lower-bound Binary Search not stop immediately when `sections[mid].seat_count == target`?**
   - *Answer:* If there are duplicate seat counts (like two 150-seat classes at indices 8 and 9), stopping early could land on index 9 instead of 8. Narrowing `hi = mid` guarantees we always converge to the leftmost match (index 8), matching Linear Search deterministically.
3. **Q: Why is `1.15` in your `search_decide` formula?**
   - *Answer:* Pure $n \log_2 n$ underestimates real QuickSort/Introsort work (our measured Introsort ratio is ~1.07x $n \log_2 n$, plus swap overhead). Using `1.15` calibrates the decision model to real empirical sort cost rather than an idealized textbook formula.
4. **Q: Why did Adaptive Search take `0.0929 ms` vs. Linear `0.0509 ms` at `q = 30`, even though Adaptive had fewer comparisons?**
   - *Answer:* Great observation! At `q = 30`, Adaptive already wins in *comparison count* (`23,805` vs. `34,698`), but sorting also swaps 36-byte structs in memory whereas Linear Search only reads `seat_count` sequentially. By `q = 80`, Binary Search dominates in both comparisons (75% fewer) and wall-clock time (`0.0938 ms` vs. `0.1546 ms`).
5. **Q: What prevents integer underflow when `tolerance > target_seats`?**
   - *Answer:* We compute `lo_seat = (target_seats > tolerance) ? (uint32_t)(target_seats - tolerance) : 0U;` and widen `hi_seat` to `uint32_t`, so `uint16_t` can never wrap around below 0 or above 65,535.
6. **Q: How did you compute `log2(n)` in `search_decide` without linking `-lm`?**
   - *Answer:* We wrote a tiny $O(\log n)$ `fast_log2(size_t n)` in `core/internal.h` using bit-length plus a 3-term series on the fractional mantissa, accurate to `< 0.03%` with zero external math library dependency.
7. **Q: What happens to the hash table if `engine_find_sections_batch` decides to sort the array?**
   - *Answer:* Sorting moves structs to new indices, so `engine_find_sections_batch` sets `did_sort = true` and calls `ht_sync_indices(eng)` right afterward to keep every hash slot pointing to the right row.
8. **Q: When is Linear Search actually better than Binary Search?**
   - *Answer:* Three cases: (1) unsorted data with fewer than $q^*$ queries, (2) tiny arrays ($n \le 16$) where linear cache scan beats branchy binary search, or (3) when you expect the target near index 0 ($\Omega(1)$).

---

# ROLE B — Sort & Measure Engineer
**Owned Files:** `core/sort.c`, `app/bench.c`
**Assigned Slides:** Slides 5 – 7

## Script — Sorting Engine, Empirical Results & Growth Curves (Slides 5 – 7)

### Slide 5: Sorting Algorithms & Engineering Optimizations
> **[Visual Cue: Walk row-by-row down the 5-algorithm table on Slide 5, emphasizing the Optimization & Engineering Rationale column and finishing with the Layman Note.]**
>
> **Spoken Script:**
> "Thank you, Role A. I am **Role B**, the Sort & Measure Engineer owning `core/sort.c` and our benchmark harness `app/bench.c`. All five sorting variants order `sections[]` lexicographically by `(seat_count ASC, course_id ASC)` with zero memory leaks and an $O(n)$ hash index re-sync afterward.
>
> Rather than submitting plain textbook implementations, we applied targeted algorithmic optimizations to all four required sorts — and added a fifth variant (**Iterative Bottom-Up Merge Sort**) for direct iterative-versus-recursive proof:
> 1. **Insertion Sort** ($\Omega(n)$ best, $\Theta(n^2)$ avg/worst, $O(1)$ stable): Uses a shift-based inner loop that skips self-writes when an element is already in place — dominating already-sorted datasets at `0.0070 ms` for $n = 4,000$.
> 2. **Recursive Ping-Pong Merge Sort** ($\Theta(n \log n)$ all cases, $\Theta(n) + O(\log n)$ stable): Allocates one auxiliary buffer and alternates `src`/`dst` roles at every recursion level — eliminating per-level `memcpy` write-backs and cutting memory traffic in half.
> 3. **Iterative Bottom-Up Merge Sort** ($\Theta(n \log n)$ all cases, $\Theta(n) + O(1)$ stack, stable): Merges runs of width 1, 2, 4, 8... from the bottom up, removing the recursion call stack completely.
> 4. **Floyd's Bottom-Up Heap Sort** ($\Theta(n \log n)$ all cases, $O(1)$ in-place): Combines hole-shifting with Floyd's bounce-free sift-down (1 comparison per level instead of 2), cutting comparisons by **38.8%** while staying strictly in-place.
> 5. **Quick Sort upgraded to Introsort** ($\Theta(n \log n)$ all cases, $O(\log n)$ stack, in-place): Pairs Median-of-Three pivot selection with an insertion cutoff ($n \le 16$), smaller-first recursion for guaranteed $O(\log n)$ stack depth, and a $2\lfloor\log_2 n\rfloor$ Heap Sort fallback — delivering Quick Sort speed with an ironclad $O(n \log n)$ worst-case safety net."

**Detailed Report Explanation (Context for Slide 5):**
- **Lexicographic Tie-Breaking:** Comparing `seat_count` first and `course_id` second ensures deterministic ordering even for unstable sorts (Heap Sort and Introsort), since `course_id` is unique across all sections.
- **Why Ping-Pong Merge Matters:** Standard Merge Sort copies `n` elements from `tmp` back to `arr` at every level ($\log_2 n$ full-array copies). Ping-Pong simply flips pointers between levels, halving total struct reads/writes.

---

### Slide 6: Sorting Empirical Results (`n = 4,000`, 3 Distributions)
> **[Visual Cue: Point across the three distribution columns (`Random`, `Sorted`, `Reverse`) in the `n = 4,000` table, then highlight the three Key Empirical Conclusions bullets.]**
>
> **Spoken Script:**
> "Slide 6 shows our live empirical benchmark at **$n = 4,000$** across **Random**, **Sorted**, and **Reverse** inputs — every run verified `OK = YES` with zero memory leaks and averaged high-resolution timings:
> - On **Random** data, **QuickIntro** wins at **0.2077 ms** (`51,853` comparisons), closely followed by **Floyd Heap** at `0.2151 ms` (`50,071` comps), **Iterative Merge** at `0.2399 ms`, and **Recursive Merge** at `0.2592 ms`. Notice our direct iterative-vs-recursive evidence: **MergeIter beats MergeRec on random data (`0.2399` vs `0.2592 ms`) while using strictly $O(1)$ call stack!**
> - On **Sorted** data, **Insertion Sort** dominates at **0.0070 ms** with exactly `n - 1 = 3,999` comparisons — confirming $\Omega(n)$ best-case behavior.
> - On **Reverse** data, Insertion Sort collapses to its worst case: **`7,998,000` comparisons** (`n(n-1)/2`) and **`14.4370 ms`**. Meanwhile, **QuickIntro** finishes the exact same reversed input in **0.0903 ms** — **160x faster** than Insertion Sort!"

**Detailed Report Explanation (Context for Slide 6):**
- **Why QuickIntro is Faster on Sorted/Reverse (`0.0645 / 0.0903 ms`) than Random (`0.2077 ms`):** Median-of-Three picks the exact middle element on sorted and reversed arrays, producing perfectly balanced 50/50 partitions with minimal branch mispredictions! On random data, unpredictable branch directions cost more CPU pipeline flushes.
- **Why HeapFloyd has Slightly Fewer Comparisons than QuickIntro on Random (`50,071` vs `51,853`) yet Slightly Slower Time (`0.2151` vs `0.2077 ms`):** QuickSort scans linearly through contiguous memory (excellent L1 cache locality), whereas Heap Sort jumps between parent `i` and children `2i+1, 2i+2` (strided cache access).

---

### Slide 7: Sorting Growth-Curve Alignment (`n = 1,000` to `8,000`)
> **[Visual Cue: Sweep horizontally across the `Ratio` values inside parentheses from `n = 1,000` to `n = 8,000`, showing how flat every row remains.]**
>
> **Spoken Script:**
> "Finally, Slide 7 proves **Theoretical-Empirical Alignment** across an **8x jump in input size** — from $n = 1,000$ to $2,000$, $4,000$, and $8,000$ random sections — by dividing measured comparisons by each algorithm's theoretical reference curve:
> - For **Insertion Sort** divided by $\frac{1}{4}n^2$, the ratio stays locked at **`1.010 → 1.015 → 1.008 → 1.011`**. Multiplying $n$ by 8 multiplies work by 64 (`252,450` to `16,180,314`), empirically proving $\Theta(n^2)$.
> - For all four $O(n \log n)$ algorithms divided by $n \log_2 n$:
>   - **MergeRec** holds steady at **`0.875 → 0.885 → 0.895 → 0.902`**,
>   - **MergeIter** mirrors it at **`0.877 → 0.886 → 0.895 → 0.903`**,
>   - **Floyd Heap** stays flat at **`1.058 → 1.050 → 1.046 → 1.043`** (down from ~1.72x before Floyd's optimization!), and
>   - **QuickIntro** stays flat at **`1.051 → 1.070 → 1.083 → 1.072`**.
>
> Because every Measured-to-Theory ratio stays constant across an 8x increase in $n$, we have direct empirical proof of **Master Theorem Case 2**: $T(n) = 2T(n/2) + \Theta(n) = \Theta(n \log_2 n)$.
>
> I'll now hand it back to **Role C** to explain our Open-Addressing Hash Table and load-factor sweep."

**Detailed Report Explanation (Context for Slide 7):**
- **Why Merge Sort's Ratio is `< 1.0` (`~0.88–0.90`):** Merging two sorted halves of size $k$ finishes as soon as *either* half is exhausted, taking on average slightly fewer than $2k - 1$ comparisons per merge — yielding $\approx 0.90 \cdot n\log_2 n$ on random inputs.
- **Why Insertion Sort's Expected Reference is $n^2 / 4$:** On a uniformly random permutation, each element $i$ is expected to shift halfway back through the $i$ already-sorted elements, summing $\sum_{i=1}^{n-1} \frac{i}{2} \approx \frac{n^2}{4}$.

---

## Role B — Anticipated Panel Q&A (Layman + Technical Answers)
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
8. **Q: Why is Merge Sort's AuxBytes `144,000` at $n = 4,000$, while Heap and Quick are `0`?**
   - *Answer:* Each `ExamSection` is 36 bytes, and $4,000 \times 36 = 144,000$ bytes for Merge Sort's single auxiliary buffer (freed immediately after sorting). Heap and Quick sort in-place (`0` heap bytes).

---

# ROLE D — Divide-and-Conquer & Greedy Analyst
**Owned File:** `core/allocator.c`
**Assigned Slides:** Slides 10 – 12

## Script — Room Allocation, Benchmark & Master Complexity (Slides 10 – 12)

### Slide 10: Room Allocation: Greedy vs. Divide-and-Conquer
> **[Visual Cue: Point to the 0/1 Knapsack problem box at the top, then contrast the left card (In-Place Greedy Largest-Fit-First) against the right card (Optimized Meet-in-the-Middle DnC) and the Layman Note.]**
>
> **Spoken Script:**
> "Thank you, Role C. I am **Role D**, owning our Room Allocation engine in `core/allocator.c`.
>
> We formulated **Single-Room Exam Packing (`RoomPlan`)** as a constrained **0/1 Knapsack / Subset-Sum** problem: given all exam sections scheduled in the same timeslot and one room of capacity $C$, pick whole classes — never splitting a class across rooms — to maximize `seats_used <= C` (minimizing wasted seats), breaking ties by highest `priority_score`.
>
> We implemented and compared two distinct algorithmic paradigms:
> 1. **In-Place Greedy Largest-Fit-First:** Sorts eligible candidates descending using in-place Heap Sort (`0` auxiliary sort bytes) and packs greedily in one linear pass in $\Theta(n \log n)$ time. It's instantaneous, *but* because Greedy can never backtrack, grabbing a large class early frequently traps it with unfillable leftover chairs — for example, in our 300-seat demo, Greedy packs `200 + 95 = 295/300` (5 wasted seats), completely missing four smaller classes (`120 + 65 + 60 + 55`) that fill **300/300**.
> 2. **Optimized Meet-in-the-Middle Divide-and-Conquer:** Instead of brute-forcing $2^n$ subsets, we follow the three DnC phases:
>    - **Divide:** Split $m \le 32$ eligible sections into Left and Right halves of at most 16 sections each.
>    - **Conquer:** Build each half's subset sums via **sorted merge-generation** and apply **exact max-score dominance pruning** — whenever two subsets in a half share the exact same seat total, keep *only* the one with higher priority. This is 100% lossless and caps each half at $\min(2^{m/2}, C + 1)$ states!
>    - **Combine:** Slide **two pointers** inward across the two sorted halves in linear $O(|L| + |R|)$ time — dropping total complexity to **$O(\min(2^{n/2}, n \cdot C))$** while guaranteeing the exact mathematical optimum!"

**Detailed Report Explanation (Context for Slide 10):**
- **Why Dominance Pruning Is 100% Lossless:** Suppose subset $A$ and subset $B$ in the left half both total 120 seats, with priority scores 45 and 30 respectively. For *any* right-half subset $R$, pairing $A + R$ yields the exact same seat count as $B + R$ with strictly higher priority. Therefore $B$ can never be part of a strictly better solution and is safely discarded during generation.
- **Why Sorted Merge-Generation Beats Post-Sorting:** Naive MitM generates all $2^{m/2}$ states unsorted and then runs `qsort` in $O(m \cdot 2^{m/2})$. Merging the previous sorted list with the shifted list (`seats + item.seats`) keeps the array sorted at every step and prunes duplicates immediately on the fly.

---

### Slide 11: Greedy vs. DnC Benchmark (`Capacity = 500, n = 8..28`)
> **[Visual Cue: Walk down the `Greedy Used/W` vs. `DnC Used/W` columns in the benchmark table, then point directly at the flat `18,036` bytes in `D Aux (B)` for `n = 20, 24, 28` and the `0.0236 ms` runtime.]**
>
> **Spoken Script:**
> "Slide 11 presents our empirical head-to-head benchmark across $n = 8$ up to $n = 28$ sections for a **500-seat auditorium**.
>
> Look closely at the optimality gap:
> - **Greedy** wastes seats on almost every input — **42 wasted** at $n = 8$, **14 wasted** at $n = 20$, **10 wasted** at $n = 24$, and **2 wasted** at $n = 28$.
> - **Optimized MitM DnC** achieves **500/500 — literally 0 wasted seats** — across every single pool from $n = 12$ all the way to $n = 28$ (and 498/500 vs. Greedy's 458/500 at $n = 8$)!
>
> Now look at the efficiency numbers at **$n = 28$**:
> - Brute force would evaluate $2^{28} \approx$ **268 million** subsets.
> - Our optimized Meet-in-the-Middle finishes in just **8,569 comparisons** and **0.0236 milliseconds** — less than 24 microseconds!
> - Even more impressively, notice the **`D Aux (B)`** column: memory stays completely flat at **18,036 bytes (~18 KB)** for $n = 20, 24,$ and $28$! That's our dominance pruning capping each half at `C + 1 = 501` states — delivering **2.5x fewer comparisons and 8.2x less RAM** than naive MitM.
>
> **Domain Justification:** Because university exam timeslots naturally have $n \le 32$ eligible sections per room, **Optimized MitM DnC** is clearly the superior production choice, while **Greedy** remains an instant $O(n \log n)$ fallback if a workload ever exceeds $n \gg 32$."

**Detailed Report Explanation (Context for Slide 11):**
- **Exact Math Behind `18,036` Bytes:** Each `SubsetState` is 12 bytes (`uint32_t mask`, `uint32_t seats`, `uint32_t score`). Dominance pruning caps each half to at most `C + 1 = 501` states. Three working buffers (`left`, `right`, `scratch`) $\times 501 \times 12\text{ bytes} = 18,036\text{ bytes}$ — completely independent of $2^{n/2}$ once $2^{n/2} > C + 1$!

---

### Slide 12: Master Asymptotic Complexity Reference
> **[Visual Cue: Gesture across the full 10-row Master Complexity table (`Best Ω`, `Average Θ`, `Worst O`, `Auxiliary Space`) to tie all four roles' modules together.]**
>
> **Spoken Script:**
> "Finally, Slide 12 brings all four roles together into our **Master Asymptotic Complexity Reference** — covering every module in `Roomalloc`:
> - **Searching:** Linear Search ($\Omega(1)$ to $O(n)$, $O(1)$ space) vs. Binary Search ($\Theta(\log_2 n)$, with $O(1)$ stack for Iterative vs. $O(\log n)$ for Recursive).
> - **Sorting:** Insertion Sort ($\Omega(n)$ sorted, $\Theta(n^2)$ average/worst, $O(1)$ stable) vs. our four guaranteed $\Theta(n \log n)$ algorithms — Recursive and Iterative Merge Sort, in-place Floyd Heap Sort ($O(1)$ space), and Introsort Quick Sort ($O(\log n)$ stack).
> - **Hashing:** Open-Addressing CRUD with 16-byte slots — contrasting Linear Probing's quadratic miss growth $\Theta(\frac{1}{(1-\alpha)^2})$ against Double Hashing's linear miss growth $\Theta(\frac{1}{1-\alpha})$.
> - **Room Allocation:** In-Place Greedy ($\Theta(n \log n)$, $O(1)$ sort aux) vs. Optimized MitM DnC ($O(\min(2^{n/2}, n \cdot C))$ time and $O(\min(2^{n/2}, C))$ space).
>
> Every single theoretical bound in this table has been reconciled directly against exact operation counters and sub-millisecond wall-clock timings from `exam_bench.exe`.
>
> I will now pass it back to **Role C** to walk through our interactive console demo plan and final conclusions."

**Detailed Report Explanation (Context for Slide 12):**
- **Why DnC Shows $\Omega(2^{n/2})$ Best Case:** Even if an exact fit `seats == C` is found early during the combine phase, Meet-in-the-Middle still generates the left and right half subsets (unless pruned by `C + 1`), so its work scales with $\min(2^{n/2}, n \cdot C)$.

---

## Role D — Anticipated Panel Q&A (Layman + Technical Answers)
1. **Q: Why is room packing a 0/1 Knapsack problem instead of Fractional Knapsack?**
   - *Answer:* In Fractional Knapsack, you can cut an item in half — which is why Greedy works optimally there. In exam scheduling, you cannot split one class across two separate rooms; each section is either 100% in the room (`1`) or not (`0`), making it NP-hard 0/1 Knapsack where Greedy is only a heuristic.
2. **Q: How is Dominance Pruning guaranteed to be 100% exact (never losing the optimal answer)?**
   - *Answer:* Our objective maximizes `seats_used` first, then `total_score`. If two subsets in the left half both sum to exactly 120 seats, one with priority 30 and one with priority 45, the priority-30 subset can *never* beat the priority-45 subset regardless of what we pair it with from the right half. Discarding it is mathematically lossless!
3. **Q: How does the Two-Pointer Combine work without missing any valid pair?**
   - *Answer:* Both halves are strictly ascending in `seats` (and deduplicated to max priority per seat total). As pointer `i` increases `left[i].seats`, the maximum fitting `right[j-1].seats` can only decrease, so `j` only ever moves backward once — scanning all optimal pairs in $O(|L| + |R|)$ linear time.
4. **Q: Why did DnC auxiliary memory stay flat at `18,036` bytes for $n = 20, 24,$ and $28$ when $C = 500$?**
   - *Answer:* Because dominance pruning caps each half to at most `min(2^(m/2), room_capacity + 1)`. For `C = 500`, each half has at most `501` entries (`3 * 501 * 12 bytes = 18,036 bytes`), preventing exponential memory blowup!
5. **Q: What happens if a timeslot has MORE than 32 eligible sections?**
   - *Answer:* We cap `m` at `MAX_ROOM_SECTIONS (32)` so each half fits in a 16-bit mask (`2^16 = 65,536` max states). Before capping, we sort candidates descending by `(seat_count, priority_score)` using in-place Heap Sort so DnC optimizes over the 32 most impactful sections.
6. **Q: How do you reconstruct which sections were selected by DnC?**
   - *Answer:* Each `SubsetState` stores a 32-bit `mask` where bit `p` is `1` if item `p` was included. Once the winning `(best_lmask, best_rmask)` pair is found, a simple 32-iteration loop copies the selected `ExamSection` records into `RoomPlan`.
7. **Q: Why use Meet-in-the-Middle instead of standard $O(n \cdot C)$ Dynamic Programming?**
   - *Answer:* Standard DP scales poorly when room capacity $C$ is huge (e.g., 50,000 stadium seats), whereas Meet-in-the-Middle is independent of $C$ ($O(2^{n/2})$). By adding dominance pruning, our solver gets **the best of both worlds**: $O(\min(2^{n/2}, n \cdot C))$!
8. **Q: When would you actually choose Greedy over DnC in production?**
   - *Answer:* Only if a single timeslot had hundreds of candidate classes ($n \gg 32$) AND a huge capacity where approximate packing in microseconds is preferred over capping at 32. For normal university exam pools ($n \le 32$), DnC is both exact and instantaneous (`0.024 ms`).
