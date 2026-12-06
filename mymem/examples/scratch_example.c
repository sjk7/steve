/* scratch_example.c - A tour of mymem's scratch arenas.
 *
 * Scratch arenas are for memory you need only for a while: inside one
 * function, or one pass of a loop. You never free it piece by piece:
 * mymem_scratch_end throws away everything pushed since the matching
 * mymem_scratch_begin, in one go.
 *
 * Every thread has two scratch arenas, created the first time they are
 * needed. This program prints which arena each step uses ("scratch A",
 * "scratch B" or "your arena") and how many bytes it holds, so you can
 * watch them fill and empty.
 *
 * (Real code should check that s.arena is not NULL, which happens only if
 * memory runs out. The examples skip that to stay short.)
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

/* --- Printing helpers --------------------------------------------------- */

static const MyArena* scratch_seen[2]; /* scratch arenas, in order seen */
static const MyArena* your_arena;      /* the arena main() creates */

static const char* name_of(const MyArena* arena) {
    int i;
    if (arena == your_arena) {
        return "your arena";
    }
    for (i = 0; i < 2; ++i) {
        if (scratch_seen[i] == NULL) {
            scratch_seen[i] = arena;
        }
        if (scratch_seen[i] == arena) {
            return i == 0 ? "scratch A" : "scratch B";
        }
    }
    return "?";
}

static void show(const char* what, const MyArena* arena) {
    printf("    %-34s %-10s %4lu bytes used\n",
           what,
           name_of(arena),
           (unsigned long)mymem_arena_get_used(arena));
}

/* --- 1. Temporary memory inside one function ------------------------------
 *
 * count_words needs a copy of the sentence to cut up, but only until it
 * returns. No malloc, no free: scratch_end gives it all back. */
static int count_words(const char* sentence) {
    MyArenaTemp s = mymem_scratch_begin(NULL, 0);
    char* copy = mymem_arena_push_str(s.arena, sentence);
    char* word;
    int words = 0;

    show("count_words: copy made", s.arena);
    for (word = strtok(copy, " "); word != NULL; word = strtok(NULL, " ")) {
        ++words;
    }
    mymem_scratch_end(s); /* the copy is gone */
    show("count_words: after scratch_end", s.arena);
    return words;
}

/* --- 2. A loop that does not pile up ---------------------------------------
 *
 * Each pass builds a line in scratch. Ending the scope at the end of each
 * pass hands the memory back, so a thousand passes use no more memory
 * than one: watch "bytes used" stay the same. */
static void print_report(void) {
    int i;
    for (i = 1; i <= 3; ++i) {
        MyArenaTemp s = mymem_scratch_begin(NULL, 0);
        char* line =
            mymem_arena_push_fmt(s.arena, "item %d: %d units", i, i * 10);
        printf("    %s\n", line);
        show("print_report: this pass", s.arena);
        mymem_scratch_end(s);
    }
}

/* --- 3. Returning a result --------------------------------------------------
 *
 * The result goes in an arena the caller passes in (`out`); the pieces
 * used to build it go in scratch. Passing &out as a conflict means: "don't
 * give me `out` as my scratch arena". That matters when `out` is itself a
 * scratch arena (example 4): scratch_end would otherwise free the result
 * too (example 5). */
static char* make_path(MyArena* out, const char* dir, const char* name) {
    MyArenaTemp s = mymem_scratch_begin(&out, 1);
    char* file = mymem_arena_push_fmt(s.arena, "%s.bin", name); /* temp */
    char* path = mymem_arena_push_fmt(out, "%s/%s", dir, file);  /* result */

    show("make_path: temporary piece in", s.arena);
    show("make_path: result in", out);
    mymem_scratch_end(s); /* `file` is gone, `path` stays */
    return path;
}

/* --- 4. Results that are themselves temporary -------------------------------
 *
 * save_all wants the paths only for a moment, so it asks make_path to put
 * them in its own scratch arena. make_path names that arena as a conflict,
 * so it gets the other scratch arena for its pieces: that is why there are
 * two per thread. One scratch_end at the end frees every path at once. */
static void save_all(void) {
    MyArenaTemp s = mymem_scratch_begin(NULL, 0);
    int i;

    for (i = 0; i < 2; ++i) {
        char name[] = "item0";
        char* path;
        name[4] = (char)('0' + i); /* "item0", "item1" */
        path = make_path(s.arena, "data", name);
        printf("    would save %s\n", path);
    }
    show("save_all: before scratch_end", s.arena);
    mymem_scratch_end(s);
    show("save_all: after scratch_end", s.arena);
}

/* --- 5. What `conflicts` protects against -----------------------------------
 *
 * This copy of make_path forgets the conflict. Called with a scratch arena
 * as `out`, it is handed that very arena for its pieces, and its
 * scratch_end rolls back past its own result. */
static char* make_path_wrong(MyArena* out, const char* dir, const char* name) {
    MyArenaTemp s = mymem_scratch_begin(NULL, 0); /* BUG: should be &out, 1 */
    char* file = mymem_arena_push_fmt(s.arena, "%s.bin", name);
    char* path = mymem_arena_push_fmt(out, "%s/%s", dir, file);

    show("make_path_wrong: pieces in", s.arena);
    show("make_path_wrong: result in", out);
    mymem_scratch_end(s); /* frees `path` as well! */
    return path;
}

static void show_the_bug(void) {
    MyArenaTemp s = mymem_scratch_begin(NULL, 0);
    char* path = make_path_wrong(s.arena, "data", "oops");
    const uchar* end =
        mymem_arena_get_data(s.arena) + mymem_arena_get_used(s.arena);

    /* Only compares addresses: reading `path` now would read freed memory
     * (DD DD DD DD in debug builds, an ASan report in ASan builds). */
    printf("    the returned path is %s\n",
           (const uchar*)path >= end ? "in FREED memory: a dangling pointer"
                                     : "still valid");
    mymem_scratch_end(s);
}

int main(void) {
    MyArena* results = mymem_arena_create(4096);
    char* path;
    int words;

    if (results == NULL) {
        return 1;
    }
    your_arena = results;

    printf("\n1. Temporary memory inside one function\n");
    words = count_words("the quick brown fox");
    printf("    -> %d words\n", words);

    printf("\n2. A loop that does not pile up\n");
    print_report();

    printf("\n3. Returning a result in your own arena\n");
    path = make_path(results, "out", "report");
    printf("    -> %s (still valid: it is in your arena)\n", path);

    printf("\n4. Results that are themselves temporary\n");
    save_all();

    printf("\n5. Forgetting the conflict\n");
    show_the_bug();

    /* Give this thread's scratch arenas back (do it before a thread ends). */
    mymem_scratch_release();
    mymem_arena_destroy(results);
    return words == 4 ? 0 : 1;
}
