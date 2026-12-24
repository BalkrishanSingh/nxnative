# Deathsmiles II (`01009120119B4002`)

Program 2 of [Deathsmiles I・II](../01009120119B4000/README.md), update 1.0.5 (`v327680`). Its RomFS holds the Deathsmiles II assets (1.43 GB, including 3 `.nro` modules and 14 `.mp4` movies).

Tested directly on an Apple M1 Mac with `DM_PRESENT_LINK=0`, `DM_FRAMEGEN=0`, `DM_PRESENT_SNAP=0`, and audio enabled. All 168/168 Mac shader libraries built with zero failures, and the game boots to the snowy village title screen and system-file prompt cleanly with zero `[RED]` lines and `depth_mode gl` (`near=-w`). Startup with screenshot capture active logged frame time p50 21.71 ms (GPU p50 1.06 ms) and 29 transient audio underruns (75.2 ms zero-padded over 2,000 callbacks); normal play without PNG dumps and movie playback are untested. See the collection note for shared settings.
