> **Ragdoll Archers is a [NumPlay](../../README.md) game that comes on its own.** Get `RagdollArchers.nwa` from the [latest release](https://github.com/Mason363/NumPlay/releases/latest).

<p align="center">
  <img src="src/icon.png" width="84" alt="Ragdoll Archers icon">
</p>

<h1 align="center">Ragdoll Archers</h1>

<p align="center">
  <b>Ragdoll archery duels on the NumWorks calculator.</b><br>
  Bots, bosses, 33 arrows, upgrades, PvP and two players on one keypad.
</p>

<p align="center">
  <a href="https://github.com/Mason363/NumPlay/releases/latest/download/RagdollArchers.nwa"><b>Download RagdollArchers.nwa</b></a>
  &nbsp;·&nbsp; <a href="#controls">Controls</a>
</p>

<p align="center">
  <img src="docs/clip.gif" width="640" alt="Ragdoll Archers: shooting a bot from the tower">
</p>

## Highlights

* **Real ragdolls:** Box2D bodies that stagger and fall off their blocks, with the original's sprites, shading, bows and helmets.
* **Bots and bosses:** bots on the original's block layouts, 60% of them in helmets, and a boss every 20 kills: Giant, Ballista, Knight, Tower, Shield and Snowman.
* **All 33 arrows:** Poison, Electro, Fire, Balloon, Shot and the rest up to Laser and Arrow Rain, unlocked by your best score.
* **Upgrades:** Armor, Health, Lives, Stamina, Stamina Refresh, Pull Speed, Damage and Arrow Slots, paid in skulls at the original's prices.
* **Apples:** red, yellow, green and the angel apple, thrown up for you to shoot.
* **Three modes:** 1 Player, PvP against the computer in all 5 arenas, and 2 Players on one keypad, versus or co-op.
* **The game's look:** its menu, settings, tower, HUD and Boncegro font.
* **Saved as you go:** Home saves and quits. Progress is kept in `ragdollarchers_saves.py`.

<table>
  <tr>
    <td align="center"><img src="docs/shot.png" width="390" alt="Shooting a bot"><br><sub>A hit, on the first bot</sub></td>
    <td align="center"><img src="docs/title.png" width="390" alt="The menu"><br><sub>The menu, over the live scene</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/upgrades.png" width="390" alt="Upgrades"><br><sub>Upgrades, paid in skulls</sub></td>
    <td align="center"><img src="docs/arrows.png" width="390" alt="Arrow cards"><br><sub>Arrow cards: equipped, open and locked</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/pvp.png" width="390" alt="PvP in the Windmill arena"><br><sub>PvP in the Windmill arena</sub></td>
    <td></td>
  </tr>
</table>

## How to play

Hold **OK** to draw the bow and release to shoot. Drawing and shooting cost stamina, which refills over time. Kill bots for skulls, then spend them on upgrades in the menu. Hit apples for health, stamina and lives.

In the menu, the arrows move between the tabs, the control area, the upgrades and the arrow cards. **OK** on the control area plays, on an upgrade buys it, and on an arrow card equips it.

## Controls

| Key | What it does |
| --- | --- |
| Up / Down | Aim |
| OK | Hold to draw, release to shoot |
| shift, alpha or 0 | Jump (5 stamina) |
| 1, 2, 3, toolbox | Switch arrow slot |
| Back | Settings and pause |
| Home | Save and quit |

With two players on one keypad, the left player aims with **x,n,t** and **ln**, shoots with **x²** and jumps with **shift**. The right player uses the arrows, **OK** and **0**.

## Good to know

* **PvP:** the original's online PvP is played here against the computer, or by two players on one calculator.
* **Left out:** sound, ads, the arrows you get for watching one, the season leaderboards and the Leaders screen.
* **The view:** the calculator's screen is narrower than the original's, so the camera keeps its height and shows a little less to the sides.

## Credits

Inspired by Ragdoll Archers by Ericetto, not affiliated with them. Go play the original, with sound and online PvP.

* Pictures, sprites and game data from Ragdoll Archers by Ericetto.
* Boncegro FF 4F font by Sergiy S. Tkachenko ([notice](../../LICENSES/Boncegro-FF-4F.txt)).
* Physics by [Box2D](https://box2d.org) 2.3.1 by Erin Catto (zlib license).

Made as part of NumPlay.

## License

The game's code is licensed under the GNU General Public License v3.0: see the `LICENSE` file at the root of the repository. The game's pictures and font keep their own terms (see Credits).
