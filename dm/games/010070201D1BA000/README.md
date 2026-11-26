# Core Keeper (`010070201D1BA000`)

Update 1.3.0.5 (`v2490368`) over the base game (`v0`), SDK 20.5.21. Unity 6000.0.59f2 IL2CPP with FMOD on NVN. Modules `main`, `subsdk0` (`NintendoSDK_movie`) and `sdk`, plus one NRO plugin in the RomFS (`Plugins/`). Provisional Mac profile: playtested on an Apple M1 (8 GB, macOS 26.6.2) at 60 fps (`fps_target 60`) with world creation, gameplay, saving/loading, and audio verified. Not run on an iPhone or iPad.

## What it needs

| Setting | Where | Why |
|---|---|---|
| `sys_resource 0x1000000` | [`game.tsv`](game.tsv) | the NPDM declares 16 MB of system resource (virtual address memory) |
| 5 GB guest layout: `mem_reserve 0x140000000`, `mem_alias 0x118000000`, `mem_stack 0x10000000`, `app_pool 0xCD500000` | `game.tsv` | virtual address memory with no `SetHeapSize` call; held in play (alias peaked at +3.50 GB) |
| `fps_target 60` | `game.tsv` | the Switch build sets `QualitySettings.vSyncCount` to 2 (30 fps); `unity_fps.py` finds both `targetFrameRate` and `vSyncCount` automatically |
| `depth_mode zero` | `game.tsv` | the game calls `nvnDeviceSetDepthMode` with near = 0, so offline pipeline bases use that mode |
| `shader_groups /Data/=data /.nrr/=nrr /Plugins/=plugins` | `game.tsv` | provisional split groups kept verbatim so cached shaders stay valid |

## Frame rate

- **60 fps target** (`fps_target 60`; Switch default is 30 fps via `QualitySettings.vSyncCount = 2`, present interval `1 → 2`). `dm/tools/unity_fps.py` finds `targetFrameRate` at `main+0x16bae4f0` and `vSyncCount` at `[[main+0x16ef0488]+0x20] + [[main+0x16ef0488]+0x64] * 0x100 + 0x88` with no build-specific patch.
- **Mac playtest** (`DM_FPS_TARGET=60`, `DM_PRESENT_LINK=0`, after the 3D→2D copy fix, 4,200 frames in `.prev.log`): **0 `[RED]` lines**; steady-state gameplay (frames 3,000–4,200) ran at frame time p50 16.66–16.67 ms, p95 16.83–16.86 ms, GPU p50 6.01–6.11 ms (p95 9.44–11.32 ms), enqueue-to-screen latency p50 30.2–30.3 ms (p95 30.4–30.5 ms, 0 acquire timeouts in gameplay), and **9/14** on-screen windows with 0 dropped frames.

## Memory, audio and saves

- **Memory:** peak `on-screen` footprint 3,201 MiB; `memory up to frame` resident 2,248–3,139 MB (`GPU allocated` 609–817 MB, 0 leaked pools). Alias region peaked at +3.50 GB (within the 4.38 GB iOS alias region; +2.76 GB during the 15 s startup address-region check).
- **Audio:** 16,000 callbacks in `.prev.log` (219 underruns during initial boot, 0 underruns across all 7 subsequent 2,000-callback windows / 14,000 callbacks).
- **Saves & controller:** 4 atomic save commits verified cleanly in `.prev.log`; game exposes controller styles `0x7` and IDs `0x101` (keyboard + controller supported).

## Files and shaders

- RomFS: 338 files, 0.42 GB (284 UnityFS `.bundle` files, 1 NRO plugin and 1 NRR under `.nrr/` and `Plugins/`).
- Shaders: 2,829 stages (1,299 vertex, 1,303 pixel, 196 compute, 31 geometry); all 2,829 built cleanly for Mac with 0 failures.
- Prewarm list: `pso_manifest.tsv` holds 333 deduplicated entries (225 `S`, 100 `R`, 8 `C`) recorded from Mac playtests.
- Installed `.app` boot check (`Core Keeper.app`, 1,000.6 MB, `codesign -v` verified, `DM_PRESENT_LINK=0` baked in via `--env-file`): prewarm archive (7.6 MB, 81 bases) opened in 6.8 ms; `pipeline prepare` finished all 333 lines (225 shaders, 100 render pipelines, 8 compute pipelines; 0 bases compiled, 81 from archive, 19 reused, 100 specializations) in 0.08 s before the first frame with **0 `[RED]` lines**.

## Mac routes

- Build with `scripts/build_ipa_from_nsp.py "<NSP folder>" -k <prod.keys> --platform mac-app` (pass `--env-file` with `DM_PRESENT_LINK=0` for ~30 ms enqueue-to-screen latency in windowed mode).
- Launch with `open --env DM_LAUNCHER=0 "<App>.app"` (or double-click in Finder). From the title screen, select Play to create or load a character and world; `Cmd+Q` exits cleanly when launched with `DM_LAUNCHER=0`.

## Found on this game

- [Slice copies between 3D and 2D textures](../../../docs/reference/rendering.md#slice-copies-between-3d-and-2d-textures).

## Open

- iOS / iPadOS build and on-device validation (no IPA built or tested yet).
- `scripts/regress.py check`, `smoke.tsv` / `validated.tsv`, and `make -C dm/gfx/tests GAME=010070201D1BA000 run` / `lint_c.py` for the `nvn_mtl.m` change before opening an upstream PR.
- Base game (`v0`) alone is not registered; packing it uses a derived profile.
- Long-session late-game biome exploration, boss fights, and multiplayer have not been tested yet.
