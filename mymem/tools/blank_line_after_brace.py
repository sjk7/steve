#!/usr/bin/env python3
"""Put one blank line after every function's opening brace, before its body.

clang-format can keep such a line (KeepEmptyLines: AtStartOfBlock) but not
add one, so this runs after it: on save in VS Code (see .vscode/settings.json)
and in the `format` ctest.

    blank_line_after_brace.py FILE...          fix the files in place
    blank_line_after_brace.py --check FILE...  list files that need it; exit 1

A function's opening brace is a `{` that ends a line right after a `)` (or
`) const`, `noexcept`, `override`, `final`), at file scope or directly in a
C++ namespace, class, struct or extern "C" block. Struct, enum and
initializer braces never follow a `)`. Strings, character literals, comments
and preprocessor lines are skipped. An empty body (`{` then `}`) is left alone.
"""
import re
import sys


def code_of(line, in_comment):
    """Return (the line's code with strings and comments blanked, in_comment
    after the line)."""
    out = []
    i = 0
    n = len(line)
    while i < n:
        c = line[i]
        if in_comment:
            if line.startswith("*/", i):
                in_comment = False
                i += 2
            else:
                i += 1
            continue
        if line.startswith("//", i):
            break
        if line.startswith("/*", i):
            in_comment = True
            i += 2
            continue
        if c in "\"'":
            j = i + 1
            while j < n and line[j] != c:
                j += 2 if line[j] == "\\" else 1
            out.append(" ")
            i = j + 1
            continue
        out.append(c)
        i += 1
    return "".join(out), in_comment


FUNCTION_END = re.compile(
    r"\)\s*(const\s*)?(noexcept\s*)?(override\s*)?(final\s*)?$")
SCOPE = re.compile(r"\b(namespace|class|struct|union|extern)\b")


def fix(lines):
    """Return the lines with a blank line after each function's `{`."""
    result = []
    # One entry per open brace: True for a brace whose body can hold
    # function definitions (C++ namespace, class, struct, extern "C").
    stack = []
    in_comment = False
    in_macro = False
    for index, line in enumerate(lines):
        result.append(line)
        stripped = line.strip()
        # Preprocessor lines, with their backslash continuations.
        if in_macro or (not in_comment and stripped.startswith("#")):
            in_macro = line.rstrip("\n").endswith("\\")
            continue
        code, in_comment = code_of(line.rstrip("\n"), in_comment)
        code = code.rstrip()
        at_file_scope = all(stack)
        opens_function = (at_file_scope and code.endswith("{")
                          and FUNCTION_END.search(code[:-1].rstrip()) is not None)
        # Kind of the brace that ends this line; any others are plain blocks.
        last_open = code.rfind("{") if code.endswith("{") else -1
        for position, c in enumerate(code):
            if c == "{":
                stack.append(position == last_open and not opens_function
                             and at_file_scope
                             and SCOPE.search(code) is not None)
            elif c == "}" and stack:
                stack.pop()
        if opens_function and index + 1 < len(lines):
            following = lines[index + 1].strip()
            if following != "" and following != "}":
                result.append("\n")
    return result


def main(argv):
    check = "--check" in argv
    files = [a for a in argv if a != "--check"]
    unfixed = []
    for path in files:
        with open(path, encoding="utf-8", newline="") as f:
            lines = f.readlines()
        fixed = fix(lines)
        if fixed == lines:
            continue
        if check:
            unfixed.append(path)
        else:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.writelines(fixed)
    for path in unfixed:
        print(f"{path}: no blank line after a function's opening brace "
              f"(run tools/blank_line_after_brace.py on it)")
    return 1 if unfixed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
