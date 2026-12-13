# Handoff: the null page (zero-cost null Str reads) — Windows first, Mac next

State: **work in progress on the Windows machine, not committed.** Read
`AGENTS.md` and `HANDOFF.md` first. This file is only about the null page.

## The goal

`mystr::Str` must be safe on a default/null `Str` **and** read its length with
zero overhead — the same one load `std::string_view::size()` compiles to.

The previous state (committed, green) was:

```cpp
uint32_t size() const { return s != NULL ? mystr_len(s) : 0u; }
```

Safe, but the compare costs the whole row: `len [Str]` measured 0.51x on
clang-cl against `std::string_view::size()` (0.6 ns vs 0.3 ns).

## Result of the first attempt (read this before trying again)

The measured blocker: **Windows will not reserve below `0x10000`.** A probe
that tried `VirtualAlloc` at `0x1000`, `0x2000`, `0x10000`, `0x20000` returned
NULL, NULL, `0x10000`, `0x20000`. Everything under 64 KB is the process's
reserved gap, so `0x10000` is the smallest slot available.

With the slot at `0x10000`, a null read needs a **64 KB displacement**, and
that puts a 64 KB pad in front of every string. The first string then costs
65552 bytes: a `mymem_arena_create(1<<16)` failed with

    cannot push 1 element of 65552 bytes: ... only 65536 bytes are available

and `mystr_test`'s very first `mystr_new` returned NULL. A per-string 64 KB
pad is not viable regardless of the arena size.

So the displacement design needs one of these, not the pad:

1. **Bias the stored pointer instead of the address.** Make `Str` hold
   `s + K` and subtract `K` before any real use; a null `Str` then holds
   `K`. Then `mystr_len` is still one load and no branch, the arena is
   unchanged, and `K` can be small. `operator const MyStr*` and every
   `mystr_*` call must subtract `K`, which is the real cost: the class
   becomes the only place with the bias, and C callers see plain strings.
   `Str` must also reject `MyStr*` values that would bias to 0.
2. **Use the template's spare fields.** `MyStr` has `hash` and `arena` after
   `len`; a *null* `MyStr` could be a static all-zero 12-byte header reached
   through `NULL + 0` if address 0 were ever available. It is not on
   Windows or POSIX (both reserve the first page), so this needs the biased
   pointer of option 1 anyway.

Option 1 is what Chromium's `CheckedPtr` and ASan's shadow base do. Until it
is designed and measured, **keep the committed compare** (`s != NULL ?
mystr_len(s) : 0u`), which is correct, tested (580 checks) and costs one
compare.

## The design as first attempted (kept for the record)

Reach a string's head through an address, never a branch:

```c
#define MYSTR_READ_OFFSET ((uintptr_t)0x10000u)
#define MYSTR_READ(s)     ((const void*)((const char*)(s) + MYSTR_READ_OFFSET))
#define MYSTR_NULL_BASE   /* MYMEM_NULL_SLOT - MYSTR_READ_OFFSET */
#define mystr_len(s)      (MYSTR_HEAD(mystr_read_(s))->len)
```

- Every string is pushed with `MYSTR_READ_OFFSET` bytes of pad in front; the
  header sits at `base + used + MYSTR_READ_OFFSET`, so the read is one load
  with a displacement.
- `NULL + MYSTR_READ_OFFSET` is `0x10000`. Windows keeps the first 64 KB of a
  process unmapped, so an arena reserve **may** start at `0x10000`; the empty
  string's header goes there, and `mystr_len(NULL)` answers 0 for free.
- Forming `NULL + 0x10000` is defined (a constant plus a constant); the loads
  happen at `0x10000`, not at `NULL`.
- Where the slot is not available, `mystr_read_` falls back to one compare
  (`s != NULL ? s : MYSTR_NULL_BASE`), so it is always correct.

`mystr_read_` is a run-time check of `mymem_null_slot_base() ==
MYMEM_NULL_SLOT`, not a compile-time constant: with LTO the compare folds
away once the slot is known to be won.

## What is done (Windows, uncommitted)

- `mymem.h`: `MYMEM_NULL_SLOT` (0x10000) and `size_t mymem_null_slot_base()`.
- `src/win32/myarena.c`: the first arena reserves at `MYMEM_NULL_SLOT`
  (`VirtualAlloc(0x10000, ...)`), falling back to `NULL` (anywhere) if refused.
- `src/common/myarena_common.c`: records `null_slot_base_`.
- `mystr.h`: `MYSTR_READ_OFFSET`, `MYSTR_READ`, `MYSTR_NULL_BASE`,
  `mystr_read_`, and `mystr_len`/`mystr_cstr` using them.
- `mystr.c`: the pad in `new_exact` (inline short path), `new_exact_other`
  (slow path **and** its fast path), `alloc`, the `mystr_fmt` trim, and
  `mystr_next`'s stride (`MYSTR_MAX_LEN` reduced by the offset).

## What is open (Windows)

1. **Strings come back NULL** (`mystr_test` line 78 `s.valid()` fails, and a
   probe shows `mystr_new(a,"abc") == NULL` with `used == 0`). The push is
   producing NULL, not a bad length — find the failing `mymem_arena_push`
   call (print `mymem_last_error()`), likely a size/limit arithmetic mistake
   in one of the padded sums (`need` must be `offset + sizeof(MyStr) + len + 1`
   rounded up to 4).
2. Once green: add a test asserting `mymem_null_slot_base() ==
   MYMEM_NULL_SLOT` and `mystr_len(NULL) == 0`, so a fallback can never be
   measured as the fast path.
3. Then `len [Str]` should be ~1.00x on MSVC and clang-cl. Re-run the
   five-run sets (`str_page.py` / `run5.py`) and the pages.
4. `mymem.h`'s sizing doc still says `MYMEM_MAX_SIZE` is the whole `uint32_t`;
   with the offset the usable size is reduced by `MYSTR_READ_OFFSET` (see
   `MYSTR_MAX_LEN`).

## Mac (POSIX) work

`src/posix/myarena.c` still reserves wherever `mmap` likes, so the fast path
is **off** on Mac/Linux and everything falls back to the one compare (correct,
not zero-cost). To get it:

1. Reserve the first arena at `MYMEM_NULL_SLOT` with
   `mmap((void*)0x10000, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS |
   MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0)` on Linux (4.17+), and on
   macOS `mmap` with `MAP_FIXED` at a *non-NULL* address only after a probe
   (`mach_vm_allocate` with `VM_FLAGS_FIXED`, or `mmap(MAP_FIXED)` when the
   address is free). Do not use `MAP_FIXED` blindly: it clobbers whatever is
   there.
2. macOS specifics: the minimum `mmap` address is higher than Linux's
   `vm.mmap_min_addr`; `0x10000` may be refused. The safe target is
   **`0x100000000` (4 GB)** on macOS — but that constant must match
   `MYSTR_READ_OFFSET`, so make `MYMEM_NULL_SLOT` a build-time setting or
   derive both from one macro. The fallback keeps it correct either way.
3. Linux: `vm.mmap_min_addr` is usually 65536, so `0x10000` is exactly
   allowed. Check `/proc/sys/vm/mmap_min_addr` in the test and skip the slot
   assertion when it is higher.
4. Add the same slot test to `tests/`; it must report the fallback rather
   than fail when the OS refuses.

## Build and test on the Mac

- clang, `cmake -S . -B build/debug -G Ninja`, then
  `ctest` (17 tests + `test_cpp_mystr` + `--checks`).
- clang-tidy and the `format` ctests run on macOS: run
  `clang-format -i` and `tools/blank_line_after_brace.py` on every file
  touched here (`mystr.h`, `mystr.c`, `mymem.h`, `myarena*.c`).
- Sanitizers: ASan will notice the padded pushes; `ASAN_UNPOISON_MEMORY_REGION`
  is already called with the un-offset ranges, check it still covers the pad.

## Gotchas learned on Windows

- `MYMEM_NULL_SLOT` must live in the **public** `mymem.h`: `mystr.h` only
  includes that, and an undefined macro silently truncates a parenthesised
  expression at the next line break (`(a -` then `b)`), which shows up as an
  unrelated `syntax error: '<parameter-list>'`.
- A line ending inside a macro's parentheses is the same trap; end paren-
  balanced macros with a backslash continuation.
- Copy files into the build clone with a byte-exact write; `Set-Content`
  rewrites line endings and once silently left a `mymem.h` with 144 changed
  lines.
- Killing a running `mystr_bench_test.exe` to rebuild leaves
  `LNK1104`; stop it first (`Stop-Process -Id`).
