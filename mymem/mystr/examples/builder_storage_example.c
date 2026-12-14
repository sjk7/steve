/* builder_storage_example.c - A string builder in memory you own.
 *
 * mystr_builder_begin puts the builder itself in the arena, in front of the
 * string it builds, and those bytes stay there after the string is made.
 * mystr_builder_init puts the builder in a MyStrBuilderStorage you provide
 * instead, so the arena holds only the finished string: the same bytes
 * mystr_new would have used.
 *
 *   MyStrBuilderStorage storage;
 *   MyStrBuilder* b = mystr_builder_init(&storage, arena);
 *   mystr_builder_add_cstr(b, "id=");
 *   mystr_builder_add_int(b, 42);
 *   MyStr* s = mystr_builder_end(b);
 *
 * MyStrBuilderStorage is room for a builder and the first bytes of its
 * string (128 bytes in all): a short string is built right there and made
 * in the arena in one step at end. Its contents are private, and you always
 * work through the MyStrBuilder* that init returns. It can be anywhere: a local
 * variable, a struct member, a static. The rules:
 *   - it must stay where it is, unchanged, from init until end: the builder
 *     lives inside it, so do not copy it, move it or let it go out of scope
 *     while the builder is in use;
 *   - after end the builder is finished, and the storage can be passed to
 *     init again for the next string.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true.
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* --- 1. Storage on the stack, against a builder in the arena -------------- */
static void stack_versus_arena(MyArena* arena) {

    /* Each string is printed and checked before the next clear: clearing
     * the arena ends every string in it. */
    mymem_arena_clear(arena);
    MyStrBuilderStorage storage;
    MyStrBuilder* b = mystr_builder_init(&storage, arena);
    mystr_builder_add_cstr(b, "id=");
    mystr_builder_add_int(b, 42);
    const MyStr* mine = mystr_builder_end(b);
    const uint32_t used_init = mymem_arena_get_used(arena);
    printf("    \"%s\" built in your storage:     %u arena bytes\n",
           mystr_cstr(mine),
           used_init);
    check(strcmp(mystr_cstr(mine), "id=42") == 0, "the storage builder works");

    mymem_arena_clear(arena);
    b = mystr_builder_begin(arena);
    mystr_builder_add_cstr(b, "id=");
    mystr_builder_add_int(b, 42);
    const MyStr* theirs = mystr_builder_end(b);
    const uint32_t used_begin = mymem_arena_get_used(arena);
    printf("    \"%s\" built with builder_begin:  %u arena bytes\n",
           mystr_cstr(theirs),
           used_begin);
    check(strcmp(mystr_cstr(theirs), "id=42") == 0, "the arena builder works");

    mymem_arena_clear(arena);
    (void)mystr_new(arena, "id=42");
    const uint32_t used_new = mymem_arena_get_used(arena);
    printf("    \"id=42\" made by mystr_new:        %u arena bytes\n",
           used_new);

    check(used_init == used_new, "storage: the arena holds only the string");
    check(used_begin > used_init, "begin leaves the builder in the arena");
}

/* --- 2. Storage reused, string after string -------------------------------
 *
 * One storage, many strings: init again after each end. Here a loop makes
 * a name for every file in a batch. */
static void reused_in_a_loop(MyArena* arena) {

    mymem_arena_clear(arena);
    MyStrBuilderStorage storage;
    const MyStr* names[5] = {NULL, NULL, NULL, NULL, NULL};
    for (int i = 0; i < 5; ++i) {
        MyStrBuilder* b = mystr_builder_init(&storage, arena);
        mystr_builder_add_cstr(b, "frame_");
        mystr_builder_add_int(b, i * 10);
        mystr_builder_add_cstr(b, ".png");
        names[i] = mystr_builder_end(b);
    }
    printf("    ");
    for (int i = 0; i < 5; ++i) {
        printf("%s ", mystr_cstr(names[i]));
    }
    printf("\n");
    check(strcmp(mystr_cstr(names[0]), "frame_0.png") == 0 &&
              strcmp(mystr_cstr(names[4]), "frame_40.png") == 0,
          "each init starts a new string in the same storage");
    check(strcmp(mystr_cstr(names[1]), "frame_10.png") == 0,
          "earlier strings are untouched by later ones");
}

/* --- 3. Storage in a struct ------------------------------------------------
 *
 * An object that builds one line at a time can carry its builder's storage
 * with it, so it needs no separate allocation. The MyLogger must not be copied
 * or moved while a line is open (between line_begin and line_end). */
typedef struct MyLogger {
    MyArena* arena;
    MyStrBuilderStorage storage; /* the open line's builder lives here */
    MyStrBuilder* line;          /* NULL when no line is open */
    int count;
} MyLogger;

static void line_begin(MyLogger* log, const char* level) {

    log->line = mystr_builder_init(&log->storage, log->arena);
    mystr_builder_add_char(log->line, '[');
    mystr_builder_add_cstr(log->line, level);
    mystr_builder_add_cstr(log->line, "] ");
}

static const MyStr* line_end(MyLogger* log) {

    const MyStr* s = mystr_builder_end(log->line);
    log->line = NULL;
    ++log->count;
    return s;
}

static void in_a_struct(MyArena* arena) {

    mymem_arena_clear(arena);
    MyLogger log = {arena, {{0}}, NULL, 0};

    line_begin(&log, "info");
    mystr_builder_add_cstr(log.line, "loaded ");
    mystr_builder_add_uint(log.line, 1234u);
    mystr_builder_add_cstr(log.line, " records");
    const MyStr* first = line_end(&log);

    line_begin(&log, "warn");
    mystr_builder_add_cstr(log.line, "skipped ");
    mystr_builder_add_int(log.line, -3);
    const MyStr* second = line_end(&log);

    printf("    %s\n    %s\n", mystr_cstr(first), mystr_cstr(second));
    check(strcmp(mystr_cstr(first), "[info] loaded 1234 records") == 0,
          "a builder in a struct member");
    check(strcmp(mystr_cstr(second), "[warn] skipped -3") == 0,
          "the same member reused for the next line");
}

/* --- 4. Reserve when the total is known -----------------------------------
 *
 * Joining a known set of pieces: add up their lengths and reserve once, so
 * the arena commits the room in one step instead of as the bytes arrive.
 * Reserve is a floor, not a limit, so a slight under-estimate still works. */
static void reserve_known_total(MyArena* arena) {

    static const char* const parts[] = {"alpha", "beta", "gamma", "delta"};
    const size_t n = sizeof parts / sizeof parts[0];
    size_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        total += strlen(parts[i]) + 1; /* the piece and a comma */
    }

    mymem_arena_clear(arena);
    MyStrBuilderStorage storage;
    MyStrBuilder* b = mystr_builder_init(&storage, arena);
    const uint32_t reserved = mystr_builder_reserve(b, total);
    for (size_t i = 0; i < n; ++i) {
        if (i != 0) {
            mystr_builder_add_char(b, ',');
        }
        mystr_builder_add_cstr(b, parts[i]);
    }
    const MyStr* joined = mystr_builder_end(b);

    printf("    reserved %zu bytes, built \"%s\" (%u bytes)\n",
           total,
           mystr_cstr(joined),
           mystr_len(joined));
    check(reserved == 1, "reserve succeeds");
    check(strcmp(mystr_cstr(joined), "alpha,beta,gamma,delta") == 0,
          "the joined string");
}

/* --- 5. When it does not fit -----------------------------------------------
 *
 * The arena never grows. A failure shows at the first step that needs the
 * arena: an add that outgrows the storage (more than its 88 or so bytes) and
 * so must move the string into the arena, or end, which makes the string
 * there. After a failed add the builder stays failed: later adds return 0
 * too, and end returns NULL. So checking end's result is always enough;
 * mymem_last_error says what went wrong first. */
static void when_it_fails(void) {

    MyArena* tiny = mymem_arena_create(24);
    if (tiny == NULL) {
        check(0, "create a 24-byte arena");
        return;
    }
    /* Short: built in the storage, so the adds work; end cannot fit it. */
    MyStrBuilderStorage storage;
    MyStrBuilder* b = mystr_builder_init(&storage, tiny);
    const uint32_t short_add = mystr_builder_add_cstr(b,
                                                      "too long for 24 bytes");
    const MyStr* s = mystr_builder_end(b);
    printf("    short: add -> %d, end -> %s\n",
           short_add,
           !mystr_ok(s) ? "failed" : "a string");
    printf("    mymem_last_error(): %s\n", mymem_last_error());
    check(short_add == 1 && !mystr_ok(s), "a short string fails at end");

    /* Long: the add itself needs the arena, and fails there. */
    char long_text[120];
    memset(long_text, 'z', sizeof long_text - 1);
    long_text[sizeof long_text - 1] = '\0';
    b = mystr_builder_init(&storage, tiny);
    const uint32_t first = mystr_builder_add_cstr(b, long_text);
    const uint32_t later = mystr_builder_add_cstr(b, "!");
    s = mystr_builder_end(b);
    printf("    long:  add -> %d, a later add -> %d, end -> %s\n",
           first,
           later,
           !mystr_ok(s) ? "failed" : "a string");
    printf("    mymem_last_error(): %s\n", mymem_last_error());
    check(first == 0 && later == 0 && !mystr_ok(s),
          "a failed builder stays failed");
    check(strstr(mymem_last_error(), "available") != NULL,
          "the message says why");
    mymem_arena_destroy(tiny);
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        return 1;
    }
    printf("\n1. Storage on the stack, against a builder in the arena\n");
    stack_versus_arena(arena);
    printf("\n2. One storage, reused for string after string\n");
    reused_in_a_loop(arena);
    printf("\n3. Storage in a struct\n");
    in_a_struct(arena);
    printf("\n4. Reserve when the total is known\n");
    reserve_known_total(arena);
    printf("\n5. When it does not fit\n");
    when_it_fails();

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
