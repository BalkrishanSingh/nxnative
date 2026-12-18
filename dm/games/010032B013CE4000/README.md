# Razion EX (`010032B013CE4000`)

Razion EX runs on NVN and Nintendo SDK 10.8.2 (`NintendoSDK_NVN-10_8_2`, `NintendoSDK_libz-10_8_2`). The registered build combines the base game (`v0`) and update `1.0.3` (`v196608`). The standalone base version is untested.

Verified on macOS (`Razion EX.app`, 13,800 frames / ~3.8 min playtest with `DM_PRESENT_LINK=0`, `DM_FRAMEGEN=0`, `DM_PRESENT_SNAP=0`, `DM_FULLSCREEN=1`):
- Exited cleanly (`0`) with `0` `[RED]` warnings and `0` audio underruns across `46,000+` callbacks (`0.0 ms` zero-padded).
- Locked 60 fps (`p50 16.64–16.70 ms`, GPU `p50 0.71–1.40 ms`, `8` dropped frames total: `6` at boot, `1` at frame 600, `1` at frame 8400).
- Game enqueue-to-screen latency: `p50 27.0–28.8 ms` (`p95 27.9–29.8 ms` in steady play).
- Steady resident footprint: `788–814 MiB`.

## What it needs

- The NPDM declares no system resource (`sys_resource 0x0`), so virtual address memory is disabled as on Horizon.
- `subsdk0` (`GLSLC`) is present in ExeFS but not loaded; `main` does not import from it.
- All shaders live in `compiled/shaders/normal.shbin`, wrapped in two layers of a 12-byte little-endian header (`<III`: `uncomp_size`, `comp_size`, `align4(12 + comp_size)`) before an RFC 1950 zlib stream (with a 40-byte footer after the outer block). Unwrapping both layers yields a single GLSLC output with 2 shaders (1 vertex, 1 pixel).
- `shader_split.py` decodes this container via `sized_zlib`.
- `pso_manifest.tsv.gz` records the 2 render pipelines captured in the playtest.

## Found on this game

- `dm/gfx/tools/shader_split.py`: `sized_zlib` unwraps single- and multi-layer 12-byte sized zlib containers (self-validating length, alignment, `eof`, and no `unused_data`/`unconsumed_tail`), covered by `dm/tools/tests/test_split_sized_zlib.py`.

## Open

- Standalone base (`v0`) without update `1.0.3` is untested.
- iOS packaging and device playtest are untested.
