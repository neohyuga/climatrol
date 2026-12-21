# Handoff: Switch .nro for psii-recomp

Goal: build `psii.nro` (devkitA64 + libnx) so the owner can test on a Switch 1 at 60 fps.
Do NOT edit the existing Linux/Android targets; add a Switch-only path.

## State
- Repo `src/`, HEAD `3ba7452` (stage 11 committed, not pushed). APK and AppImage in `src/dist/` rebuilt from it.
- Owner will exit the distrobox (`grok-box`, Arch, has no podman) and rerun `claude` on the HOST, where podman works.
- Nothing for Switch has been written yet. devkitPro is not installed anywhere; no image pulled.

## Findings
- Reference: `~/Development/active-projects/psmodern` commit `14e9943` did this for PSModern, and it ran at 60 fps on hardware. Copy its layout:
  - `tools/build-switch.sh`: `podman run --rm -v "$PWD":/src:Z -w /src docker.io/devkitpro/devkita64 bash -c 'cmake -S . -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake ...'`
  - CMake `if(NINTENDO_SWITCH)` block: static platform lib, `nacptool --create` + `elf2nro` post-build, links `SDL2::SDL2 ... nx`.
  - `src/app/platform_switch.cpp` (84 lines): root `/switch/<name>/` on sdmc, ROM auto-registration instead of a file dialog, `socketInitializeDefault` + `nxlinkStdio` for `nxlink -s`, and a `userAppExit` that closes the stdio sockets before `socketExit` (otherwise hbmenu crashes). Also + and - held 1 s exits to hbmenu.
- PSModern used SDL2 (devkitPro `switch-sdl2`). psii-recomp uses SDL3 (`third_party/SDL3-3.4.22`, ~150 SDL3 symbols across `psii/platform_sdl.c`, `launcher.c`, `modern_draw.c`, `uifont.c`).
- SDL3's Switch port exists but is NDA-gated, not public (https://wiki.libsdl.org/SDL3/README-switch). No public `switch-sdl3` devkitPro package was found; verify with `dkp-pacman -Ss sdl3` inside the container to be sure.
- Speed: headless desktop run was ~0.9 ms/frame (3000 frames in 2.77 s). A57 estimate 5-7 ms vs 16.7 ms budget. Unmeasured on hardware.

## Plan
1. Inside the devkita64 container run `dkp-pacman -Ss sdl3`. If found, use it. Otherwise:
2. Write a Switch-only SDL3->SDL2 shim header (e.g. `psii/sdl3_on_sdl2.h`) mapping the used calls: `SDL_RenderTexture`->`SDL_RenderCopyF`, `SDL_CreateSurface`, `SDL_OpenAudioDeviceStream`/`SDL_PutAudioStreamData` (use a queued device or callback), `SDL_Gamepad*`->`SDL_GameController*`, events (`SDL_EVENT_*` -> `SDL_*`), `SDL_GetKeyboardState`, `SDL_SetRenderVSync`, logical presentation, `SDL_DelayPrecise`, `SDL_RenderDebugText`. Dialog and Android APIs are stubbed out. Alternative: skip SDL and write a libnx backend (framebuffer, hid, audout).
3. `psii/platform_switch.c`: ROM at `sdmc:/switch/psii/psii.bin` (no bundled ROM), saves and mods beside it, nxlink stdio, + and - exit. Launcher needs d-pad navigation and a Back button (no mouse).
4. Add `packaging/build-switch.sh` and the `NINTENDO_SWITCH` CMake block. The generated C is `build/gen/psii_*.c`; the container needs only zlib and the portlibs.
5. Build `psii.nro`, copy to `src/dist/`, send with `nxlink`. Owner tests on the Switch and reports.

## Rules
- Do not commit ROMs, saves or the generated C. Commit message ends with the Co-Authored-By line from the session reminder.
- Image pull is about 1 GB; the owner approved the idea of using podman, but tell them before pulling.
