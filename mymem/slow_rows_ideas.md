# Ideas for the four slow 8-byte rows

Written while the user's two 5-run passes were running, so nothing here is
built, run or tested. It is a reading of `mystr/src/mystr.c` and the rows in
`bindings/cpp/perf/mystr_bench_test.cpp` as they were in the working tree.
Rows: `ends_with` (hit/miss) 0.92x, `replace_first` 0.91x, `ends_with_nocase`
about 0.95x, `starts_with_nocase` about 0.95x, all at 8 bytes.

How to test each idea (when the machine is free): build both trees, `--checks`,
then `ab_rows.py old.exe new.exe "row text" 5` for just that row. Look at the
asm of the one function first: `clang -O2 -S -masm=intel` and `cl /O2 /FAs`.

## 1. ends_with, 8 B: the fast path never runs for 8-byte strings

The row calls `mystr_ends_with_len(s, "xx", 2)` (C++20), so `strlen` is not the
cost. The fast path in `mystr_ends_with_len` is guarded by
`n <= 8 && len - n >= 8`: it needs 8 readable bytes from `tail` on. An
8-byte piece has `len - n` of 6 for a 2-byte suffix, so the guard fails and
every call ends in `memcmp(tail, suffix, n)`, an out-of-line call. That is
the "structure" in the user's note. The 64-byte row passes the guard, which is
why only 8 B is slow.

Fix A (best): stop reading from `tail`. Read the word that ENDS at the
string's end: `memcpy(&a, s->bytes + len - 8, 8)` when `len >= 8`, then shift
right by `(8 - n) * 8` so the last n bytes sit in the low bytes (little
endian, as the current shifts already assume). Compare against the suffix
loaded the same way. Condition becomes `len >= 8`, true for every 8 B and 64 B
piece. For `len < 8` keep memcmp.

Fix B: a small-size loader that avoids both the over-read and memcmp for any
`len >= n`: n = 1 byte; 2 u16; 3 u16 + u8; 4 u32; 5 to 7 two overlapping u32;
8 u64. The same loader serves `starts_with`, `eq_cstr` and `ends_with`. When n
is a literal the compiler folds the switch to two loads and a compare.

Fix C (suffix side): the suffix word is `memcpy(&b, suffix, n)` into a zeroed
u64; for a literal that folds to a constant. Check the asm that it does: if
`n` is not constant after inlining, it costs a variable-length copy.

Also check on MSVC: `mystr_ends_with` is in `mystr_hot_functions`, and the
comment at `mystr_starts_with_nocase` says a function whose address is taken
there is not inlined by MSVC. `ends_with_len` is not in the table, so it is
fine; `mystr_ends_with` (no `_len`) is, and loses the `strlen` fold. Apply the
nocase treatment (ordinary function over an always-inline body, out of the
table) to `mystr_ends_with` and `mystr_starts_with` if the C++17 rows matter.

Risk: low. Verify with a randomized compare against `memcmp` for every n in
0..10 and every len in 0..20 (custom test, no ctest).

## 2. replace_first, 8 B: it takes the slowest of the three paths

`replace_first(s, ":", "=")` has `fn == tn == 1`. In `replace_in`:
- `replace_short` is clang-cl only and requires `tn != fn`, so this row
  never uses it.
- `find_in(src, len, 0, from, fn)` is the generic dispatch. `mystr_cut`'s
  comment already records that the dispatch call "was most of the row's time"
  at 8 bytes and bypassed it with `find_byte`. `replace_in` never got that
  fix.
- The equal-length branch then does `new_exact` (alloc + copy of the whole
  string) and overwrites at `at`, plus `small_len` twice and a `while` loop
  built for many matches.

Ideas, cheapest first:
1. In `replace_in`, take `find_byte` directly when `fn == 1` (the same
   `sep[0] != 0 && sep[1] == 0` test `mystr_cut` uses), and skip the
   `small_len(to)` call by reading `to[0]`, `to[1]`.
2. A dedicated `replace_first` single-occurrence path (no `most` loop, no
   counting): find the match first on `src`; on a miss return the copy; on a
   hit allocate `len - fn + tn` exactly, then copy prefix, `to`, suffix with
   `copy_run` (word copies, no memcpy call for n <= 16). For `tn == fn == 1`
   it is alloc + copy + one byte store.
3. Make the byte-at-a-time `replace_short` (today clang-cl only, and noted as
   a regression risk inlined: "moved into its own function") usable for
   `most == 1` and `tn == fn` as well. Measure on MSVC before enabling.
4. Compare with the floor: `new` at 8 B costs about 4.7 ns, `find` about 3.5,
   and `std` is SSO (no allocation). Anything below about 9 to 10 ns is
   unlikely; 0.91x to parity is worth about 1.5 ns.

Risk: medium (touches `replace_in`; the code is shared with `replace_all`).
Verify with the 400,000-case randomized compare against a naive reference
(the one used for `replace_short`), plus the replace rows A/B.

## 3. ends_with_nocase and starts_with_nocase, 8 B

MSVC has a tuned path (`equal_nocase_msvc`: `or 0x20`, the constant `q` folded
at compile time) and sits at 0.95 to 0.96x; clang-cl uses `equal_nocase`.
They share the same structure as idea 1: a library call that does `strlen`
on the literal, then a loop.
1. Give both a `_len` form like `mystr_ends_with_len`, taking the length, and
   point the benchmark row and C++ `Str` wrapper at it (std folds `size()`
   of a literal too). `[Str]::starts_with_nocase(const char (&lit)[N])` can
   pass `N - 1` with no C change at all.
2. Use the `equal_nocase_msvc` shape on all compilers for `n <= 8` (the
   comment says gcc/clang already unroll the byte loop: confirm on clang-cl
   with the asm, not by assumption, since this row is losing there).
3. For `ends_with_nocase` apply idea 1's word read ending at the string's
   end, so the 8-byte case is two folded word compares, not a byte loop.
4. The fold: `fold_word` costs about 6 ops; for an n <= 8 compare against a
   constant, fold only the string side and compare to the pre-folded
   constant (the compiler does that if `prefix` is a literal after inlining).

Risk: low; `--checks` already compares nocase against std. Add a custom
test over every n 0..10, random case-flipped strings, to catch the masks.

## Order

1 (ends_with word read) then 3 (reuses the same loader), then 2. After each:
both builds clean, `--checks`, A/B only that row, push. Re-read the user's new
tables first: the slow-row list may have moved.
