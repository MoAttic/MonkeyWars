# Clean rewrite rules

These rules bind every native module written new under `code/`. Old modules are brought to them as they are rewritten.
`tools/ci/check.sh` runs the build and docblock lints below on the files that a change adds, never on files it only
edits.

## One build

A new module compiles one way. It has no `VERSION_*` split and no big-endian console macro, in source or in a CMake
definition. `tools/ci/native_module_lint.c` refuses both.

## CakeUnbake documentation

This project follows the standard CakeUnbake documentation. It covers concise docblocks that state intent,
canonical `@note` blocks, and the automated spec generation that reads them. Every function definition in a new `.c`
file carries a docblock directly above it:

```c
/**
 * Add two numbers.
 * @param a first number
 * @param b second number
 * @return the sum
 * @note Wraps on overflow, as the cartridge did.
 */
int Add(int a, int b);
```

The block opens with `/**` and has a summary line before any tag. It lists one `@param` for each parameter and an
`@return` unless the function returns void. A `@note` records a constraint or a reason the code does not show, and the
lint does not require one. Static functions follow the same rule.
`tools/ci/modoc_lint.c` refuses a missing block, summary, `@param` or `@return`.

## Where the game may stop

`G_Fatal` ends the process, so it is for a broken invariant alone. A level without a floor point, a menu backdrop with nobody
in play or an unlucky draw is no broken invariant: handle it. `tools/ci/fatal_lint.c` refuses a new call in `code` that does
not say what always holds, in a comment right above it or beside it:

```c
/* invariant: a match loads the Frag Tag body on every level */
G_Fatal("Chickens: the world has no Frag Tag body");
```

A call after a loop of random draws or attempts always needs the comment, also when a function of the same file holds the
loop. `tools/ci/fatal_sites.txt` lists the calls from before the lint by file and message. Remove a row with its call and add
none. The lint does not follow a retry into another file.

## Where tests live

- Unit tests sit beside the code in `code/<subsys>/tests`, one `CMakeLists.txt` per subsystem, label `unit`. The
  template is `code/renderer/tests/CMakeLists.txt`.
- End to end suites sit in `tests/e2e/<suite>`, label `e2e`.
- A test directory declares tests with `add_test` and sets no gate label. `cmake/test_discovery.cmake` adds the
  directory and appends the label.

## Pack layout

Packs use the canonical editable layout only. No second layout name exists.
