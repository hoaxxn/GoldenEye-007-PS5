# GoldenEye 007 for PS5 (work in progress)

This folder holds the PlayStation 5 port of this project: build files, the
PS5 app class, the settings overlay and the packaging.

## The SDK: ReXGlue with elripalda's PS5 runtime

The PC build applies `patches/rexglue.patch` to upstream ReXGlue v0.10.0. The
PS5 build uses elripalda's ReXGlue PS5 runtime instead, which starts from the
same v0.10.0 release, with this project's SDK changes merged in:

```bash
git clone -b rexglue-ps5 https://github.com/elripalda/svr2011-ps5.git rexglue-ps5
cd rexglue-ps5
git checkout 083cf08
git submodule update --init --depth 1
git apply /path/to/this/repo/patches/rexglue-ps5.patch
```

`patches/rexglue-ps5.patch` is `patches/rexglue.patch` merged onto that commit:

- `src/kernel/xam/xam_net.cpp` is this project's (LAN and online relay). The
  SvR 2011 online hooks and the `online_enabled` setting the runtime's other
  files read are kept, empty and off.
- `src/system/xsocket.cpp` keeps the PS5 runtime's socket fixes (non-blocking
  sockets through `fcntl`, the host `sockaddr_in` layout).
- Where both changed the same code, the merge keeps both where they do
  different things (timeline markers and GPU stall recovery, wait logging and
  the 60 ms wait deadline), this project's vblank clock, and the PS5 runtime's
  condition-variable multi-wait.
- `src/core/ps5_diag_host.cpp` (new): the PS5 diagnostics' counters for
  desktop builds, so the merged SDK also builds on Linux, Windows and macOS.

The merged SDK builds on Linux x86-64 (clang 20, preset `linux-amd64`).

## Credits

- [CaiusCodes](https://github.com/CaiusCodes/GoldenEye-007-XBLA-PC-Recomp): the GoldenEye 007 PC port this is based on
- [elripalda](https://github.com/elripalda): the ReXGlue PS5 runtime ([svr2011-ps5](https://github.com/elripalda/svr2011-ps5), [gta4-ps5](https://github.com/elripalda/gta4-ps5))
- [kamb205](https://github.com/kamb205/TNA-iMPACT-Reloaded-PS5) and [ChaosTheory1075](https://github.com/ChaosTheory1075/mp3-ps5): ReXGlue PS5 ports used as references
- [Nazky](https://github.com/Nazky): ps5-plume-triangle and UnleashedRecomp-Prospero
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) and the [Xenia](https://xenia.jp) team

## Home-screen art: bring your own cover

The app shows a plain "GE 007" picture (`ps5/art/default-cover.png`, drawn by
`ps5/art/make_art.py --default`) unless you add your own: put any picture at
`ps5/art/local/cover.png` (or `.jpg`). git ignores that folder, so your cover
never ends up in the repository. Packaging fits it whole into `icon0.png`
(512x512), `pic1.png` (1920x1080) and `pic0.png` (3840x2160), filling the rest
with the colour of the picture's border. Needs Pillow (`python3-pil`).
