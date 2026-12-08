# steve

Monorepo of my projects. Each top-level folder is a separate project.

| Project | Description |
|---------|-------------|
| [mymem](mymem/) | C memory library + tests (CMake) |

### mymem benchmarks

On every push, GitHub Actions builds mymem in Release with Linux gcc, macOS
clang and Windows MSVC, at C++17 and C++23, runs the tests, and benchmarks its
strings (mystr) against `std::string`:
**[CI benchmark table](mymem/perf/ci_bench.md)**. The fuller local reports:
[release](mymem/perf/mystr_vs_std_string_release.md),
[debug](mymem/perf/mystr_vs_std_string_debug.md).

## License

MIT: see [LICENSE](LICENSE).
