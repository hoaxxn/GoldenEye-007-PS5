<div align="center">

# GoldenEye 007: XBLA Remaster for PS5

A native PlayStation 5 homebrew port of **GoldenEye 007: XBLA Remaster**, the unreleased Xbox 360
(XBLA) remaster, statically recompiled, with the original N64 graphics one button away (R1).<br>
Not to be confused with N64-based GoldenEye ports: this one is the Xbox 360 remaster and needs its XBLA package.<br>
Based on [CaiusCodes' GoldenEye 007 XBLA PC Recomp](https://github.com/CaiusCodes/GoldenEye-007-XBLA-PC-Recomp):
this repository is that project, made to run on the PS5. For Windows or Linux, use the original.

<em>Requires a jailbroken PS5 that runs homebrew, and your own copy of GoldenEye 007 XBLA.<br>
No game files are included or downloaded.</em>

</div>

<p align="center">
  <img src="docs/screenshots/dam-overlook.jpg" width="49%" alt="Dam, remastered graphics">
  <img src="docs/screenshots/guard.jpg" width="49%" alt="A guard up close, remastered graphics">
</p>
<p align="center">
  <img src="docs/screenshots/dam-remaster.jpg" width="49%" alt="The dam's guard tower in the remastered graphics">
  <img src="docs/screenshots/dam-classic.jpg" width="49%" alt="The same spot in the original N64 graphics">
  <br><em>The same spot, remastered and original graphics: R1 switches between them at any time.</em>
</p>
<p align="center">
  <img src="docs/screenshots/menu-controls.jpg" width="49%" alt="The settings menu, CONTROLS page">
  <img src="docs/screenshots/menu-buttons.jpg" width="49%" alt="The settings menu, BUTTONS page with DualSense buttons">
  <br><em>Options + touchpad opens the settings menu. All screenshots taken on a base PS5.</em>
</p>

## Status

**Tested on a base PS5: a steady 60 FPS**, the remastered and the original graphics (switch with
R1) both drawn correctly. The first time a place is seen it can stutter briefly while its shaders
are compiled ([details](#shaders-and-the-first-stutters)); a few short hitches (a single late
frame) can still happen at some spots after that, at any resolution.
**1440p is the default and the recommended setting:** the game's graphics hardly gain from 4K,
which costs frames in busy scenes and makes the first-time stutters stronger.

| | |
|---|---|
| Single player | works |
| Split-screen multiplayer (one console) | works: tested with a DualSense and an Xbox controller\* connected to the PS5 |
| Settings menu (Options + touchpad) | works |
| System Link (LAN, PS5 to PS5) | creating a match works (it waits for players); a match between two consoles is untested |
| System Link with the PC version | not yet (the PS5 can't use the game's ports 1000/1001, so it uses 41000/41001) |
| Known issues | short stutters the first time a place is seen (see below) |

\* An Xbox controller on the PS5 via [ghostcontrol-8bitdo](https://github.com/kh-mitya/ghostcontrol-8bitdo).

## Playing

You need a **jailbroken PS5** that can run homebrew (a homebrew launcher, FTP access to the
console). This port does not run on a PS5 without a jailbreak.

1. Build the app yourself from **your own** GoldenEye 007 XBLA package (below).
2. Copy the folder `PPSA58410` to your PS5 (e.g. by FTP) and start it with your homebrew launcher,
   or, if you built the single file `PPSA58410.ffpkg`, put that where ShadowMountPlus mounts it.

**Updating:** copy the new folder over the old one; your settings (`ge.toml`), saves and shader
cache (`userdata/`) stay. The PS5 keeps the tile's name and picture from when the app was
registered: if those changed, remove the tile and register the app again with your homebrew tool
(back up `ge.toml` and `userdata/` first, some tools delete the folder with the tile).

### Shaders and the first stutters

The Xbox 360 game builds its graphics shaders as it meets them, so the first time you see a place
or an effect the game may stutter for a moment (a short drop in frame rate) while the PS5 compiles
it. Every compiled shader is kept (`userdata/cache`) and compiled again at the next start, before
the game runs ("Preparing shaders"): a place stutters only the first time, and the cache survives
rebuilds and updates.

Compiling everything in advance is not possible: which shaders a place needs, and in which
combination with the game's render settings, only shows when the game draws it. Nothing can list
them beforehand, and a cache can't be shipped, as it is made from the game's own data. So the first
time through each level costs a few hitches; after that it plays smoothly.

VIDEO > **New Shaders** chooses what happens meanwhile: **Wait** (default) holds the picture until
the shader is ready (a short hitch); **Keep Moving** keeps the picture going, and what the new
shader draws appears a moment later.

Saves, the log (`logs/`) and `ge.toml` (settings) are written to the app folder; when the app is a
read-only `.ffpkg`, to `/data/GoldenEye007` instead.

### Controls

The game's own controls, on the DualSense: Cross = A, Circle = B, Square = X, Triangle = Y,
L1/R1 = LB/RB, L2/R2 = LT/RT, Options = Start, touchpad click = Back (objectives / scores).

**Gyro aiming:** turn and tilt the DualSense to aim, on top of the right stick. Off by default;
switch it on in the settings menu (MOTION): **While Aiming** (only while Aim, L2, or Precise Aim,
L1, is held: the stick moves Bond, the controller fine-tunes the shot) or **Always**. Speed and
up/down direction can be set there too. **Vibration** is on by default (MOTION), with its own
strength for your shots (while Fire is held, 10% by default) and for getting hit (100%); while the
controller shakes, the gyro ignores the shake.

### Settings menu: Options + touchpad

Press **Options and the touchpad together** at any time: the game pauses and the settings folder
opens. L1/R1 turn the page, the d-pad (or left stick) chooses and changes, Cross selects, Circle
closes it again and saves.

| Page | |
|---|---|
| CONTROLS | modern stick look, look and aim speed, deadzones, weapon sway, camera bob, crosshair |
| MOTION | vibration (on by default) and its strength for your own shots (10%) and for getting hit (100%), gyro aiming (off, while aiming with L2 or L1, always), gyro speed |
| VIDEO | resolution (720p, 1440p by default, 4K), screen ratio, upscaling (FSR), texture filtering, anti-aliasing, new shaders (wait or keep moving), FPS counter |
| PICTURE | brightness, contrast, saturation, colour temperature, gamma, vignette, scanlines |
| BUTTONS | put any action on any button, shown with the DualSense's buttons |
| EXTRAS | unlock everything (missions, 007 mode, all cheats), N64-style details, resume, restart, quit |

**Resolution:** 1440p (the default) is the recommended setting. The game's graphics are simple
enough that 720p, 1440p and 4K look hardly any different on the TV (FSR scales the picture up
either way). 4K costs frames in busy scenes and makes the first-time stutters clearly stronger;
720p and 1440p run about the same.

Settings that only apply after a restart say **RESTART REQUIRED** next to them once changed:
EXTRAS > **Restart Game** saves them and starts the game again. Return to Arcade in the game's menu
and Quit Game go back to the PS5 home screen.

## Building it yourself

You need your own **GoldenEye 007 XBLA package**: the file `30BA9271...` (about 740 MB) from your
Xbox 360's `Content/0000000000000000/584108A9/000D0000/` folder. It is only read.

```bash
git clone https://github.com/hoaxxn/GoldenEye-007-PS5.git
cd GoldenEye-007-PS5
cp /path/to/30BA9271... xbla/
./build.sh
```

That's all: `build.sh` finds the package in `xbla/` (or takes its path: `./build.sh /path/to/30BA9271...`),
builds it and puts the app folder in `ps5/out/PPSA58410`.

**With Docker** (Linux, macOS, Windows with WSL; give Docker 8 GB of memory or more), the default:
the build runs in the ready-made builder image `ghcr.io/hoaxxn/goldeneye-007-ps5-builder`
(a one-time download of a few GB), which already has the PS5 toolchain and the patched ReXGlue SDK.
It holds no game files: GitHub builds it from this repository
([.github/workflows/builder-image.yml](.github/workflows/builder-image.yml)), and only the game
itself is translated and compiled on your machine, from your package. That takes about 15 to 30
minutes the first time (longer on Apple Silicon), later builds a few minutes.

**Using the image by hand** (what `build.sh` does for you): from the cloned repository, with your
package in `xbla/`:

```bash
docker pull --platform linux/amd64 ghcr.io/hoaxxn/goldeneye-007-ps5-builder:latest
mkdir -p ps5/out
docker run --rm --platform linux/amd64 \
  -v "$PWD":/src:ro -v "$PWD/xbla":/xbla:ro -v ge-ps5-work:/home/builder/ge-ps5 -v "$PWD/ps5/out":/out \
  ghcr.io/hoaxxn/goldeneye-007-ps5-builder:latest bash -c '
    sudo chown builder: /home/builder/ge-ps5 /out
    bash /src/ps5/tools/build_ps5.sh /xbla/30BA9271*
    cp -a ~/ge-ps5/ws/ps5/out/dist/PPSA58410 /out/'
```

The app folder is then in `ps5/out/PPSA58410`. `latest` fits the newest version of this repository;
for an older checkout, `build.sh` picks the matching tag (`sdk-...`) by itself.

**A fixed version:** each [release](https://github.com/hoaxxn/GoldenEye-007-PS5/releases) is a tag
(e.g. `ps5-v0.9`). To build exactly that version, clone it with
`git clone --branch ps5-v0.9 https://github.com/hoaxxn/GoldenEye-007-PS5.git`; its builder image is
tagged the same (`ghcr.io/hoaxxn/goldeneye-007-ps5-builder:ps5-v0.9`). Releases hold no app and no
game files, only the source: you build them with your own package as above.

**Without the ready-made image** (you'd rather build every part yourself):

- `GE_LOCAL_IMAGE=1 ./build.sh` builds the same image locally from
  [ps5/docker/Dockerfile](ps5/docker/Dockerfile) (about an hour, once).
- On Ubuntu 24.04 x86-64 with the tools of [ps5/docker/Dockerfile](ps5/docker/Dockerfile) installed
  (clang 20 and the packages listed there), `./build.sh` builds directly, without Docker; the first
  build sets up the PS5 toolchain (about an hour) in `~/ge-ps5`. `GE_DOCKER=1` forces Docker.

**One file instead of a folder:** `GE_FFPKG=1 ./build.sh` also makes `ps5/out/PPSA58410.ffpkg`, a
UFS2 image that ShadowMountPlus mounts and starts as it is (made with
[SvenGDK's UFS2Tool](https://github.com/SvenGDK/UFS2Tool), fetched by the build).

**Your own cover:** put a picture you may use (your own photo, artwork, ...) at
`ps5/art/local/cover.png` (or `.jpg`) before building: it becomes the home-screen icon and
background. Any shape works, it is shown whole; about 1000 to 2000 pixels wide looks sharp (e.g.
1400x1000), a 16:9 picture of 1920x1080 or more fills the background exactly. Without one, a plain
"GE 007" picture is used.

How the port works (the ReXGlue PS5 runtime, what changed for the PS5) is in [ps5/README.md](ps5/README.md).

## Credits

- [CaiusCodes](https://github.com/CaiusCodes/GoldenEye-007-XBLA-PC-Recomp) – the GoldenEye 007 XBLA PC Recomp this port is built from, and everyone credited there ([SunJaycy](https://github.com/SunJaycy/GoldenEye-Recomp), [mrfox-1](https://github.com/mrfox-1/GoldenEye-Recomp-Watch-Music-Fix), BeanTools Community Edition).
- [elripalda](https://github.com/elripalda) – the ReXGlue PS5 runtime.
- [Nazky](https://github.com/Nazky) and [mihawk-99](https://github.com/mihawk-99) – the PS5 toolchain, RADV for the PS5.
- [mkw-pit-stop](https://github.com/exploitizm/mkw-pit-stop) – the idea for drawing the DualSense button icons.
- [SvenGDK's UFS2Tool](https://github.com/SvenGDK/UFS2Tool) – builds the optional `.ffpkg`.
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) by Tom Clay and contributors, with code derived from [Xenia](https://xenia.jp).

The project's own game-port code is released under [The Unlicense](LICENSE), and the community fixes under the [MIT licence](LICENSE-community-fixes-MIT.txt). The launcher includes GPL-3.0 components derived from [Velocity](https://github.com/hetelek/Velocity), and third-party dependencies keep their own licences; see [packaging/licenses](packaging/licenses) and [packaging/licenses-native](packaging/licenses-native).

---

*GoldenEye 007, James Bond and Xbox are trademarks or property of their respective owners. This is an independent fan project and is not affiliated with or endorsed by the rights holders.*
