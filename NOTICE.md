# Credits and third-party notices

Climatrol is GPL-3.0 (`LICENSE`). It contains no ROM. A build also contains the following work.

## The game it runs

- **English retranslation: ExcalZ** (Excalibur_Z),
  [ps2-retranslation](https://github.com/ExcalZ/ps2-retranslation). The script, the fonts and text engine,
  the menus and the other changes compiled into the port. MIT, reproduced below.
- **Improvements: FlamePurge**, *Phantasy Star II Improvement* v4.5, as read back into ExcalZ's source and
  used with credit at FlamePurge's invitation: the rebalance; lory1990's bug fixes, fast walking, Silka's
  stealing change and radar art; veo's fast battles and no red flashes; Fauntleroy's Van Leader.
- **Centred field camera:** EvilJagaGenius.
- **Phantasy Star II disassembly:** lory90 (lorenzo), distributed by Phantasy Star Cave, under the author's
  own terms (`PSII_Disasm/README.txt` in the submodule): informational use, no commercial use.
- The save-anywhere "Save" row and the "Bestiary" in the field menu are this port's own changes to that source.

## Libraries and fonts

- SDL3 (zlib); on Switch, SDL2 (zlib) and libnx (ISC)
- ymfm, Aaron Giles (BSD-3-Clause)
- chips `z80.h`, Andre Weissflog (zlib)
- stb_truetype, Sean Barrett (MIT / public domain)
- stb_vorbis, Sean Barrett (MIT / public domain), in the desktop build's music converter
- dr_wav, dr_mp3 and dr_flac, David Reid (public domain / MIT-0), in the same
- libarchive, Tim Kientzle and others (BSD, below), in the same, to unpack zip, 7z and rar
- liblzma, from XZ Utils (0BSD), used by libarchive
- Noto Sans, the Noto Project Authors (SIL OFL 1.1, `res/fonts/OFL.txt`)

The port started from PSIVRecomp by MotaviaWorks; see `README.md`.

## ExcalZ, ps2-retranslation

```
MIT License

Copyright (c) 2026 Excalibur_Z

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## libarchive

Its files carry their authors' own copyright lines, under these terms (from its `COPYING`):

```
Copyright (c) 2003-2018 <author(s)>
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer
   in this position and unchanged.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE AUTHOR(S) ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHOR(S) BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
