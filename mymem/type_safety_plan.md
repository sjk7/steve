# Type-safety plan: one-member structs, and the pit of success

Goal: a call that compiles should be a call that is right. Where two
arguments, two results or two return values share one C type and can be
swapped or confused with no diagnostic, give each its own type. Rules that
survive go into `mymem.h` / `mystr.h` permanently; this file is the work list.
Tick items as they are done AND built (both MSVC and clang-cl clean).

Done already: `MyOffset` (every arena position). `MyStrHead`, `MyStrView`,
`MyArenaTemp` are existing struct types.

## What qualifies

A one-member (or small) struct is worth it when ALL of these hold:
1. Two or more values of the same C type meet in one call, or a result can be
   mistaken for another kind of result, and a swap or mix-up compiles silently.
2. The wrong call is plausible (adjacent parameters, same unit, same range).
3. The cost is nil: 4- or 8-byte struct, passed and returned in a register on
   x64 (Windows and System V). Check the assembly before and after (done once
   for `MyOffset`: identical on MSVC and clang). Structs over 8 bytes need a
   measurement: on Win64 they go by hidden pointer.
4. The call sites do not become noisy. Literals are the usual victim (a
   `const char*` wrapper would need `MYSTR_LIT("x")` everywhere): reject those.

Not hot-path rule: the type may appear in the public signature, but code in
`mystr.c` that is timed keeps plain integers inside (convert at the edge).

## Status for whoever continues (update as you go)

- Item 1 (`MyPos`) DONE: ten search functions return `MyPos`; `mystr_pos_found`,
  `mystr_pos`, `mystr_pos_none` in `mystr.h`. Public functions are thin
  MYSTR_HOT wrappers over static `pos_*` raw functions in `mystr.c`. Every
  caller got `.v` (same behaviour as before); the old `== MYSTR_NPOS`
  comparisons still work on `.v`. Built clean on MSVC and clang-cl,
  `--checks` pass, A/B of the find rows: no regression beyond noise.
  Not built on Mac/Linux.
- Items 1 to 7 DONE (item 6 `MyInterned` last: `mystr_intern*` return
  `MyInterned`, `mystr_interned_eq` is the pointer compare; built clean on
  MSVC and clang-cl, `--checks` and the test binary pass, A/B of the intern
  rows shows no change; the clang-cl split_strs intern swing is run order,
  not code, and reverses when old and new swap places).
- Tools: `C:\Program Files\LLVM\bin\clang-format.exe` (not on PATH);
  build with `.claude/skills/benchmark-toolchains/scripts/windows/build_*.bat`
  in the `C:\code\steve` clone (copy changed files from `e:\code\steve`);
  A/B with `scripts/ab_rows.py` using absolute Windows paths; do not run ctest.

## Candidates, best first

### 1. Search results: `MyPos` (position or "not found")
- [x] DONE (commit after 0f2e2d7; see log). `mystr_find`, `_find_from`, `_rfind`, `_find_char`, `_rfind_char`,
  `_find_any`, `_find_not_any`, `_rfind_any`, `_rfind_not_any`,
  `_find_nocase`, and `mystr_split_next`'s position.
- Problem: they return `uint32_t` with `MYSTR_NPOS`, the same type as the
  `uint32_t` 0/1 predicates (`mystr_contains`, `mystr_starts_with`). So
  `if (mystr_find(s, "x"))` compiles, and is wrong in both directions:
  true when not found (NPOS is non-zero), false when found at 0.
- Fix: `typedef struct MyPos { uint32_t v; } MyPos;`, `mystr_pos_found(p)`
  (uint32_t 0/1, like the predicates), `mystr_pos_none()`. `if (pos)` no
  longer compiles.
- Cost: a search returns in a register either way. Callers that use the value
  write `.v`. Check: asm of one search, and the `find` rows A/B (`--only`).
- Replaces `MYSTR_NPOS` as a result; keep `MYSTR_NPOS` only for the "to the
  end" length argument of `mystr_sub` (see 2).

### 2. `mystr_sub(s, start, len)`, `mystr_substr`, `mystr_find_from`
- [x] DONE: `start`/`from` are `MyPos`, `len` stays `uint32_t`; `MYSTR_TO_END` added (same value as MYSTR_NPOS) and used for the "to the end" length. A/B of find_from rows: no change. `start` and `len` are adjacent `uint32_t`: `mystr_sub(s, 3, 10)` vs
  `mystr_sub(s, 10, 3)` is silent. Same for `mystr_find_from(s, from, needle)`
  taking a bare position.
- Fix: `start` is a `MyPos` (from 1); `len` stays `uint32_t`, so the two differ
  and a swap fails to compile. "To the end" gets its own constant of the
  length type (`MYSTR_TO_END`), not `MYSTR_NPOS`, which is now a position.
- Cost: none expected (two registers either way). Check asm.

### 3. Arena marks: `MyMark`
- [x] DONE: `MyMark`, `mymem_mark(v)`, `mymem_arena_mark(arena)`; `mymem_arena_pop_to` takes a `MyMark`. The bounds test skips pop_to cases above 32 bits (the type cannot hold them). `mymem_arena_pop(arena, size)` and `mymem_arena_pop_to(arena, mark)` both
  take `size_t`: popping "to 100 bytes" and "100 bytes" differ by one word and
  the compiler cannot tell.
- Fix: `MyMark { uint32_t v; }` from `mymem_arena_mark(arena)` (and the used
  count where a caller already holds one); `pop_to` takes a `MyMark`. The
  `get_used` calls in tests that act as marks become `mymem_arena_mark`.
- `MyArenaTemp` already covers the scoped form; this covers the manual one.

### 4. `mymem_arena_push(arena, size, count, align)`
- [ ] Three adjacent `size_t` (and `mymem_arena_push_zero`, `_push_copy`):
  any permutation compiles. The `MYMEM_PUSH_ARRAY(arena, T, n)` macros are the
  pit of success; the raw call is the pit.
- Options, to be measured, not assumed:
  a. Leave the functions, make the macros the documented front door, and say
     so in the header (zero cost, weakest guarantee).
  b. Distinct one-member types for `count` and `align` (`MyCount`, `MyAlign`),
     `size` stays `size_t`: three different types, swaps stop compiling.
     Register-passed, so free; call sites in `mystr.c` convert at the edge.
  c. A `MyLayout {size, count, align}` struct: 24 bytes, by pointer on Win64
     and in memory on System V. Probably a real cost on `mystr.c`'s fast
     path. Reject unless measured free.
- (a) DONE: `mymem_arena_push` carries a header warning pointing at the macros. (b) DONE: `MyCount`/`MyAlign` (hold a size_t) for push, push_zero, push_copy; `mymem_count()`, `mymem_align()`; the C++ wrapper updated. A/B of the `new` row on MSVC: no change.

### 5. Multi-output calls
- [x] DONE (split_next): `MySplit` iterator (`mystr_split_begin()`), `MyPos* start`; A/B of split_next rows shows no regression. `mystr_split_next(s, sep, &pos, &start, &len)`: three `uint32_t*` in a
  row; swap compiles and corrupts the loop. Fix: an iterator struct
  `MySplitIter` (holds `pos`) and one `MyStrView*` out: `mystr_split_next(s,
  sep, &it, &piece)`. Also removes the "set *pos to 0 before the first call"
  rule (`mystr_split_begin`).
- [x] DONE: `MyCut {before, after}`; `mystr_cut(s, sep, &cut)`, `mystr_rcut` likewise; A/B of the cut/rcut rows on both compilers shows no change. `mystr_cut(s, sep, &before, &after)` / `mystr_rcut`: two `MyStrView*`;
  swapping them silently inverts the result. Fix: one `MyCut { before, after }`
  out struct (16 + 16 bytes, written through a pointer, not returned).
- [ ] `mystr_to_i64(s, &out)` and friends: `int64_t*` vs `uint64_t*` vs
  `double*` already differ; no change.

### 6. Interned strings: `MyInterned`
- [x] DONE: `MyInterned { const MyStr* s; }` from `mystr_intern`,
  `_n`, `_exact`, `_slice`; `mystr_interned_eq(a, b)` is the pointer compare;
  tests, examples and bench use `.s`. A/B of the intern rows: no change.
  Interning exists so that `a == b` (pointer equality) means equal text,
  but a `MyStr*` from `mystr_new` and one from `mystr_intern` have the same
  type, so `==` on two non-interned strings compiles and is wrong.
- Fix: `mystr_intern*` return `MyInterned { const MyStr* s; }` (8 bytes,
  register); `mystr_interned_eq(a, b)` is the pointer compare; `.s` gives the
  string for everything else. A plain `MyStr*` can no longer be compared as if
  it were interned.
- Larger API change than 1 to 5: do it after them, with its own asm check.

### 7. mymem slices
- [x] DONE: `mymem_slice_sub` takes `MyOffset start` (documented as also a position within a slice). `mymem_slice_sub(arena, slice, start, len)`: two adjacent `size_t`. Use
  `MyOffset` for `start`, as `mymem_slice_at` does now.

## Considered and rejected

- **`const char*` needle / sep / set / from / to**: `replace_all(s, from, to)`
  and `find`, `find_any`, `cut` all take C strings. A wrapper type would need a
  macro around every literal and gives a worse call site than the bug it
  prevents. Names and the header comments carry this one.
- **Lengths and counts (`uint32_t`)**: `mystr_len` is used in arithmetic at
  almost every call site; a wrapper would add `.v` everywhere for a mix-up
  that is rare (a length is rarely passed where a count is wanted).
- **`width`, `times`, `fill`**: one number per call, or different types
  (`char fill`). Nothing to swap.
- **Predicates as `uint32_t` 0/1**: already a stated rule (never `bool`, so a
  stored truth value is a full word). Item 1 is what makes them distinguishable
  from positions.
- **`int` vs `uint32_t` success flags**: mymem returns `int`, mystr returns
  `uint32_t` for the same meaning. Worth unifying, but a plain-type change,
  not a struct. Separate item if wanted.

## For each item, before ticking

1. Assembly of one representative function, plain vs wrapped, on MSVC and
   clang-cl: identical, or the difference measured.
2. Both toolchains build with 0 warnings; `--checks` passes.
3. A/B of the affected bench rows with `ab_rows.py` (no full runs).
4. Every caller updated (library, tests, examples, bench, docs): grep for the
   old name and the old constant.
5. clang-format (`C:\Program Files\LLVM\bin\clang-format.exe`) and
   `tools/blank_line_after_brace.py` on each changed file.
6. A line in the header where the type is declared saying what it prevents.
7. Commit and push to `main`.

## Standing instructions for this work

- Do not run ctest; no full benchmark runs. `--checks` and custom tests are
  fine.
- Guard anything platform-specific so Mac and Linux builds are untouched.
