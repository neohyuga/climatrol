# Climatrol

**Phantasy Star II**, running natively on Linux, Android and Nintendo Switch: in widescreen, with a new English
translation, and with the conveniences a 1989 game never had.

![A town in 21:9 widescreen](docs/images/01-widescreen-town-21x9.png)

This is a fan project, made so that I and others can enjoy a great game, and the hard work people have put into
translating and improving it, on more devices and with fewer limits than an emulator has. Most of what makes it
good is their work: see [Thank you](#thank-you).

It is a port of the Mega Drive / Genesis game (USA / Europe, Rev A, `GM 00005501-02`). The cartridge's 68000
code is statically recompiled from a byte-matching disassembly, and a small runtime supplies the hardware. You
bring your own dump: there is no ROM in this repository, and [no downloadable build](#why-there-are-no-downloads).

Named for the Climatrol, the weather-control machine of the Algo star system.

## Features

- **Widescreen**, 16:9 or 21:9, in towns, on the world maps and in dungeons, with nothing stretched.
- **Save and load anywhere on the map**, using the game's own save slots.
- **Options** for EXP and Meseta multipliers, encounter rate, walk speed and more.
- A **map** of every dungeon, floor by floor, with your position, the stairs and the chests, and what is in
  them: opened chests always tell, unopened ones once you switch that on.
- **Hours played** in each save's details, and a **Stats** screen: battles, steps and meseta won.
- A **Bestiary** of every enemy you have met, with its stats and animated pictures.
- **ExcalZ's English retranslation** with FlamePurge's *Improvement*, including its rebalance.
- **Battle backgrounds** for each kind of place, in place of the empty grid.
- **Clouds** drifting over Motavia, outside and in its towns.
- Optional **battle sprite detail**: more shading on the party as they fight.
- Highlighted gear upgrades and short item and technique descriptions.
- Fast forward, your own music, gamepads, keyboard and touch controls.

![The field menu with Map, Bestiary, Stats, Music, Load and Save](docs/images/03-field-menu.png)

See [all the features, with screenshots](docs/FEATURES.md).

## Build and play

You bring your own dump of Phantasy Star II (USA, Europe), Rev A, and build Climatrol yourself: on Linux, for
Linux, Android or Nintendo Switch. Follow [Building from source](docs/BUILDING.md).

## Why there are no downloads

A finished build of Climatrol is not just this project's code. Recompiling turns the game's own program into
part of the app, so an AppImage, APK or NRO contains SEGA's copyrighted game code. Sharing one would be sharing
the game. The disassembly it is built from was also shared for non-commercial use, without a licence that covers
redistributing builds.

So this repository holds only the tools and the port. You supply your own copy of the game and build it
yourself, and the result is for you. Please do not share your builds or the generated files.

## Thank you

Climatrol stands on years of work by people who did it for the love of this game. Thank you, all of you.

**The translation**

- **ExcalZ** (Excalibur_Z), for [ps2-retranslation](https://github.com/ExcalZ/ps2-retranslation). A new
  translation from the Japanese, a rebuilt text engine and modern menus, published as readable, buildable
  source under the MIT licence. It is the heart of this port, and the port would not be worth having without it.
  If you only want the translation on a cartridge or emulator, get
  [their patch](https://github.com/ExcalZ/ps2-retranslation/releases/latest).

**The improvements**

- **FlamePurge**, for *Phantasy Star II Improvement*
  ([romhacking.net hack 925](https://www.romhacking.net/hacks/925/)): a careful rebalance that gives forgotten
  characters, weapons and techniques their due, and a collection of the community's best fixes.
- **lory1990** (lory90, also the author of the disassembly below), for the bug fixes, fast walking, Silka's
  stealing change and the radar art.
- **veo**, for fast battles and no red flashes.
- **EvilJagaGenius**, for the centred field camera.
- **Fauntleroy**, for bringing back the unused Van Leader.

**The groundwork**

- **lory90** (lorenzo), for the Phantasy Star II disassembly, distributed by Phantasy Star Cave. Without it
  there would be nothing to translate, improve or recompile.
- **innocenthedgehog**, for [ps2disasm](https://github.com/innocenthedgehog/ps2disasm), another published
  disassembly of the game.
- **MotaviaWorks** (PsiLok), for [PSIVRecomp](https://github.com/MotaviaWorks/PSIVRecomp), the Phantasy Star IV
  recompilation this code started from: the recompiler, the 68000 core and the launcher. Its full history is
  preserved here.
- **carbiecarbie**, for [PSModern](https://github.com/carbiecarbie/psmodern), whose options and presentation
  informed this port.
- **bamalf**, whose [PSII Modernization Enhanced](https://github.com/bamalf/PSII-Modernization-Enhanced-ENG)
  inspired ideas such as yellow gear and in-game descriptions. Climatrol has its own implementation and text and
  includes nothing from that mod.

**The libraries**: [SDL](https://libsdl.org), Aaron Giles's [ymfm](https://github.com/aaronsgiles/ymfm), Andre
Weissflog's [chips](https://github.com/floooh/chips), Sean Barrett's [stb](https://github.com/nothings/stb), David Reid's
[dr_libs](https://github.com/mackron/dr_libs), [libarchive](https://libarchive.org), the Noto fonts, and libnx.

And **SEGA** and the team who made Phantasy Star II in 1989. If this sends even a few people back to Algo, or
helps show that the series is still loved, it has done its job.

Licence terms and notices are in [NOTICE.md](NOTICE.md). If you made something used here and want the credit
changed, or your work handled differently, please open an issue.

## More documentation

- [Features](docs/FEATURES.md): the full tour.
- [Building from source](docs/BUILDING.md): requirements, steps and packages.
- [Testing](docs/TESTERS.md): what has been tried on which device, and how to report a problem.
- [Technical notes](docs/TECHNICAL.md): the port, launcher, widescreen, Android and AppImage details.
- [PSIV Recomp](docs/PSIV_RECOMP.md): the upstream README this project started from, and the repository layout.

## License

Climatrol is based on PSIV Recomp, Copyright (C) 2026 MotaviaWorks, with later changes
Copyright (C) 2026 neohyuga. It is free software under the
[GNU General Public License v3.0](LICENSE). It contains no ROM or game data
files (the screenshots show the game, which is SEGA's). Phantasy Star is a trademark of SEGA, this is an unofficial fan project not
affiliated with or endorsed by SEGA, and players supply their own ROM.

The libraries it builds with keep their own licences (copies ship in each
package's `LICENSES` folder): SDL3 (zlib), ymfm (BSD-3-Clause), floooh's
`z80.h` (zlib), stb_truetype and stb_vorbis (MIT / public domain), dr_libs (public domain / MIT-0), libarchive
(BSD) and Noto Sans (SIL OFL 1.1).
