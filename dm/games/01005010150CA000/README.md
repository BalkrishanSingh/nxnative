# Vagante (`01005010150CA000`)

The [profile](game.tsv) selects the Switch update 1.0.2 (`v131072`). It runs Nuke Nine's custom C++ engine with Nintendo SDK 11.4.3, NVN graphics (API 55.15, near=0 depth mode) and `nn::audio` AudioRenderer (8-channel sink). It loads `main` and `sdk`. The rewriter uses its shared rules without per-build cuts.

## Shaders

`main` embeds 4 GLSLC compiler outputs (`0x19866891` magic): 1 vertex shader and 3 pixel shaders. `shader_split.py` extracts all 4 stages directly from `main`, and `dmsh_build.py` translates and compiles every stage cleanly with 0 failures and 0 unbounded `c1` shaders.

## Address space

The NPDM declares 0 MB of system resource (`IsVirtualAddressMemoryEnabled` is false), and `main` has 563.4 MiB of `.bss`. The 4 GiB layout (`mem_reserve 0xe0000000`, 2.75 GiB heap region) satisfies the 2.59 GiB startup heap request. Across a 25-minute Mac gameplay session (89,480 frames), memory stayed flat from frame 1,500 (1,641 MB resident, 408 MB GPU allocated) to frame 89,100 (1,646 MB resident, 393 MB GPU allocated), with 0 leaked pools and 0 dangling finalized textures.

## Found on this game

- [nnMain reads argc and argv from x0 and x1](../../../docs/reference/services.md#nnmain-reads-argc-and-argv-from-x0-and-x1): `main+0x31d8a0` saves `w0` as `argc` and `x1` as `argv` and parses `--generate-vra` when `argc >= 2`. Calling `nnMain` as a 0-argument function left `req("nnMain")` in `x0` and crashed in `sdk` `strlen` (`sdk+0x55f86c`). Fixed generally in `dm/host/main.c` by passing `(g_argc, g_argv)`.

## Mac gameplay test

Playtested for 25 minutes (89,480 frames) in the packaged Mac app on Apple M1 with macOS 26.6.2 (25G83) and Xcode 27.2 (27B52) at 1920×1080:

- **Frame pacing & GPU:** 59.6–60.0 fps (`p50` frame time 16.67 ms, `p95` 17.0 ms, `GPU p50` 2.7–3.5 ms, CPU 27–31% of one core, 0 real-time thread demotions).
- **Audio:** 298,000 `AudioRenderer` device callbacks with 0 underruns and 0.0 ms zero-padded (`audren` mean 0.05 ms, max 0.12 ms).
- **Saves & stability:** 10 atomic save commits (20 writes), 0 `[RED]` diagnostics, 0 unimplemented stubs, and clean exit (`0`). Opening online/NEX multiplayer (`p2p_list`) shows expected error `2162-0001` and returns cleanly to the menu.
- **Open:** iOS build/device validation, online/LAN multiplayer, and the standalone base build (`v0`).
