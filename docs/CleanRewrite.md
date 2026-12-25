# Clean rewrite rules

These rules bind every native module written new under `code/`. Old modules are brought to them as they are rewritten.
`tools/ci/check.sh` runs the build and docblock lints below on the files that a change adds, never on files it only
edits.

## One build

A new module compiles one way. It has no `VERSION_*` split and no big-endian console macro, in source or in a CMake
definition. `tools/ci/native-module-lint.sh` refuses both.

## CakeUnbakeFramework documentation

This project follows the standard CakeUnbakeFramework documentation. It covers concise docblocks that state intent,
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
`tools/ci/javadoc-lint.sh` refuses a missing block, summary, `@param` or `@return`.

## Where tests live

- Unit tests sit beside the code in `code/<subsys>/tests`, one `CMakeLists.txt` per subsystem, label `unit`. The
  template is `code/renderer/tests/CMakeLists.txt`.
- End to end suites sit in `tests/e2e/<suite>`, label `e2e`. The runner suite adds the slice labels `e2e_menus`,
  `e2e_gameplay`, `e2e_aspect`, `e2e_resolution`, `e2e_weapon_fire` and `e2e_weapon_detail`. Each but the last also has
  a target, such as `e2e-menus`.
- A test directory declares tests with `add_test` and sets no gate label. `cmake/test_discovery.cmake` adds the
  directory and appends the label.

## Pack layout

Packs use the canonical editable layout only. No second layout name exists.
