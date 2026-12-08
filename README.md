# steve

Monorepo of my projects. Each top-level folder is a separate project.

| Project | Description |
|---------|-------------|
| [mymem](mymem/) | C memory library + tests (CMake) |

### mymem benchmarks

mymem's strings (mystr) against `std::string`, measured locally with clang,
MSVC and MinGW: [release](mymem/perf/mystr_vs_std_string_release.md),
[debug](mymem/perf/mystr_vs_std_string_debug.md).

## License

MIT: see [LICENSE](LICENSE).
