# Third-party notices and corresponding source

The original Python patcher and native subtitle runtime in this repository are
GPL-3.0-or-later; see LICENSE. Original game assets and screenshots retain their
respective owners' rights. This repository does not license or distribute a game
disc image. The release payload is a VCDIFF change set requiring the original.

## DolphinTool 2609b (unmodified Windows x64 binary)

- Copyright Dolphin Emulator Project and contributors.
- Upstream revision: `3a5b3743b18da3e8f04cbc44f20dc50fbd3a9ef3`.
- Overall GPL-3.0 compatible; individual files carry SPDX licenses. See
  `licenses/Dolphin-COPYING.txt`, `licenses/GPL-2.0-or-later.txt`, and the upstream
  `LICENSES` directory. DolphinTool is a separate process used only for RVZ input.
- [Exact source, build instructions and submodule list](https://github.com/dolphin-emu/dolphin/tree/3a5b3743b18da3e8f04cbc44f20dc50fbd3a9ef3).
- [Direct exact source archive](https://github.com/dolphin-emu/dolphin/archive/3a5b3743b18da3e8f04cbc44f20dc50fbd3a9ef3.tar.gz).
- `third-party-sources.zip` in the same release contains that source archive and
  `dolphin-submodules.json`: exact revision/download URLs for its submodules.
  The companion `fetch_dolphin_sources.py` downloads the corresponding pinned
  source archives and licenses from their original public servers. No moving
  branch or newer release is substituted. Alternatively:

```console
git clone https://github.com/dolphin-emu/dolphin.git
cd dolphin
git checkout 3a5b3743b18da3e8f04cbc44f20dc50fbd3a9ef3
git submodule update --init --recursive
```

## Xdelta 3.2.1 (unmodified Windows x64 binary)

Copyright Joshua MacDonald; Apache-2.0. See `licenses/xdelta3-LICENSE.txt`.
The build statically includes liblzma (0BSD/public-domain portions) and BLAKE3
(CC0-1.0 / Apache-2.0). The exact release source archive and included third-party
notices are in `third-party-sources.zip`.

- [Release and original source](https://github.com/jmacd/xdelta/releases/tag/v3.2.1)
- [Exact source archive](https://github.com/jmacd/xdelta/releases/download/v3.2.1/xdelta3-3.2.1.tar.gz)

## Python, Tcl/Tk, PyCryptodome, PyInstaller

- CPython 3.13: Python Software Foundation license; `licenses/Python-LICENSE.txt`.
- Tcl/Tk: permissive Tcl/Tk licenses, included with Python's license bundle.
- PyCryptodome 4.6.0: public domain / BSD portions and additional component
  licenses; `licenses/PyCryptodome-LICENSE.rst` and its subcomponent notices.
  [Versioned source](https://pypi.org/project/pycryptodome/4.6.0/#files).
- PyInstaller 6.22.3: GPL-2.0-or-later with bootloader exception allowing bundled
  applications; `licenses/PyInstaller-COPYING.txt`.
  [Source and exception](https://github.com/pyinstaller/pyinstaller/tree/v6.22.3).

## Korean glyphs

Noto Sans CJK KR (Bold / Medium), copyright Noto contributors, SIL Open Font
License 1.1; `licenses/NotoSansCJK-OFL.txt`. These are used for Korean glyphs in
the binary patch; the original game font is not redistributed separately.
[Noto CJK source](https://github.com/notofonts/noto-cjk).

## Windows prerequisite

The RVZ converter requires Microsoft's x64 Visual C++ runtime. These Microsoft
runtime DLLs are not repackaged in the patch payload. Use Microsoft's installer
if it is not already present; see README. Microsoft Windows and its system
libraries are not covered by this project's license.
