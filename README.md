# PairPaint

[![CI](../../actions/workflows/ci.yml/badge.svg)](../../actions/workflows/ci.yml)

A cross-platform, layered raster image editor, written in C++20 with Qt 6.
Runs on Linux, Windows and macOS from the same source.

![PairPaint with a layered image: text with a drop shadow, a sun with an outer glow, a group of hills, a layer mask and a Vibrance adjustment layer](docs/screenshot.png)

## Download

Get the latest version from the [Releases page](../../releases/latest). See [CHANGELOG.md](CHANGELOG.md) for what's new.

**Windows** (10 and 11, 64-bit): `PairPaint-<version>-windows-x64-setup.exe` installs PairPaint with a
Start menu entry. Prefer no installation? Use the `.zip`, unzip it and run `pairpaint.exe`.
The downloads aren't code-signed yet, so Windows may show *"Windows protected your PC"*:
click **More info → Run anyway**.

**macOS** (Apple Silicon and Intel): open `PairPaint-<version>-macos-universal.dmg` and drag PairPaint
to Applications. The app isn't notarized by Apple yet, so the first launch is blocked: open
**System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to the PairPaint message.

**Linux** (most distributions): download `PairPaint-<version>-x86_64.AppImage`, then:

```sh
chmod +x PairPaint-*.AppImage
./PairPaint-*.AppImage
```

You can also [build from source](#building).

## Features

- **Layers**: add, duplicate, delete, reorder, merge down, flatten, rename, show/hide, opacity and Fill,
  all 27 Photoshop blend modes (Multiply, Screen, Overlay, Vivid Light, Hue, Luminosity, …),
  clipping masks
- **Layer groups**: nest layers in folders with their own opacity, blend mode and mask (including
  Photoshop's Pass Through); move, duplicate, merge or ungroup whole groups
- **Layer styles** (non-destructive): Drop Shadow, Outer Glow, Stroke
- **Layer masks**: reveal all / from selection, paint on the mask with any tool, disable, apply, delete
- **Cutting out objects**: the Background Eraser erases the background color around an object's edge
  and leaves the object; Decontaminate Colors removes the old background's tint from soft edges
- **Adjustment layers** (non-destructive, with masks): Brightness/Contrast, Levels, Curves, Exposure,
  Vibrance, Hue/Saturation, Color Balance, White Balance, Invert, Threshold, Posterize. Double-click one
  to edit it.
- **Text on the canvas**: click and type directly on the image; click existing text to edit it in place
  (select, copy/paste, multiple lines); font, size, color, bold/italic apply live; text layers stay
  editable when moved, and become pixels only when painted on
- **Tools**: Move, Free Transform (scale/rotate/move), Rectangular/Elliptical Marquee, Lasso, Polygonal
  Lasso, Magic Wand, Quick Selection (paint over an object and the selection spreads to its edges), Crop (aspect ratios, straighten), Eyedropper, Brush, Color Replacement, Eraser, Background Eraser, Clone Stamp, Spot Healing
  Brush, Remove (paint over an object and its surroundings fill the area), Healing Brush, Red Eye, Smudge, Blur, Sharpen, Dodge, Burn, Sponge, Paint Bucket, Gradient (linear/radial),
  Line, Rectangle, Ellipse, Text, Hand, Zoom
- **Content-Aware Fill** (Edit menu): fills a selection from its surroundings, like the Remove tool
- **Pen tablets**: pressure controls brush size and/or opacity (Brush, Eraser, Clone, Healing)
- **Brush smoothing**: steadies shaky strokes (all brush tools), like a string the brush follows
- **Rulers, guides and snapping**: drag guides out of the rulers, move them with the Move tool or drop
  them back to delete; selections, shapes, crop, gradients and moved content snap to guides and to the
  canvas edges and center. Guides are saved in projects and PSD files
- **Selections**: pixel masks with anti-aliasing, add / subtract / intersect, invert, marching ants;
  Feather, Expand, Contract, Border, Smooth, Color Range and Load Layer Transparency;
  every paint tool and filter respects the selection; Move and Free Transform act on selected pixels
- **Adjustments**: all of the above, plus Shadows/Highlights, one-click **Auto Tone**, **Auto Contrast** and **Auto Color**
  (removes color casts), and Desaturate
- **Filters**: Gaussian Blur, Unsharp Mask, Reduce Noise, Add Noise, Pixelate, all with live preview, multi-threaded
- **Image**: Image Size, Canvas Size (with anchor), Crop, Rotate, Flip
- **Undo** (80 steps) with a History panel, multiple documents in tabs
- **Autosave and crash recovery**: every 2 minutes, images with unsaved changes are copied in the
  background to a recovery folder; if PairPaint closes unexpectedly, it offers to reopen them next time
- **Files**: **Save** keeps your work as a `.pairpaint` project (keeps everything) or a PSD; **Export**
  makes a flattened PNG, JPEG, WebP, … copy to share. **Photoshop PSD** import (RGB, grayscale,
  CMYK; 8/16-bit; raw/RLE/ZIP; layers, groups, masks, vector masks, clipping masks, Fill, all blend modes,
  adjustment layers, fill and shape layers, drop shadow / outer glow / stroke effects) and layered export; open/export PNG, JPEG,
  WebP, BMP, TIFF, GIF, … (with a scale option for a smaller copy, and a quality setting for JPEG and WebP); open **HEIC** photos from iPhones
  (on Windows this uses the system's "HEIF Image Extensions" and "HEVC Video Extensions"); photos with a
  wide-gamut color profile (Display P3, Adobe RGB) are converted to sRGB; clipboard copy/paste; drag and drop

## Building

Requirements: CMake ≥ 3.19, a C++20 compiler and Qt ≥ 6.2 (Widgets, Concurrent). Optional on Linux:
libheif with its HEVC decoder, to open HEIC photos (without it the build still works, with a warning).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/pairpaint [image files...]
```

- **Arch**: `sudo pacman -S qt6-base cmake libheif` (add `qt6-imageformats` for WebP/TIFF)
- **Debian/Ubuntu**: `sudo apt install qt6-base-dev cmake build-essential qt6-image-formats-plugins libheif-dev libheif-plugin-libde265`
- **Fedora**: `sudo dnf install qt6-qtbase-devel cmake gcc-c++ qt6-qtimageformats libheif-devel`
- **Windows**: install Qt 6 with the online installer (MSVC kit), build from a Qt command prompt,
  then run `windeployqt build\pairpaint.exe` to bundle the DLLs.
- **macOS**: `brew install qt cmake`, build, then `macdeployqt build/pairpaint.app`.

## Keyboard shortcuts

| Tool | Key | | Action | Key |
|---|---|---|---|---|
| Move / Free Transform | V / Ctrl+T | | Swap / reset colors | X / D |
| Rect / Ellipse marquee | M / Shift+M | | Brush size | [ / ] |
| Lasso / Polygonal Lasso | L / Shift+L | | Pan (temporary) | hold Space |
| Magic Wand / Quick Selection | W / Shift+W | | Zoom | Ctrl+wheel, Ctrl +/-, Ctrl+0 fit, Ctrl+1 100% |
| Crop | C | | Select all / deselect / inverse | Ctrl+A / Ctrl+D / Ctrl+Shift+I |
| Eyedropper | I | | New layer / duplicate / merge | Ctrl+Shift+N / Ctrl+J / Ctrl+E |
| Brush / Eraser | B / E | | Fill fg / bg | Alt+Backspace / Ctrl+Backspace |
| Clone Stamp | S | | Levels / Curves | Ctrl+L / Ctrl+M |
| Spot Healing / Healing | J / Shift+J | | Group / ungroup layers | Ctrl+G / Ctrl+Shift+G |
| Smudge / Blur / Dodge / Burn | R / Shift+R / O / Shift+O | | | |
| | | | Auto Tone / Contrast / Color | Ctrl+Shift+L / Ctrl+Alt+Shift+L / Ctrl+Shift+B |
| | | | Color Balance | Ctrl+B |
| | | | Feather selection | Shift+F6 |
| | | | Content-Aware Fill | Shift+Backspace |
| | | | Create / release clipping mask | Ctrl+Alt+G |
| | | | Toggle editing mask / layer | Ctrl+\\ |
| Paint Bucket / Gradient | K / G | | Hue/Sat, Invert, Desaturate | Ctrl+U, Ctrl+I, Ctrl+Shift+U |
| Line / Rect / Ellipse | N / U / Shift+U | | Export | Ctrl+Shift+E |
| Text / Hand / Zoom | T / H / Z | | Rulers / guides / snap | Ctrl+R / Ctrl+; / Ctrl+Shift+; |
| | | | Show/hide all panels | Tab |

Selection modifiers: Shift adds, Alt or Ctrl subtracts, Shift+Alt intersects.
Clone Stamp / Healing Brush: Alt-click (or Ctrl-click) sets the source point.
Free Transform: drag handles to scale (Shift keeps proportions), outside the box to rotate (Shift snaps
to 15°), inside to move; Ctrl-drag a corner to distort, Ctrl+Shift-drag a corner for perspective; Enter applies, Esc cancels.

## Code layout

| File | Purpose |
|---|---|
| `Document` | Layers, masks, adjustment/text layers, selection, compositing, all undoable operations (snapshot undo using Qt's implicitly shared images) |
| `Adjustments` | The adjustment types shared by the Adjustments menu and adjustment layers |
| `Psd` | Photoshop file reader/writer |
| `Canvas` | Zoom/pan view, cached composite, marching ants, routes input to tools |
| `Tools` | One class per tool plus `ToolManager` |
| `Filters` | Pixel algorithms (blur, levels, curves, healing, flood fill), parallelised with QtConcurrent |
| `FileIO` | `.pairpaint` project format and flat image import/export |
| `MainWindow`, `LayersPanel`, `ColorWidgets`, `Dialogs`, `FilterDialog` | User interface |

## Photoshop compatibility

The test suite opens Photoshop-made PSD files and compares PairPaint's rendering with the image
Photoshop stored in the same file. These match Photoshop (under 1% of pixels differ): all blend modes
except Dissolve, Pass Through groups, clipping masks (including clipping to groups), Fill opacity,
shape layers, solid color fills, strokes, and the Levels, Curves (per channel), Invert, Threshold,
Posterize and legacy Brightness/Contrast adjustment layers.

When a PSD uses something PairPaint can't reproduce exactly, it says so when the file opens.

## Limitations

- Editing is 8 bits per channel RGB. 16-bit and CMYK PSD files are converted to 8-bit RGB when opened.
- PSD import, rendered approximately: modern Brightness/Contrast (Photoshop's formula isn't public),
  Hue/Saturation color ranges, Vibrance and Color Balance, Dissolve (a random pattern, so pixels differ), inside/center strokes,
  and Photoshop's "advanced blending" options.
- PSD import, not supported: Selective Color, Channel Mixer, Gradient Map, Photo Filter, Black & White
  and Color Lookup adjustment layers; inner shadow, inner glow,
  bevel, satin and overlay effects. Vector masks become pixel masks; text stays as pixels.
- PSD export writes pixel layers, groups, masks, clipping, Fill and blend modes; layer styles are merged
  into the pixels, and adjustment layers are left out (keep them in `.pairpaint`). Large-document PSB
  files are not supported.
- No vector shapes or pen tool yet; layer styles are limited to Drop Shadow, Outer Glow and Stroke.

## Tests

The test suite drives the real user interface offscreen (painting, selections, masks, adjustment layers,
text, transform, clone/heal, filters, undo, and PSD/project round-trips) and checks the resulting pixels.
It also checks PairPaint's rendering of Photoshop-made files (`tests/data/psd-tools`) against Photoshop's own:

```sh
cmake --build build -j && ctest --test-dir build --output-on-failure
```

GitHub Actions runs it on Linux, Windows and macOS for every push and pull request, and once more
with AddressSanitizer and UndefinedBehaviorSanitizer together with a short fuzzing run of the file
readers (`tests/fuzz_files.cpp`, see `tests/data/fuzz/README.md`). For a local sanitizer build:

```sh
cmake -B build-asan -DPAIRPAINT_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug && cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

## License

PairPaint is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3 of
the License, or (at your option) any later version. See [LICENSE](LICENSE).

The release downloads also contain Qt and other libraries, each under its own license (LGPL,
MIT, BSD and others). Their copyright notices, license texts and source code locations are in
`THIRD-PARTY-NOTICES.txt` in each download, also shown under Help > About PairPaint > Licenses.

Copyright © 2026 Peter Gniewek and PairPaint contributors.
