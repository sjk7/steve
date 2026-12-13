# Statics and thread_local plan

Question: does anything return a pointer to static storage, and should any
static be thread_local? Rule from AGENTS.md: no locks, no thread library;
global state is one atomic, or per thread, or ordered by thread.

Survey of every non-const `static` object in `src/`, `mystr/src/`, `include/`
(function-local and file-scope). Tick items as done AND built on MSVC and
clang-cl (0 warnings); guard anything platform-specific so Mac/Linux builds
are untouched.

## What exists today

| Object | Where | Storage | Verdict |
|---|---|---|---|
| `last_error_message[512]` | myarena_common.c:114 | thread_local | right; `mymem_last_error()` returns a pointer to it |
| `next_thread_number` | myarena_common.c:200 | global, atomic add | right: the one shared word, one atomic, no lock |
| `base`, `count`, `claimed` in `new_arena_id` | myarena_common.c:217 | thread_local | right |
| `scratch[2]` | myarena_scratch.c:10 | thread_local | right, but leaks at thread exit (A2) |
| `intern_pages` | mystr.c:1055 | thread_local, malloc'd pages | right, but leaks at thread exit (A3) |
| `static const` tables (`two_digits`, `pow10`, `what[]`, `hash_k*`) | mystr.c | read-only | no TLS needed: const data is safe to share |
| `static int failures` | examples | global | single-threaded programs; fine |

Functions that return a pointer into static or thread-local storage:
only `mymem_last_error()`. Everything else returns arena memory or the
caller's pointer. `strerror()` (used inside `fail`) returns a libc static
buffer, which is the one real problem found (A1).

## A. Fix

- [ ] A1. `strerror(err)` in `fail()` (myarena_common.c:135). POSIX does not
  require `strerror` to be thread-safe: it may return a shared buffer that a
  second thread overwrites while the first is copying it into
  `last_error_message`. (UCRT's is per-thread, glibc's mostly is; macOS and
  the BSDs have varied.) Use `strerror_s` on MSVC and `strerror_r` elsewhere,
  into a local buffer, behind `#ifdef`. Beware the two `strerror_r` flavours
  (GNU returns `char*`, XSI returns `int`): pick by `_GNU_SOURCE` /
  `__GLIBC__`, or use a small helper with the difference in one place.
  Mac/Linux code paths must be checked by the user: not built here.
- [ ] A2. Scratch arenas leak at thread exit. Each thread that calls
  `mymem_scratch_begin` reserves two 64 MiB arenas (address space, not
  memory) and keeps them until it calls `mymem_scratch_release()`. A thread
  pool that creates and ends threads without calling it leaks 128 MiB of
  address space per thread: on 32-bit, or with thousands of threads, that runs
  out. There is no portable thread-exit hook without pthread keys (forbidden)
  or Windows FLS. Options:
  1. Say it loudly in `mymem.h` (done in part at line 187) and add a
     one-line "call this before a thread ends" to the scratch example.
  2. Windows only: register a fixed FLS callback (an OS API, allowed) that
     calls the release; guard with `#ifdef _WIN32`.
  3. In the C++ binding, an RAII `ScratchGuard` whose destructor releases.
  Start with 1 and 3; 2 only if the Windows leak matters in practice.
- [ ] A3. `intern_pages` is malloc'd per thread and never freed (about 270
  bytes per 32 arenas the thread interned in). Same lifetime problem as A2.
  Options: free it in `mymem_scratch_release()` (one call to remember, not
  two), or remove the list. The list exists so a loaded copy of an arena finds
  the index state it saved; the arena itself already carries `intern_offset`,
  so a design that stores the state's offset somewhere a load restores (a
  fixed header slot) would need no per-thread list at all. Larger change:
  decide after measuring how often loaded arenas are interned in.
- [ ] A4. Make `mymem_scratch_release()` release everything per-thread that
  the libraries keep (scratch arenas, intern pages), and document it as the
  one call before a thread ends.

## B. Document (permanent, in the headers)

- [ ] B1. State the threading model once at the top of `mymem.h`: an arena,
  and every string, view and builder made in it, belongs to one thread at a
  time; nothing is locked. Two threads may use two arenas freely; sharing one
  arena needs the caller's ordering (a hand-off, not concurrent use). Today
  the header only says each thread has its own error message.
- [ ] B2. `mymem_last_error()`: the pointer is to this thread's buffer. It is
  valid until this thread's next failure, and not after this thread exits.
  Do not hand the pointer to another thread: copy the text (already said in
  part). Add the thread-exit sentence.
- [ ] B3. Arena ids: unique per process until one thread makes 65535 arenas or
  a 65536th thread is created (already in the source comment, not the header).

## C. Check, no change expected

- [ ] C1. `next_thread_number` is a plain `uint32_t` touched only through
  `_InterlockedIncrement` (MSVC) or `__atomic_fetch_add` (others), relaxed.
  Correct for a counter nothing else orders against. Grep once more that no
  other read or write of it exists (the current grep shows only those two).
- [ ] C2. Locale: `mystr_to_double` and `mystr_from_float` follow the
  process-wide `setlocale`, global mutable state that is not thread-safe
  against a concurrent `setlocale`. Documented in `mystr.h` as "C locale
  unless the program calls setlocale". Leave, but add "do not call setlocale
  while other threads parse or format doubles".
- [ ] C3. `errno` is already per-thread in every supported libc.

## Not doing

- No mutex, no `pthread_key`, no `call_once`, no C11 `<threads.h>`: forbidden
  by AGENTS.md, and nothing here needs one.
- Not making the `static const` tables thread_local: read-only data is shared
  safely, and per-thread copies would only cost memory and TLS lookups.
- Not making `next_thread_number` thread_local: it is the one value that must
  be shared so two threads get different numbers.

## Verification

1. Build MSVC and clang-cl, 0 warnings, `--checks` clean; ctest is not run.
2. A custom two-thread test (Win32 `CreateThread` in the test, not in the
   library): each thread fails an allocation and reads its own message; one
   thread's failure never shows in the other's `mymem_last_error()`.
3. A1 on Mac/Linux is the user's to build and test.
