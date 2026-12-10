<div align="center">

# GoldenEye 007 for PS5

A PlayStation 5 homebrew port of **GoldenEye 007**, the unreleased Xbox 360 (XBLA) remaster.<br>
Based on [CaiusCodes' GoldenEye 007 XBLA PC Recomp](https://github.com/CaiusCodes/GoldenEye-007-XBLA-PC-Recomp):
this repository is that project, made to run on the PS5. For Windows or Linux, use the original.

<em>Requires your own copy of GoldenEye 007 XBLA. No game files are included or downloaded.</em>

</div>

## Status

**Tested on a base PS5: a steady 60 FPS** (a short stutter now and then), the remastered and the
original graphics (switch with R1) both drawn correctly.

| | |
|---|---|
| Single player | works |
| Split-screen | untested |
| Settings menu (Options + touchpad) | new, see below |
| LAN / System Link, online | off for now |
| Known issues | the gold ring in the first GoldenEye logo shows grey |

## Playing

1. Build the app folder `PPSA58410` (below), or get it from someone who built it from **their own** copy.
2. Copy the whole folder to your PS5 (e.g. by FTP) and start it with your homebrew launcher.

Saves, the log and `ge.toml` (settings) are written to the app folder.

### Controls

The game's own controls, on the DualSense: Cross = A, Circle = B, Square = X, Triangle = Y,
L1/R1 = LB/RB, L2/R2 = LT/RT, Options = Start, touchpad click = Back (objectives / scores).

**Options + touchpad** opens the settings menu and pauses the game:

| Page | |
|---|---|
| CONTROLS | modern stick look, look and aim speed, deadzones, weapon sway, camera bob, crosshair |
| VIDEO | screen ratio, upscaling (FSR), texture filtering, anti-aliasing, FPS counter |
| PICTURE | brightness, contrast, saturation, colour temperature, gamma, vignette, scanlines |
| BUTTONS | put any action on any button |
| SYSTEM | resume, quit |

L1/R1 change the page, up/down/left/right choose and change, Cross selects, Circle closes (and saves).

## Building it yourself

You need your own **GoldenEye 007 XBLA package**: the file `30BA9271...` (about 740 MB) from your
Xbox 360's `Content/0000000000000000/584108A9/000D0000/` folder. It is only read.

### With Docker (Linux, macOS, Windows with WSL)

```bash
git clone https://github.com/hoaxxn/GoldenEye-007-PS5.git
cd GoldenEye-007-PS5
ps5/tools/docker_build.sh /path/to/30BA9271...
```

The app folder ends up in `ps5/out/PPSA58410`. The first build sets up the PS5 toolchain and takes
about an hour (longer on Apple Silicon); later builds take minutes. Give Docker 8 GB of memory or more.

### On Ubuntu 24.04 (x86-64)

Install what [ps5/docker/Dockerfile](ps5/docker/Dockerfile) installs, then:

```bash
ps5/tools/build_ps5.sh /path/to/30BA9271...
```

Output: `~/ge-ps5/ws/ps5/out/dist/PPSA58410`.

### Your own cover

Put any picture at `ps5/art/local/cover.png` (or `.jpg`) before building: it becomes the home-screen
icon and background. Without one, a plain "GE 007" picture is used.

How the port works (the ReXGlue PS5 runtime, what changed for the PS5) is in [ps5/README.md](ps5/README.md).

## Credits

- [CaiusCodes](https://github.com/CaiusCodes/GoldenEye-007-XBLA-PC-Recomp) – the GoldenEye 007 XBLA PC Recomp this port is built from, and everyone credited there ([SunJaycy](https://github.com/SunJaycy/GoldenEye-Recomp), [mrfox-1](https://github.com/mrfox-1/GoldenEye-Recomp-Watch-Music-Fix), BeanTools Community Edition).
- [elripalda](https://github.com/elripalda) – the ReXGlue PS5 runtime.
- [Nazky](https://github.com/Nazky) and [mihawk-99](https://github.com/mihawk-99) – the PS5 toolchain, RADV for the PS5.
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) by Tom Clay and contributors, with code derived from [Xenia](https://xenia.jp).

The project's own game-port code is released under [The Unlicense](LICENSE), and the community fixes under the [MIT licence](LICENSE-community-fixes-MIT.txt). The launcher includes GPL-3.0 components derived from [Velocity](https://github.com/hetelek/Velocity), and third-party dependencies keep their own licences; see [packaging/licenses](packaging/licenses) and [packaging/licenses-native](packaging/licenses-native).

---

*GoldenEye 007, James Bond and Xbox are trademarks or property of their respective owners. This is an independent fan project and is not affiliated with or endorsed by the rights holders.*
