> **Paper.io 2 is a [NumPlay](../../README.md) game that comes on its own.** Get `PaperIo2.nwa` from the [latest release](https://github.com/Mason363/NumPlay/releases/latest).

<p align="center">
  <img src="src/icon.png" width="84" alt="Paper.io 2 icon">
</p>

<h1 align="center">Paper.io 2</h1>

<p align="center">
  <b>Territory capture arena on the NumWorks calculator.</b><br>
  Smooth 360-degree trails, flood-fill land capture, 8 skins and circular minimap.
</p>

<p align="center">
  <a href="https://github.com/Mason363/NumPlay/releases/latest/download/PaperIo2.nwa"><b>Download PaperIo2.nwa</b></a>
  &nbsp;·&nbsp; <a href="#controls">Controls</a>
</p>

<p align="center">
  <img src="docs/clip.gif" width="640" alt="Paper.io 2 arena gameplay">
</p>

## Highlights

* **Loop and capture:** leave your base to draw a trail and close loops to capture territory with exterior flood-fill.
* **Cut rival trails** to eliminate bots and steal their land while guarding your own trail.
* **8 selectable color palettes and cube skins**, live top-5 leaderboard, circular territory minimap, and #1 crown.
* **Saved as you go:** Home saves best territory %, best kills, and selected skin.

<table>
  <tr>
    <td align="center"><img src="docs/shot.png" width="390" alt="Arena"><br><sub>Live arena</sub></td>
    <td align="center"><img src="docs/title.png" width="390" alt="Title screen"><br><sub>Title screen</sub></td>
  </tr>
</table>

## Controls

| Key | What it does |
| --- | --- |
| Arrows or 8 4 6 2 | Steer smoothly 360 degrees |
| Back | Pause |
| Home | Save and quit |

## Good to know

* **Avatars and pacing:** the logo, mascot, and crown come from the web game; the 8 color schemes, movement pace (11.25 trail widths/s, matching `unitSpeed = 90` at `trackWidth = 8` scaled to 6 px cells), and rotating 3D extruded block avatars match the web JS (`app-new-gm.js`) and are pre-rendered into packed 8-direction sprites.
* **Left out:** online play, extra modes, and sound.

## Credits

Inspired by Paper.io 2 by Voodoo, not affiliated with them.

* Logo, mascot and crown sprites come from Paper.io 2 web assets.

Made as part of NumPlay.

## License

The game's code is licensed under the GNU General Public License v3.0: see the `LICENSE` file at the root of the repository. The game's pictures keep their own terms (see Credits).
