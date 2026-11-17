# Cruis'n Blast (`0100B41013C82000`)

Update 1.07 (v131072) over the base game, SDK 10.4.1, NVN API 53.313. Unity 2019.4.18f1 IL2CPP on NVN, with FMOD audio and NintendoSDK_movie (`subsdk0`). Modules `main`, `subsdk0` and `sdk`. Plays on the Mac at 60 fps; a self-contained double-clickable Mac app is packed; iOS is untested.

## What it needs

| Setting | Where | Why |
|---|---|---|
| `sys_resource 0x1000000` | [`game.tsv`](game.tsv) | the NPDM declares 16 MB of system resource: virtual address memory |
| 5 GB guest layout: `mem_reserve 0x140000000`, `mem_alias 0x118000000`, `mem_stack 0x10000000` | `game.tsv` | virtual address space for the game and Unity's heap/allocators |
| `app_pool 0xCD500000` (3.21 GB) | `game.tsv` | sized from the survey's guess, standard for Unity on SDK 10 |
| `depth_mode zero` | `game.tsv` | the game calls `nvnDeviceSetDepthMode` with near = 0 |

No code of the game is cut: `main`, `subsdk0` and `sdk` take no cuts. The game requests present interval 1 (60 fps), matching host display pacing.

## Memory

- `nninitStartup` configures virtual address memory with `StandardAllocator` allocations.
- In its initial boot and frame loop, address regions reach alias +3.36 GB within the profile's 4.38 GB alias region.

## Files and shaders

- RomFS: 137 files, 3.51 GB (`RomFS.img`), with UnityFS asset bundles under `Data/`.
- 61,548 entries in `shader_map.tsv` (Unity runtime and compiled shaders).
- Pipeline archive (`applegpu_g13g.mtl4a` on M1, 198.3 MB) bundles all 33,858 shader bases compiled offline via `metal-tt`.

## Mac routes

- Build with `scripts/build_ipa_from_nsp.py <NSP folder> -k <prod.keys> --platform mac-app` to create `Cruis'n Blast.app`.
- The packed app displays its launcher settings window first; `--no-launcher` launches directly into the game.

## Testing

- 2026-11-17, Mac (M1, macOS 26.6): boot through `nnosInitialize`, `nnMain`, and into NVN swapchain presentation at 60 fps. The packed app (`Cruis'n Blast.app`, 8.7 GB) launches cleanly without errors or red lines in the log.
- Not tested: full gameplay progression across all tracks, saves/loading, motion controls, and iOS.

## Found on this game

- [Unsupported multisample sample counts clamped](../../../docs/reference/rendering.md#unsupported-multisample-sample-counts-clamped): vehicle selection preview cards rendered into an 8-sample RGBA8 target, clamped to 4 samples on Apple Silicon GPUs.
- [`nn::ngc` China-region profanity check and mask](../../../docs/reference/services.md#nnngc-china-region-profanity-check-and-mask): free functions connecting to `ngct:u`, handled in `hle_offline.c`.
- [Offline pipeline archive on a full disk](../../../docs/reference/shaders.md#offline-pipeline-archive-on-a-full-disk): 33,858 bases led to the disk space pre-check in `pso_offline.py`.
