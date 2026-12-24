# notes.md — L3: My own Linux kernel for the Raspberry Pi 4 (QEMU route)

## Which tree + commit (checkpoint 1)

- **Tree:** the **vendor/downstream** `raspberrypi/linux` — branch **`rpi-6.18.y`**, shallow clone
  (`--depth=1`), commit **`ba32401d1a428be5a16e4900d03ec8334f8e5a42`**.
- **Why downstream and not mainline:** the Raspberry Pi 4's `bcm2711_defconfig` exists only in the
  Raspberry Pi tree, and that tree carries the Pi-specific DTBs, firmware interface and driver
  support the board needs. Mainline has no `bcm2711_defconfig` for the Pi 4 as a product.
- `rpi-6.18.y` is both the current LTS and the Pi tree's default branch, so version and support
  agree (reasoning from `system-setup.md` §5).

## Configuration (checkpoint 2)

- Baseline config for the Pi 4: **`arch/arm64/configs/bcm2711_defconfig`**.
  `make bcm2711_defconfig` copies that fragment through Kconfig into a full **`.config`** — that is
  what it "produces".
- **How I verified the config actually applied before compiling** (the ❓): the result is plain
  text — `grep` the symbol in `.config` (and in `include/config/auto.conf` after the build starts).
  I checked `CONFIG_LOCALVERSION`, `CONFIG_BLK_DEV_INITRD`, `CONFIG_SERIAL_AMBA_PL011` etc. directly
  in `.config`, and `make olddefconfig` + re-`grep` proves the value survives a config pass.

## Making it identifiably mine (checkpoint 3) 🔑

- The symbol is **`CONFIG_LOCALVERSION`** (searched with `/` in menuconfig; plain string).
- The defconfig value was **`-v8`** — and since the symbol *replaces* rather than appends, I set:

  ```text
  CONFIG_LOCALVERSION="-v8-nc"
  ```

- ⚠️ **Two gotchas I hit and solved (the interesting part):**
  1. `CONFIG_LOCALVERSION_AUTO=y` in the defconfig appends SCM state. A shallow clone has **no
     tags**, so `scripts/setlocalversion` appended a bare **`+`**: release was `6.18.70-v8-nc+`.
  2. Disabling `LOCALVERSION_AUTO` was **not** enough: `setlocalversion` adds `+` for any untagged
     tree unless the **environment variable `LOCALVERSION` is set** (even to empty — see
     `scripts/setlocalversion` line 201). So the final build was:

     ```bash
     make LOCALVERSION= -j$(nproc) Image dtbs modules   # -> 6.18.70-v8-nc
     ```

- ✅ Result: `make -s LOCALVERSION= kernelrelease` → **`6.18.70-v8-nc`**, confirmed by
  `strings arch/arm64/boot/Image | grep 'Linux version'`.

## Cross-compile (checkpoint 4)

- The two variables `make` must know: **`ARCH=arm64`** and **`CROSS_COMPILE=aarch64-linux-gnu-`**.
- One build produces **three** kinds of deliverable and where they land:
  | Deliverable | Location in the tree |
  |---|---|
  | `Image` (kernel image) | `arch/arm64/boot/Image` |
  | `.dtb` (device trees) | `arch/arm64/boot/dts/broadcom/*.dtb` |
  | `.ko` (modules) | next to their source, e.g. `net/…/*.ko` |
- **How I confirmed it is an arm64 kernel without booting it** (the ❓): one command —

  ```text
  $ file arch/arm64/boot/Image
  arch/arm64/boot/Image: Linux kernel ARM64 boot executable Image, little-endian, 4K pages
  ```

- Build: `make LOCALVERSION= -j16 Image dtbs modules` (16 cores, ~25 min wall including a second
  pass for the localversion fix).

## Deploy to the card (checkpoint 5) — commands ready, hardware pending

- Two partitions: **`Image` + `.dtb` go on the boot (FAT) partition**, everything else on the root
  filesystem. **Why FAT:** the Pi's GPU firmware (start4.elf) only speaks FAT — it is the
  *firmware's* limitation, not Linux's, that forces the boot partition to be FAT32.
- Modules go to the rootfs with the make target **`modules_install`** and the variable
  **`INSTALL_MOD_PATH`** (or `INSTALL_MOD_STRIP=1` to shrink):

  ```bash
  make LOCALVERSION= ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
       INSTALL_MOD_PATH=/mnt/root modules_install   # also runs depmod (needs kmod!)
  ```

- ⚠️ Modules and kernel must come from the **same build** — they do: both from the
  `6.18.70-v8-nc` build above (`vermagic` of my L4 modules reads exactly that).

## Boot + evidence (checkpoint 6)

No Raspberry Pi 4 / serial adapter was attached to this machine, so I took the **QEMU fallback
explicitly allowed by `task.md`** — machine **`virt`** (not `raspi4b`, whose console is
output-only), kernel command line `console=ttyAMA0 rdinit=/init`, rootfs = a **statically-linked
BusyBox initramfs** I built for it. Evidence files in this directory:

| Deliverable | File |
|---|---|
| `uname -a` | `uname-a.txt` → `Linux (none) 6.18.70-v8-nc #2 SMP PREEMPT … aarch64 GNU/Linux` |
| `cat /proc/version` | `proc-version.txt` → shows `aarch64-linux-gnu-gcc (Debian 16.2.0-8) 16.2.0`, built `Thu Dec 24 10:02:28 -03 2026` |
| `cat /proc/cmdline` | `proc-cmdline.txt` → `console=ttyAMA0 rdinit=/init` |
| Boot log (first line → shell) | `boot-log-qemu-console.txt` |
| `sha256sum` of `Image` (+ the Image) | `Image.sha256`, `Image` |
| `file` output | `file-Image.txt` |

`uname -r` ends with my marker **`-v8-nc`** ✅ (this is how my kernel is told apart from anyone
else's).

## Stretch goal (QEMU: reasoned on paper, as the task allows)

QEMU does not emulate UART baud timing, so 9600 vs 115200 boots in identical simulated time — the
task says to reason it out instead:

- The console is **synchronous**: every `printk` destined for the console waits for the UART to
  accept each character. At 115200 8N1 ≈ 10 bits/char → **≈87 µs/char**; at 9600 → **≈1.04 ms/char**
  — **12× slower per character**. A boot spews thousands of console lines, so the added time is
  `(chars) × (1.04 ms − 0.087 ms)`; e.g. 50 000 characters → +48 s of pure UART drain time.
- Why console speed affects boot *at all*: the kernel prints under the console lock, character by
  character — boot becomes I/O-bound on the slowest sink.
- On a production device: keep the console fast (115200), **lower the boot loglevel** (or `quiet`)
  so fewer messages hit the UART, log to a fast sink (RAM buffer/`netconsole`/pstore) and replay
  asynchronously — never make the boot path wait on a 9600-baud wire.

## What I changed / what broke / how I fixed it

1. **`+` in the release string** (twice — see above): fixed with `LOCALVERSION=` on the make
   command line; verified with `kernelrelease` before rebuilding.
2. **First boot attempt: no shell commands reached the guest** — a heredoc closes stdin before the
   guest kernel is up. Fixed by feeding commands through a pipe with `sleep` spacing.
3. **Host lacks `qemu-system-aarch64` and `libelf`** — solved with the course Docker image
   `elc:24.04` built from this repo's `Dockerfile` (QEMU 11.0.3, everything from `system-setup.md`).

## Hardware path (pending)

`uname -a`/`/proc/*` from the real board over serial, plus the SD deployment above, will be run as
soon as the SD card and USB-serial adapter are visible on this host (they are not yet — `lsblk`
shows only internal disks, no `/dev/ttyUSB*`). The boot folder and commands are prepared in
`../02-uboot/` (U-Boot) and the module install commands above.
