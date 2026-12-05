# Tape to Tape (`0100D830204E0000`)

Switch update 1.0.2 (`v131072`) over the base NSP uses Unity 6000.0.79f1 IL2CPP, FMOD and NVN 55.15 from Nintendo SDK 21.4.11. The [profile](game.tsv) loads `main`, `subsdk0` (NintendoSDK_movie) and `sdk`.

## Build and boot

The Mac build compiled all 10,165 shader stages (72 compute, 1 geometry, 5,048 pixel, 5,044 vertex): 10,154 from Unity assets under `Data` and 11 GLSLC stages in `main`, producing 5,041 variation pairs (+ 9 cover) and a 270.5 MB Metal 4 pipeline archive (`applegpu_g13g`). The game selects near-zero NVN depth (`nvnDeviceSetDepthMode` with `near = 0`), which `depth_mode zero` matches for pipeline prebuilds.

In the initial 15-second `nnMain` region check, alias mappings reached `+1.70 GB`. During a 24.7-minute Mac gameplay session, live mapped alias memory peaked at 2.26 GB (within the 3.21 GB application pool), while the alias virtual-address high-water mark reached `+4.51 GB`, exceeding the provisional 4.375 GiB (`0x118000000`) alias region. The profile raises `mem_alias` to 8 GiB (`0x200000000`, `mem_reserve 0x228000000`) so longer sessions have headroom on iOS as well.

## Mac testing

On 2026-12-05, a full Mac app build ran for 88,373 frames (~24.7 minutes of gameplay) on an Apple M1 (8 GB) with macOS 26.6.2 (25G83) and Xcode 27.2 (27B52) at 1920×1080:

- **Frame rate and pacing:** Locked **60.0 FPS** (`frame time p50 16.65–16.67 ms`, `p95 16.80–17.07 ms`, `GPU p50 1.45–4.06 ms`, `submit+present p50 0.21–0.38 ms`, CPU ~29–33% of one core).
- **Stability:** Zero `[RED]` lines, zero unimplemented calls, zero crashes and zero memory pressure events.
- **Memory:** Resident memory peaked at 3,183 MB (1,611 MB GPU allocated) and reclaimed cleanly to 2,715 MB (1,056 MB GPU allocated, `freed but alive 0`).
- **Subsystems:** FMOD stereo audio (44.1 kHz), `NintendoSDK_movie` 1080p video decoding, DualShock 4 Bluetooth controller input with gyro and haptics, and transactional saves (`tapetotape:`) all worked cleanly.

The standalone base version (`v0`, 1.0.0) and iOS remain untested.

## Running on the Mac

Pack with `--platform mac-app` via the [NSP build script](../../../scripts/build_ipa_from_nsp.py) and open `Tape to Tape.app`.
