# Handoff

State at commit after the `MyInterned` commit (search `git log` for
"MyInterned"). Read `AGENTS.md` first (repo rules), then this file.

## Standing instructions from the user
- Do NOT run ctest. No full benchmark runs. `--checks` and small custom tests
  are fine; A/B only the rows you touched (`ab_rows.py`).
- Never ignore a compiler warning. Build MSVC and clang-cl clean (0 warnings),
  then `--checks` (prints nothing, exit 0), then commit and push to `main`.
- Guard anything platform-specific; Mac/Linux builds were never built or
  tested this session (the user must).
- Commit trailer: `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.
- Keep replies short. Mark plan items done as you go.

## How to build and check (Windows, this machine)
- Source of truth: `e:\code\steve`. Build clone: `C:\code\steve`. Copy the
  changed files over, then build in the clone.
- `mymem/.claude/skills/benchmark-toolchains/scripts/windows/build_msvc.bat C:\code\steve\mymem`
  and `build_clang_cl.bat` (same argument). Keep LLVM off PATH for MSVC.
- Run `build/win-release/bindings/cpp/mystr_bench_test.exe --checks` (MSVC) and
  `build/win-clang-release/bindings/cpp/...` (clang-cl).
- A/B one row against an older binary: `python scripts/ab_rows.py <old.exe>
  <new.exe> "row text" 5` with absolute Windows paths. Save the old exe first.
- Format changed files: `C:\Program Files\LLVM\bin\clang-format.exe -i FILE`
  (not on PATH), then `python mymem/tools/blank_line_after_brace.py FILE`.
- Some files are CRLF: when editing with scripts, handle `\r\n`.

## Done this session (all pushed)
- `mystr_cmp`, `mystr_sort`, `mystr_cmp_qsort` are alphabetical; length-first is
  `mystr_cmp_len`. `mystr_cmp_lex` removed.
- `mystr_len` / `mystr_cstr` assert non-NULL when NDEBUG is not defined
  (release stays one load; a release check was measured to double an 8-byte
  len read).
- View-reading functions take `const MyStrView*` (no `MySlice` casts).
- Header rules block at the top of `mystr.h`.
- 64-byte `len` bench row fixed (it was a cache-footprint artifact, not the
  library): now cycles 256 strings.
- One-member / small structs: `MyOffset`, `MyPos`, `MyMark`, `MyCount`,
  `MyAlign`, `MySplit`, `MyCut`, `MyInterned`; the rules block at the top of
  `mymem.h` and `mystr.h` says which type a call takes and why. The work list
  itself (`type_safety_plan.md`) was deleted once all seven items were done.
- `type_safety_plan.md` item 6, `MyInterned`: done. `mystr_intern`, `_n`,
  `_exact`, `_slice` and `mystr_split_strs` unchanged in signature except the
  intern functions now return `MyInterned`; `mystr_interned_eq(a, b)` is the
  pointer compare; `.s` is the `MyStr*`. MSVC and clang-cl clean, `--checks`
  and `mymem_test` pass (17/17), A/B of the intern rows shows no change.
  `mystr_split_strs` still returns `MyStr**` (an array cannot hold the
  wrapper); interning there just makes equal pointers equal.

## Open work
1. `thread_local_plan.md`, none done yet. Cheapest first:
   - A1 `strerror` in `fail()` (myarena_common.c) is not thread-safe: use
     `strerror_s` on MSVC and `strerror_r` elsewhere (two POSIX flavours),
     behind `#ifdef`. Mac/Linux code cannot be built here.
   - B1 to B3: state the threading model in `mymem.h`.
   - A2 to A4: scratch arenas and the intern page list leak at thread exit.
3. Perf pages in `mymem/perf/` are stale: they predate the alphabetical sort
   (the sort rows will move) and the `len` row change. Regenerate with
   `scripts/run5.py` only when the user asks for a full run.
4. Not built or tested on Mac/Linux: everything above, plus the earlier
   `_MSC_VER`-guarded changes in `mystr.c`.
5. The intern table's internal `uint32_t` offsets (slot 0 means empty) are
   deliberately not `MyOffset`; leave unless asked.

## Gotchas
- `ab_rows.py` needs absolute paths; relative ones fail.
- Do not build or run anything else during a timed run.
- `perf/*.md` open as rendered preview in the editor (workspace setting).
