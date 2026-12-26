# Building from source

If you use an AI coding assistant, point it at this section.

**You need** your own dump of Phantasy Star II (USA, Europe), **Rev A** (786,432 bytes, SHA-1
`0711080e968490a6b8c5fafbb9db3e62ba597231`), and Linux with git, Python 3.11+, gcc, CMake, Ninja, zlib, liblzma and
SDL3 (with their headers) and Wine (the game's assembler is a Windows program). On Windows, WSL should work but has
not been tried. Windows and macOS builds have not been made or tested.

Clone with git; GitHub's "Source code" zip leaves out the submodule and will not build.

```
git clone --recursive https://github.com/neohyuga/climatrol.git
cd climatrol
git clone --depth 1 https://github.com/aaronsgiles/ymfm third_party/ymfm
git clone --depth 1 https://github.com/floooh/chips third_party/chips
git clone --depth 1 https://github.com/nothings/stb third_party/stb
git clone --depth 1 https://github.com/mackron/dr_libs third_party/dr_libs   # desktop: the music converter
git clone --depth 1 --branch v3.8.12 https://github.com/libarchive/libarchive third_party/libarchive   # the same

python3 tools/prepare_rom.py "path/to/your/dump.md"     # checks the dump, writes rom/climatrol.bin
python3 tools/build_edition.py                          # assembles the game this port runs
CLIM_EDITION=rt python3 tools/resolve.py                # finds its functions
CLIM_EDITION=rt python3 tools/emit.py                   # recompiles it to C
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
build/cmake/climatrol rom/climatrol.bin                 # play
```

The four steps above must come first for every target:

| Target | Then run | Also needs | Result |
|---|---|---|---|
| Linux AppImage | `bash packaging/build-appimage.sh` | curl | `dist/climatrol-x86_64.AppImage` |
| Switch | `bash packaging/build-switch.sh` | podman | `dist/climatrol.nro` |
| Android (arm64) | `bash packaging/build-apk.sh path/to/SDL3-3.4.22` | the SDL3 3.4.22 source, Android SDK and NDK, JDK 17 (see [Android](TECHNICAL.md#android)) | `dist/climatrol-arm64.apk` |

On the Switch, put your dump at `/switch/climatrol/climatrol.bin`. On Android, pick it in the launcher's
settings. Do not share the builds or the generated files: they contain the game's code.
