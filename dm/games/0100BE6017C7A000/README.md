# Akai Katana Shin (`0100BE6017C7A000`)

The [profile](game.tsv) registers Switch update 1.0.1 (`v65536`) over base `v0`. Akai Katana Shin runs on NintendoWare Atk audio, NVN (device API 55.15, upper-left window origin, near=0 depth mode), and Nintendo SDK 14.3.0, with 5 runtime-loaded NRO modules (`nro/`).

## Build and boot

The NPDM declares 0 MiB of system resource (`sys_resource 0x0`, virtual address memory off). The game sets a 2.99 GiB heap inside the 3.00 GiB heap region (`mem_reserve 0xf0000000`, `mem_alias 0x10000000`, `app_pool 0xCD500000`). `subsdk0` (GLSLC) is not loaded because `main` takes nothing from it that the host does not supply.

All 168 static shaders (84 vertex, 84 pixel) live as Nintendo SDK NVN Tutorial `.out` shader binaries across `new_shader/`, `ac_shader/`, `shader/`, and `xb360/`; all 168 translate and compile cleanly on Mac with zero failures and zero undecoded bindings. The [prewarm seed list](pso_manifest.tsv.gz) records 17 unique render pipelines captured across boot, menus, and gameplay on Mac.

## Mac verification

Verified on an Apple M1 Mac across a 25,300+ frame standalone `.app` playtest at 1920 × 1080 with low-latency settings (`DM_PRESENT_LINK=0`, `DM_FRAMEGEN=0`, `DM_PRESENT_SNAP=0`, `DM_FULLSCREEN=1`):
- Clean boot through `nnMain`, RomFS (`RomFS.img`) and transactional save (`savedata0:`) mount, 5 NRO modules mapped, and NVN swap chain creation (1920 × 1080, interval 1).
- Locked **60.0 fps** in steady gameplay (frame time p50 16.66–16.68 ms, p99 on-screen 16.67 ms, 0 dropped frames per 300-frame gameplay window; NVN submit+present p50 0.28–1.04 ms; GPU p50 2.09–3.34 ms).
- Enqueue-to-screen latency: p50 **25.3–29.5 ms**, p95 **27.2–30.7 ms** (`DM_PRESENT_DEPTH=1`).
- Audio via `audren` (48 kHz, 240 samples/frame, 96 voices): 0.03–0.04 ms mean / 0.12 ms max render time, with 0 underruns and 0.0 ms zero-padded across 82,000 callbacks after initial boot.
- Stable ~1.7 GB resident memory (~575–665 MB GPU allocated) during stage play, zero missing shaders, and zero `UNIMPL` calls. One non-fatal `[RED]` line logged once at frame 1681 for an unbound uniform buffer (`stage 1 cb5` in `/shader/sprite_i_360_pix.out#PHYRE@0x60`), handled cleanly by the host's zero buffer.

Standalone base version `v0` and iOS runtime are unverified.
