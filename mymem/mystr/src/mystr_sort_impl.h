// mystr_sort_impl.h - the introsort behind mystr_sort and mystr_sort_by.
//
// Included twice by mystr.c, a C template: once with SORT_CMP as mystr_cmp,
// so the fixed order is compared inline with no call, and once with it
// calling the caller's comparator. Define before including:
//   SORT_FN(name)   the function name for this instance
//   SORT_CMP(a, b)  the compare, which may use `cmp`, the comparator argument
//
// The same introsort std::sort uses: median-of-3 quicksort, insertion sort
// for short runs, heapsort if the recursion goes too deep, so the worst case
// is O(n log n) whatever the input. Needs SORT_SHORT_RUN and sort_swap.

static void SORT_FN(insertion)(MyStr** a, size_t n, MyStrCmp cmp) {

    (void)cmp; // unused when SORT_CMP is the fixed order
    for (size_t i = 1; i < n; ++i) {
        MyStr* const v = a[i];
        size_t j = i;
        while (j > 0 && SORT_CMP(v, a[j - 1]) < 0) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = v;
    }
}

static void SORT_FN(sift_down)(MyStr** a, size_t root, size_t n, MyStrCmp cmp) {

    (void)cmp; // unused when SORT_CMP is the fixed order
    MyStr* const v = a[root];
    for (;;) {
        size_t child = 2 * root + 1;
        if (child >= n) {
            break;
        }
        if (child + 1 < n && SORT_CMP(a[child], a[child + 1]) < 0) {
            ++child;
        }
        if (SORT_CMP(v, a[child]) >= 0) {
            break;
        }
        a[root] = a[child];
        root = child;
    }
    a[root] = v;
}

static void SORT_FN(heap)(MyStr** a, size_t n, MyStrCmp cmp) {

    (void)cmp; // unused when SORT_CMP is the fixed order
    for (size_t i = n / 2; i > 0; --i) {
        SORT_FN(sift_down)(a, i - 1, n, cmp);
    }
    for (size_t end = n; end > 1; --end) {
        MyStr* const t = a[0];
        a[0] = a[end - 1];
        a[end - 1] = t;
        SORT_FN(sift_down)(a, 0, end - 1, cmp);
    }
}

static void SORT_FN(intro)(MyStr** a, size_t n, unsigned depth, MyStrCmp cmp) {

    (void)cmp; // unused when SORT_CMP is the fixed order
    while (n > SORT_SHORT_RUN) {
        if (depth == 0) {
            SORT_FN(heap)(a, n, cmp); // quicksort is going quadratic: bound it
            return;
        }
        --depth;
        // Median of first, middle and last into a[0], as the pivot. After
        // this a[1] <= pivot <= a[n - 1], so both scans below stop inside
        // the array without bounds checks.
        const size_t mid = n / 2;
        if (SORT_CMP(a[mid], a[0]) < 0) {
            sort_swap(a, mid, 0);
        }
        if (SORT_CMP(a[n - 1], a[mid]) < 0) {
            sort_swap(a, n - 1, mid);
            if (SORT_CMP(a[mid], a[0]) < 0) {
                sort_swap(a, mid, 0);
            }
        }
        sort_swap(a, 0, mid); // pivot to the front; the old a[0] <= it
        sort_swap(a, 1, mid); // and the smallest of the three next to it
        const MyStr* const pivot = a[0];
        // Hoare partition of a[2 .. n-2] around the pivot; equal keys stop
        // both scans, so runs of duplicates still split evenly.
        size_t i = 1;
        size_t j = n - 1;
        for (;;) {
            do {
                ++i;
            } while (SORT_CMP(a[i], pivot) < 0);
            do {
                --j;
            } while (SORT_CMP(pivot, a[j]) < 0);
            if (i >= j) {
                break;
            }
            sort_swap(a, i, j);
        }
        sort_swap(a, 0, j); // pivot into its final place
        // Recurse into the smaller side, loop on the larger: stack depth
        // stays O(log n) whatever the input.
        const size_t left = j;
        const size_t right = n - j - 1;
        if (left < right) {
            SORT_FN(intro)(a, left, depth, cmp);
            a += j + 1;
            n = right;
        } else {
            SORT_FN(intro)(a + j + 1, right, depth, cmp);
            n = left;
        }
    }
    SORT_FN(insertion)(a, n, cmp);
}
