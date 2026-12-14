// mystr::Str against std::string, on its own: the harness in
// mystr_bench_test.cpp, restricted to the rows labelled [Str] and the
// shakespeare rows. A separate program so it can run alone, pinned to its own
// core (the convention: this one on core 2, every other test and bench on cores
// 0 and 1), while the rest run at the same time. Standard C++ only, so it
// builds wherever the harness does. Same arguments as mystr_bench_test
// (--checks, --quick, calls).
#define MYSTR_BENCH_LIB 1
#include "mystr_bench_test.cpp"

#include <cstring>
#include <vector>

int main(int argc, char** argv) {

    std::vector<char*> args(argv, argv + argc);
    static char only[] = "--only";
    static char label[] = "[Str]|shakespeare";
    bool checks = false;
    for (int i = 1; i < argc; ++i) {
        checks = checks || std::strcmp(argv[i], "--checks") == 0;
    }
    if (!checks) {
        args.push_back(only);
        args.push_back(label);
    }
    return bench_main((int)args.size(), args.data());
}
