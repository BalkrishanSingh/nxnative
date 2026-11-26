# Kynseed (`0100783020A1A000`)

Update 1.0.0.55 (`v327680`), SDK 19.3.14. MonoGame for the Switch, as Stardew Valley ([0100E65002BB8000](../0100E65002BB8000/README.md)) and Celeste ([01002B30028F6000](../01002B30028F6000/README.md)): MonoGame's and the game's C# compiled to C++ by BRUTE into `main` (115.2 MB text, 55.6 MB rodata, 14.4 MB data, 1.8 MB bss); audio through the SDK audio renderer; NVN. Modules `main` and `sdk` only. No game-specific host or rewriter changes were needed for this profile.

## Status on the Mac

- Tested on an Apple M1 (8 GB RAM, macOS 26.6.2) as a standalone Mac app (`--platform mac-app`, 917.8 MB) with `DM_PRESENT_LINK=0` across a ~53 s boot/menu check (`2,700+` frames) and a ~10-minute gameplay run (`35,100+` frames across 117 300-frame windows: title, Slot 1 save load, world exploration, and autosave).
- **0 `[RED]` lines** across both runs, `stubs=0`.
- **60 fps:** `frame time p50 16.66–16.68 ms`, `p95 16.67–34.36 ms`, `GPU p50 0.98–7.86 ms` in the 10-minute run (`p50 16.67–16.71 ms`, `p95 16.75–34.25 ms`, `GPU p50 0.35–6.90 ms` in the 53 s run). In the 10-minute run, 106 of 117 windows had 0 dropped frames (11 windows had drops, including initial load, autosave writes, and 5 windows with first-time pipeline base compiles: 12 bases compiled / 6 draw waits; the 53 s boot/menu run had 350 drops across all 9 windows).
- **Present latency (`DM_PRESENT_LINK=0`):** `game enqueue to screen` `p50 30.3–32.7 ms`, `p95 30.6–49.5 ms` in the 10-minute run (`p50 31.3–49.0 ms`, `p95 32.0–49.4 ms` in the 53 s run).
- **Audio:** 116,000+ device callbacks in the 10-minute run with 0 underruns and `0.0 ms` zero-padded (`audren` render time mean `0.02–0.08 ms` per 5 ms frame budget; `0.05–0.09 ms` in the 53 s run).
- **Memory:** resident `2,364–2,659 MB` (peak footprint `2,660 MiB` at frame 600) and GPU allocated up to `1,787 MB` (`1,437–1,749 MB` in steady `memory up to frame` samples) over the 10-minute run, with `534 MB` of idle uploaded textures reclaimed automatically and 0 memory pressure warnings (`2,284–2,376 MB` resident, peak footprint `2,403 MiB` in the 53 s run).
- **Saves:** transactional saves work cleanly: `save:/Saves/_Achievements.json` reads cleanly, and 4 atomic save commits succeeded (`save:/Saves/Slot1_Autosave.xml`, `Slot1_Autosave.xml_wtime`, `save:/ConfigSetup.ini`, and `ConfigSetup.ini_wtime`).
- **Input:** DualShock 4 over Bluetooth verified as player 1 (`npad 0`) with motion and haptics. The game draws its own in-game on-screen keyboard rather than calling `nn::swkbd`.

## What it needs

The provisional profile's guesses held.

| Setting | Where | Why |
|---|---|---|
| `sys_resource 0x0` | [`game.tsv`](game.tsv) | the NPDM declares no system resource, so `IsVirtualAddressMemoryEnabled` is false, as on Horizon: no virtual address memory. The game sets a 3.14 GB heap |
| 4 GB layout: `mem_reserve 0x100000000`, `mem_alias 0x10000000`, `mem_stack 0x10000000`, `app_pool 0xCD500000` | `game.tsv` | 256 MB in front + 256 MB alias region + 256 MB stack region + 3.25 GB heap region |
| `shader_groups /Data/=data /Audio/=audio /Graphics/=graphics /Content/=content /PlaceholderGraphics/=placeholdergraph` | `game.tsv` | MonoGame effects in `Content/*.xnb` and `main`; see [Files and shaders](#files-and-shaders) |

## Files and shaders

- RomFS: 3,576 files (0.67 GB), including 42 `.xnb` files in `Content/`, 1,339 `.wav` files, and 263 `.png` files.
- **Current:** 101 shaders (58 pixel, 43 vertex), all 101 translated and compiled for the Mac: 64 in `main` (42 vertex, 22 pixel) and 37 in `Content/*.xnb` (36 pixel, 1 vertex).
- `pso_manifest.tsv` holds 42 prewarm entries (21 shaders, 21 render pipelines) recorded from `pso_user.tsv` across title, character creation, save load, world exploration, and autosave. Verified in a fresh `--platform mac-app` rebuild from this profile: `pipeline prepare` loaded all 42 lines (21 shaders, 21 render pipelines, 0 skipped, 0 missing keys) in `0.28 s` before the first frame with 0 `[RED]` lines.

## Mac routes

- Launch `Kynseed.app` (or run the `--platform mac` command with `DM_WINDOW=1 DM_AUDIO=1`; add `DM_PRESENT_LINK=0` for lower windowed input latency).
- The title screen appears after the opening logos (~5–10 s). From the main menu, press A on **Continue** / **Load** (or **New Game** for character creation and the intro) to enter gameplay in Quill.
- Press `Cmd+Q` to quit cleanly and flush the pipeline archive.

## Found on this game

- [Double-buffered acquire sync returned on a stale fence before the previous frame finished on the GPU](../../../docs/reference/frame-rate.md#double-buffered-acquire-sync-returned-on-a-stale-fence-before-the-previous-frame-finished-on-the-gpu) — fixed stretched terrain atlas tiles (`ser=418`, `2048×2048`) on first entry to new areas.

## Open

- **Windowed display-link queue latency:** during initial bring-up on the default windowed 60 Hz display link (prior to the retained `DM_PRESENT_LINK=0` logs), `present: game enqueue to screen` sat around ~98–99 ms before `DM_PRESENT_DRAIN` and late-latch engaged and lowered it to ~49.7 ms, making the in-game on-screen name-entry keyboard feel sluggish. Setting `DM_PRESENT_LINK=0` kept enqueue-to-screen latency at `30.3–32.7 ms` from boot.
- **iOS validation:** not yet built or tested on iPhone/iPad (IPA size and on-device memory footprint unverified).
- **Regression suite:** `scripts/regress.py check` not yet run on this profile.
