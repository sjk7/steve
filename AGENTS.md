# Rules for AI agents working in this repo

These rules apply to every AI agent or LLM tool (Claude, Codex, Copilot,
Cursor, Gemini, and others). Follow them without being asked.

## Push after every successful compile

After every build that compiles without errors, commit the changes and push
them to `origin main` straight away. Do not wait to be asked.

- "Successful" means the build finished with no errors. If tests were run
  as well, they must also pass. Never push a build that failed to compile.
- Commit only the work in progress: no build output, no files from `build/`,
  no secrets.
- Write a short commit message saying what changed.

## One branch: main

Commit and push straight to `main`. Do not create feature branches or pull
requests.

## No personal information in git

Never commit the computer's login name, home-folder paths (`/Users/...`,
`/home/...`, `C:\Users\...`) or anything else that identifies the owner.
Use `$HOME`, `~` or paths relative to the repo instead. The copyright
holder and commit author is `sjk7`; do not replace it with a real name.

## Naming convention (mymem)

- Functions, variables, parameters and struct fields: snake_case.
- Types (structs, typedefs): PascalCase.
- Macros: UPPER_CASE.
- Public functions start with `mymem_`, library types with `My`.

The rules are in `mymem/.clang-tidy`. The macOS/Linux builds run clang-tidy
on every file and fail on a violation, so follow them from the start.
