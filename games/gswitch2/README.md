> **G-Switch 2 is a [NumPlay](../../README.md) game that comes on its own** (and can be added to a custom NumPlay in NumPlay Studio). Get `GSwitch2.nwa` from the [latest release](https://github.com/Mason363/NumPlay/releases/latest).

<p align="center">
  <img src="src/icon.png" width="84" alt="G-Switch 2 icon">
</p>

<h1 align="center">G-Switch 2</h1>

<p align="center">
  <b>Flip gravity at full speed across floors, ceilings, walls and curved tracks, on the NumWorks calculator.</b><br>
  Story mode, Endless mode and 2 to 8 player local Multiplayer.
</p>

<p align="center">
  <a href="https://github.com/Mason363/NumPlay/releases/latest/download/GSwitch2.nwa"><b>Download GSwitch2.nwa</b></a>
  &nbsp;·&nbsp; <a href="#controls">Controls</a>
</p>

<p align="center">
  <img src="../../docs/media/gallery/gswitch2.gif" width="640" alt="G-Switch 2 on NumWorks: the title wheel, then Story Level 1 flipping gravity past barriers">
</p>

## Highlights

* **All 3 Story levels (30 checkpoints):** every tile, curved quarter-circle track, speed pad, direction inverter, secret orb and ending dialog from the original game.
* **Endless mode:** all 63 chunks stitched dynamically in a bounded ring buffer with zero heap allocation and saved high scores.
* **2–8 player Multiplayer:** all 6 tournament rounds with Human and CPU slots, rebindable keys across the NumWorks keypad, player stacking and rankings.
* **8 unlockable runners:** collect the 7 hidden secret orbs across Story and Endless modes to unlock characters.
* **Fast on every NumWorks:** fixed 60 Hz catch-up physics, 10-band (`320×24`) RGB565 renderer, `~482 KB` flash and `~54 KB` RAM (fits N0110, N0115, N0120, custom Epsilon and Upsilon).
* **Saves:** progress, best times, Endless high score, unlocked characters and Multiplayer key bindings save to `gswitch2.sav` and are mirrored in `gswitch2_saves.py` so installing the app again doesn't erase them.

## Controls

| Key | What it does |
| --- | --- |
| **Arrows** | Navigate menus, switch unlocked characters on the title screen |
| **OK** or **EXE** | Confirm in menus; flip gravity in 1P gameplay |
| **Arrows**, **Shift** or **Alpha** | Flip gravity in 1P gameplay |
| **Shift**, **EXE**, **Left**, **Right**, **7**, **9**, **0**, **⌫** | Default 8-player Multiplayer flip keys (rebindable in the lobby) |
| **Back** | Pause (or go back in menus; leave main menu) |
| **Home** or **On/Off** | Save and quit |

## Building & Testing

```bash
make -C games/gswitch2 build check NWLINK=nwlink
make -C games/gswitch2 host test
```

## Credits

Based on **G-Switch 2** by Vasco Freitas (Serius Games), with artwork by Frederico Martins. Unofficial fan port under NumPlay's [GPL-3.0 license](../../LICENSE); not affiliated with Vasco Freitas, Serius Games or NumWorks.
