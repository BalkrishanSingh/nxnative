# Deathsmiles I (`01009120119B4001`)

Program 1 of [Deathsmiles I・II](../01009120119B4000/README.md), update 1.0.5 (`v327680`). Its RomFS holds the Deathsmiles I assets (1.84 GB, including 10 `.nro` modules).

Tested directly on an Apple M1 Mac with `DM_PRESENT_LINK=0`, `DM_FRAMEGEN=0`, `DM_PRESENT_SNAP=0`, and audio enabled. All 168/168 Mac shader libraries built with zero failures, and the game boots to the Deathsmiles title screen and system-data prompt cleanly with zero `[RED]` lines and `depth_mode gl` (`near=-w`). Frame pacing at the title screen was p50 16.67 ms (GPU p50 1.35 ms). Startup with screenshot capture active logged 40 transient audio underruns (100.2 ms zero-padded over 2,000 callbacks); normal play without PNG dumps is untested. See the collection note for shared settings.
