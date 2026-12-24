# notes.md — L2: U-Boot build from source (Raspberry Pi 4)

## What was built

- **Source:** upstream U-Boot `v2024.10` (commit `f919c3a889f0ec7d63a48b5d0ed064386b0980bd`),
  cloned shallow (`--depth=1 --branch v2024.10`) from <https://source.denx.de/u-boot/u-boot.git>.
- **Toolchain:** `CROSS_COMPILE=aarch64-linux-gnu-`, `ARCH=arm64` (Debian aarch64 cross GCC 16.2.0).
- **Config:** `make O=build rpi_arm64_defconfig` — out-of-tree build, source tree stays clean.
- **Outputs collected** (Task 1.6): `u-boot.bin` + `bcm2711-rpi-4-b.dtb`.
- **Build log:** `l2-uboot-build.log` — full clean build, `Build exit status: 0`.

## Answers to the task questions

**Task 1.1 — full vs shallow clone.**
A full clone downloads the entire 20+ year history: you can check out *any* tag/branch, `git blame`
and bisect across releases, but it costs bandwidth and disk and takes much longer. A shallow
single-branch clone (`--depth=1 --branch <tag>`) downloads only the snapshot you asked for — fast
and small, but you cannot move to another revision without re-fetching, and `git log` history is
unavailable. Shallow matters when you only need to *build one known release* (our case); full
matters when you need history (debugging a regression across versions, contributing patches).

**Task 1.2 — board identification** (`doc/board/broadcom/raspberrypi.rst`):
- Architecture: **64-bit (AArch64)** — the Raspberry Pi 4 uses the BCM2711 (Cortex-A72).
- `defconfig`: **`rpi_arm64_defconfig`** — covers Pi 3b/3b+/4b/400/CM3/CM3+/CM4/zero 2 w and uses
  the device tree provided by the firmware (so one U-Boot binary boots several boards).
  (`rpi_4_defconfig` is the other 64-bit option for the Pi 4 specifically; the generic arm64 one
  was chosen as in the answer key.)

**Task 1.3 — toolchain.** Per `doc/build/gcc.rst`, on Debian/Ubuntu: `gcc-aarch64-linux-gnu`
(`sudo apt-get install gcc-aarch64-linux-gnu`), used as `CROSS_COMPILE=aarch64-linux-gnu- make`.
A 64-bit Pi 4 needs the **ARM64** cross compiler (aarch64), not the ARM32 one.

**Task 1.4/1.5 — configure & point at the toolchain.**
```bash
export CROSS_COMPILE=aarch64-linux-gnu-   # names the toolchain prefix
export ARCH=arm64                          # names the architecture
make O=build rpi_arm64_defconfig
make O=build -j$(nproc)
```

**Task 1.6 — DTB naming pattern.**
Pattern: `<soc>-rpi-<model-number>-<letter>.dtb`, i.e. `bcm2711-rpi-4-b.dtb` for the Pi 4 Model B.
For a **Raspberry Pi 2 Model B** the file would be **`bcm2836-rpi-2-b.dtb`**
(soc `bcm2836` — the DTBs in the tree confirm: `arch/arm/dts/bcm2836-rpi-2-b.dtb`).

## Part 2 — firmware and boot files

**Task 2.2 — which blobs does the Rpi 4 need?**

| Blob | Rpi 4 | Why |
|---|---|---|
| `bootcode.bin` | ❌ **skipped** | On the Pi 4 the GPU bootloader stage lives in onboard **SPI EEPROM**, so the SD card doesn't carry it — it is only needed by Pi 1/2/3. |
| `start4.elf` + `fixup4.dat` | ✅ needed | The GPU firmware + its fixup file; the pair must match. |
| `overlays/disable-bt.dtbo` | ✅ needed | Disables Bluetooth so UART0 (PL011) is free for the U-Boot/kernel console. |

The `start*.elf` filename differs per model because each generation has its own VideoCore
firmware: `start.elf` (Pi 1/2/3), `start4.elf` (Pi 4/400/CM4), etc. — the firmware only loads the
file matching its generation.

**Task 2.3 — `config.txt` written** (in `bootfiles/`):
```ini
enable_uart=1
kernel=u-boot.bin
arm_64bit=1
dtoverlay=disable-bt
```
(The `arm_64bit=1` flag must be *removed* on an ARM32 board — 32-bit is the default.)

## Simulated line (QEMU) — DONE

The Rpi-oriented `u-boot.bin` targets real BCM2711 hardware, so for the simulator a second U-Boot
was built with **`qemu_arm64_defconfig`** and booted on **QEMU `-M virt`** (QEMU 11.0.3 from the
course Docker image `elc:24.04`):

```bash
qemu-system-aarch64 -M virt -cpu cortex-a57 -m 512 -nographic -bios u-boot-qemu.bin
```

Result — see `l2-uboot-qemu.log`: the U-Boot banner appears, DRAM is sized, and the **`=>` prompt
is reachable**; `bdinfo` reports `Build = 64-bit` and `printenv arch` returns `arch=arm`. This
proves the build is a working ARM64 U-Boot, on the simulated machine.

## Hardware line (SD flash + serial) — PENDING

The SD card and USB-serial adapter were not visible on the host when this was written
(`lsblk` showed only internal disks, no `/dev/ttyUSB*`). The prepared boot folder with every file
needed to flash is `bootfiles/` + `u-boot.bin` + `bcm2711-rpi-4-b.dtb`; the exact flash commands
are below, ready to run once the card is detected:

```bash
sudo dmesg | tail                       # identify the new /dev/sdX — VERIFY before writing
sudo umount /dev/sdX1                  # if mounted
sudo parted /dev/sdX --script mklabel msdos mkpart primary fat32 1MiB 100%
sudo mkfs.vfat -F 32 /dev/sdX1
sudo mkdir -p /mnt/boot && sudo mount /dev/sdX1 /mnt/boot
sudo cp start4.elf fixup4.dat bcm2711-rpi-4-b.dtb u-boot.bin config.txt /mnt/boot/
sudo mkdir -p /mnt/boot/overlays && sudo cp disable-bt.dtbo /mnt/boot/overlays/
sync && sudo umount /mnt/boot
# then: insert into the Pi 4, connect USB-TTL (115200 8N1) and power on
```
Success = serial output ending at a `U-Boot>` prompt (expected log shape in `task.md` Answer Key).

## Problems solved

- **BusyBox/`make` noise:** none here; U-Boot built clean on the first try after choosing the
  right defconfig from `doc/board/broadcom/raspberrypi.rst`.
- **Two machines, two configs:** kept `build/` (rpi_arm64, for the SD card) and `build-qemu/`
  (qemu_arm64, for the simulator) side by side so neither config overwrites the other.
