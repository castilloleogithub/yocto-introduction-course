# notes.md — L1: Cross-compiled C application + shared library

## Toolchain used

- **Prefix:** `CROSS_COMPILE=aarch64-linux-gnu-` (Debian/Ubuntu cross toolchain)
- **Compiler:** `aarch64-linux-gnu-gcc (Debian 16.2.0-8) 16.2.0`
- **Host:** x86_64 Debian-based Linux, GNU Make 4.4.1
- **Target:** AArch64 Linux (Raspberry Pi 4 / any arm64 userspace with glibc)

## Build command

```bash
export CROSS_COMPILE=aarch64-linux-gnu-
make clean && make          # produces hello and libmessage.so
```

Full build log: [`build.log`](build.log) (captured with the recipe from `task.md`,
shows every compile/link command and `Build exit status: 0`).

## Runtime-loader choice: `$ORIGIN`

The executable is linked with `-Wl,-rpath,'$ORIGIN'`, which records the dynamic
section entry:

```
0x000000000000001d (RUNPATH)  Library runpath: [$ORIGIN]
```

`$ORIGIN` expands at runtime to the directory containing `hello` itself, so the
loader looks for `libmessage.so` **next to the executable**. No absolute path from
my build host is baked in, and the pair works when copied together to any
directory on any arm64 machine — no `LD_LIBRARY_PATH` needed. (An `LD_LIBRARY_PATH`
approach would also work but would require the environment to be set on every
invocation on the target, which is why `$ORIGIN` was chosen.)

## How the linkage works (checkpoint 4 answers)

- **`NEEDED` entry:** `hello` records `Shared library: [libmessage.so]` (plus
  `[libc.so.6]`).
- **`print_message`:** `UND` (undefined) in `hello` — the call is resolved at load
  time; `FUNC GLOBAL DEFAULT` at offset `0x600` in section 11 of `libmessage.so`
  — the definition.
- **C output routine:** `message.c` ends up calling **`puts@GLIBC_2.17`** (GCC at
  `-O2` rewrites `printf("...\n")` into `puts`, which is faster for a literal
  newline-terminated string). `puts` is supplied by **`libc.so.6`**, listed as
  `NEEDED` in the dynamic section of `libmessage.so`.
- **Build-time vs runtime:** linking with `-lmessage` only records the dependency;
  finding the library at runtime is the loader's job and is solved by the
  `RUNPATH=$ORIGIN` above.

## Verification artifacts

- `file-output.txt` — both artifacts identified as `ARM aarch64`.
- `readelf-output.txt` — `NEEDED`, `RUNPATH`, symbol tables (undefined vs
  defined), and the full dynamic sections.
- `commands.txt` — ordered, reproducible command list (used by the automated
  verifier).

## Problems solved

- **Header dependency in the Makefile:** both `message.o` and `main.o` list
  `message.h` as a prerequisite, so editing the header recompiles both objects.
- **`$ORIGIN` escaping in Make:** `$$ORIGIN` in the recipe becomes `$ORIGIN` for
  the shell, and the single quotes stop the shell from expanding it.
- **`printf` → `puts` optimization:** noticed while inspecting symbols; documented
  above rather than being surprised by the missing `printf` undefined symbol.

## Optional target run (NOT executed — no ARM64 hardware attached)

```bash
# OPTIONAL — hardware only, not run by the automated verifier
scp hello libmessage.so <user>@<rpi4-ip>:/home/<user>/
ssh <user>@<rpi4-ip> './hello'
# Expected output: Hello from a shared library!
```
