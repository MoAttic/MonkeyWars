# Boot tooling
Links a port's original C against the shim and walks the boot from stop to stop. The tools are driven by the port's
facts (`N64C_PORT_DIR`, see ../README.md) and by `--source` (the fetched original source tree); no game name lives here.

- `prepare.c` preprocesses one original source unit for the host: fatal stops for `INCLUDE_ASM` functions
  (`boot-missing: SYMBOL`, exit 78), unit inventory, strict NON_MATCHING diagnostics. `unitstep.c` runs each group and caches successful outputs by tool and dependency content.
- `image_select.c` reads the port’s `release-image.json` for SDK-free builds. It selects boot, image and archive units from the layout and source declarations. `archive.sh` assembles the target archive.
- `image_build.c` reads ELF and COFF objects, binds guest addresses and callback tokens, checks cartridge replacements and emits the data image, linker script and placement report.
- `image_select autogen` resolves archive references and writes the effective manifest. `image_select bindings` validates the pinned addresses, compiles ROM byte-order layouts, and generates the linker script and boot tables.
- `trace_table.h`/`trace.c`: boot-hit census.
- `replay.c`: `NATIVE_REPLAY=PLAN` runs recorded function calls on the loaded image, each in a forked child (`decomp behave --replay`; format at the top of the file).
- `codewords.c`: cartridge code-word and native-data gate for the built image.
- C side: `game_main.c` (reset entry and shutdown), `frame.c` (frame capture), `runon.c`, `missing.c`, `trace.c`, `stop.h`, `boot.h`, `native.h`.
- Tests: native C and POSIX shell fixtures (`test_layout.c`, `test_image_build.sh`, `test_native_link.sh`, `test_selection.sh`, `test_unitstep.sh`, `test_prepare.sh`, `test_trace.sh`, `test_codewords.sh`, `test_jobs.sh`, `test_csp_slice.sh`).

## Coverage flavour
A port built with `-DRAGE_DECOMP_COVERAGE=ON` compiles the original units with GCC `--coverage` and links libgcov;
`coverage.c` then writes the gcov counters on every way the process ends (the linker wraps `_Exit`, `_exit` and
`abort`; fatal signals are armed; `native_coverage_dump` is called before the boot stop, where a debugger holds and
kills the process). `GCOV_PREFIX` sends the counters to a per-run folder; the tas tooling turns them into gcovr reports.

Original C units import OS, audio and matrix calls through `n64c_guest_os.h`,
`n64c_guest_al.h` and `n64c_guest_gu.h`. These are hand-written declarations
from the shim's implemented API and caller signatures, with no SDK header
content. The audio calls land in the decomp audio library, built as original
units (code/game/src/LIBAUDIO), not in the shim. They describe the original 32-bit calling boundary: a game keeps
its own records and passes pointers or one-word handles. Native shim units
continue to include `n64c_os.h` and `n64c_gu.h`; the two C type
models belong in separate translation units. Ports resolve guest names through
their explicit shim binding ledger. Unsupported calls still fail through the
existing boot policy, rather than importing SDK implementations.

The standalone shim build's `n64c_guest_imports` CTest calls the real native
message queues and matrix constructor through these
guest declarations. It checks message identity, queue overflow/underflow,
record offsets and matrix contents on the required 32-bit ABI.

`native.h` imports the compiler's `<stdarg.h>` without shadow guards or MIPS
argument macros. Native callers and formatters carry `va_list` throughout.
The `n64c_native_varargs` test covers promoted integers, doubles, 64-bit integers,
pointers, forwarding and `va_copy`. The same source can be cross-linked with
`<target-cc> -Wall -Wextra -Werror -shared -Wl,--no-undefined
shim/tests/test_native_varargs.c -o <output>`; host CTest also executes it.
