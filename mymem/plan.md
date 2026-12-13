# API ease-of-use plan

Goal: easy to use, hard to use wrong. Rules that matter go in the headers
permanently, not only here. Check items off as they are done and built.

## A. Sorting and comparing
- [x] A1. `mystr_cmp`, `mystr_cmp_qsort`, `mystr_sort` order alphabetically
      (byte order, a prefix first), as strcmp / std::string::compare do.
- [x] A2. The old length-first compare stays, renamed `mystr_cmp_len`
      (groups by length; fast). `mystr_cmp_lex` is removed (it is `mystr_cmp`).
- [x] A3. Callers, tests, examples, bench and docs updated; sort bench still
      compares like with like.

## B. mystr_len / mystr_cstr safety
- [x] B1. Assert non-NULL in `mystr_len` and `mystr_cstr` when NDEBUG is not
      defined (debug and test builds). Release (NDEBUG) stays one load.
- [ ] B2. Measure whether a release check would cost anything; decide on data.
- [x] B3. Header states: not NULL-safe, unlike the searches.

## C. Views and slices
- [x] C1. Static assert that MyStrView and MySlice agree in layout.
- [x] C2. Fewer casts for the caller: look at how often `(const MySlice*)` is
      needed and remove it where it can be done without cost.
- [x] C3. Fix stale comments: `mystr_sub`, `mystr_trim*`, the "Pieces" block
      and the `mystr_sub` example still describe arena-allocated MySlice.

## D. Header rules, permanent
- [x] D1. "Using this library correctly" block at the top of mystr.h: view
      lifetime, NULL handling, ordering, 4 GB length limit, `*_exact`.

## E. len question
- [ ] E1. clang-cl 64-byte `len` row is 0.80x (0.8 vs 0.6 ns): one load each
      side. Find out whether it is the library or the harness; fix or explain.

## F. Finish
- [x] F1. Clean build (0 warnings) on MSVC and clang-cl; `--checks` passes. (done for this step)
- [x] F2. Custom tests for the new order and the assert; ctest NOT run
      (standing instruction) unless lifted.
- [x] F3. Commit and push to main after each compiling step.
