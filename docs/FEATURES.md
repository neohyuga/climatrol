# Features

## A launcher that looks like the game

![The launcher](images/00-launcher.png)

Blue windows, the game's red cursor and yellow highlights, a pixel font, and an original scene of the Climatrol
tower over the battle grid. It works with a keyboard, a gamepad, a mouse or touch.

![The launcher's settings](images/00-launcher-settings.png)

## Widescreen, 16:9 or 21:9

Towns, the world maps and dungeons show more of the map, and nothing is stretched. Menus, cutscenes and the insides
of buildings keep the original width, and battles keep it too, with their background filling the sides.

![A town on Motavia in 21:9, with clouds overhead](images/01-widescreen-town-21x9.png)

![A dungeon in 21:9](images/02-widescreen-dungeon-21x9.png)

## Clouds over Motavia

Thin clouds drift overhead on Motavia, outside and in its towns. They pass over the map and the people, under the
game's windows, and dim with the light. They are made by the port, not taken from the game.

## Dungeon maps

**Map** in the field menu, or one button (the top face button on a pad, X on the Switch, M on a keyboard,
MAP on a touch screen), shows the floor you are on with a marker where you stand. Every floor of the dungeon
can be looked at. Stairs carry the same letter at both ends, and chests, doors, pits, harmful floor and the
story's finds are marked. The chests on a floor are numbered, and the panel beside the map lists what each
holds: opened chests always tell, unopened ones show "?" until you switch them on (the game's A button: Z on
a keyboard), which is remembered beside the save. Confirm zooms in, the directions move the zoomed map, the shoulder buttons
(Page Up and Page Down) change floor, and Cancel closes it. The music keeps playing while the map is up.

![The map of a dungeon floor, with the party, stairs, numbered chests and what they held](images/10-dungeon-map.png)

## Hours played and statistics

**Stats** in the field menu shows the time played, battles entered, won, retreated from and lost (game over),
steps and the meseta won in battle, for the game being played. Each save slot's details show its hours and
minutes. Counting starts with this version: older saves start from zero. The counts are kept beside the save
(`<save>.stats`), so a copied or imported save does not bring them. (The counts in this picture are sample data.)

![The Stats screen](images/11-stats.png)

## Save anywhere on the map

The field menu has six new entries: **Map**, **Bestiary**, **Stats**, **Music**, **Load** and, at the bottom, **Save**. The cursor wraps,
so Save is one press up from the top.

![The field menu with Map, Bestiary, Stats, Music, Load and Save](images/03-field-menu.png)

Save in a town, out in the field or deep in a dungeon, using the game's own save slots, and Continue puts the
party where it stood. (Not inside buildings, battles or scenes.)

![Saving inside a dungeon](images/04-save-in-dungeon.png)

## Play it your way

Press Start on the field for the Options window:

- **EXP** and **Meseta**: separate multipliers, 1x to 10x.
- **Encounters**: random battles at 0%, 25%, 50%, 100% or 200%. Story and boss battles are unchanged.
- **Walk Speed**, **Center View** and **Hit Flashes**.
- **Usable Gear**, **Item Info** and **Tech Info**, described below.
- Battle Speed, Message Speed and Damage Flash, from the retranslation.

![The Options window](images/05-options.png)

## Bestiary

Every enemy you have met, with its HP, Attack, Defense, Agility, EXP, Meseta and how many you have defeated.

![The Bestiary list](images/06-bestiary.png)

Press C to see the enemy, drawn from your own ROM; left and right play its attack and technique animations. (The counts in these two pictures are sample data.)

![An enemy picture in the Bestiary](images/07-bestiary-picture.png)

## Know what you are buying

Gear that would be an upgrade is shown in yellow, and items and techniques come with a short description.

![Yellow upgrades and an item description in the armor shop](images/08-shop-upgrades-descriptions.png)

## Battle backgrounds

Every place with random battles has its own scenery behind the fight, drawn for this port, in place of the empty
grid: both planets' open country, Uzo's shore, the sea passage, the ice crevice, the tubes, the buried city, the
towers, the dams, the labs, the satellite and the old places of Dezolis. It follows the game's flashes and fades.
The last battle keeps the game's own picture.

![A battle on the plains of Motavia](images/09-battle.png)

## Battle sprite detail

**Settings** in the launcher, **Battle sprite detail**: all eight of the party get more shading in battle, with
strands in their hair and light on armour, cloth and skin. It is worked out as the game runs from the colours
already on screen. It is off unless you turn it on.

![Both parties of four, each shown with the detail off and then on](images/12-battle-sprite-detail.png)

## Save slots that say more

With the cursor on a slot, a window shows when it was saved, where (the town or dungeon, and the floor) and
everyone in the party with their levels.

## No accidental exits

Esc, closing the window, F10, holding Start and the Switch's + and − ask before they drop a running game.

## A better game underneath

The game Climatrol runs is ExcalZ's English retranslation: a new script from the Japanese, proportional text,
full-length names, menus, shops and battle macros in the style of Phantasy Star IV, and damage pop-ups. It
includes FlamePurge's *Improvement*: bug fixes, faster walking and battles, and a **rebalance** of equipment,
shops and techniques. The rebalance is on, so the game does not play exactly like the 1989 release.

## And also

- **Fast forward** at 2x and 4x, while the music and sound effects keep their normal speed.
- **Your own music**. **Music** in the field menu changes the pack, or turns packs off, without leaving the game:
  the song carries on from the same time into it. The choice is the launcher's setting too.
- **Adding a pack** (desktop): **Add music from a file...** takes a `.zip`, `.7z`, `.rar` or one `.wav`, and
  **Add music from a folder...** takes a folder; `climatrol --convert-music PATH` does both from a terminal. The 23
  songs may be WAV, MP3, FLAC or Ogg Vorbis, matched by track number (1-23), song id (81-97) or title, with loop
  points from a `music.ini`, a `.cue` or the file's own loop. An archive holding only WAVs already named for their
  songs (by id, or by `music.ini`) is added as it is and may be partial. If anything is wrong it says what and
  changes nothing. On Android, **Add music from a file...** takes a `.wav` or a `.zip` of WAVs.
- **Gamepads**, keyboard, and on-screen touch controls on touchscreens (not on the Switch).
- Integer scaling and fullscreen.
