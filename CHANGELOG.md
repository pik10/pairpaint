# Changelog

## 0.10.2 — 2026-12-21

### New
- **Tab** hides all panels to give the canvas the whole window; Tab again brings them back
  (View > Panels > Show/Hide All Panels). While you are typing in a field, Tab still moves to the
  next field.

## 0.10.1 — 2026-12-21

### New
- **Export As** can make a smaller copy: set a scale (%) or a width or height in pixels, and the
  exported file is scaled while the image you are editing keeps its size. JPEG and WebP quality
  is set in the same dialog.

## 0.10.0 — 2026-10-12

### New
- **Remove tool**: paint over an unwanted object (a person, a sign, a power line) and, when you
  let go, the area is filled from its surroundings so the object disappears.
- **Edit > Content-Aware Fill** (Shift+Backspace) does the same for a selection.
- **Quick Selection tool** (Shift+W): paint over an object and the selection spreads to its edges
  as you paint. Paint more to add to it; Alt or Ctrl subtracts.
- **Distort and perspective** in Free Transform: Ctrl-drag a corner to move it freely (to fit
  an image onto a sign or a screen), Ctrl+Shift-drag a corner for perspective.

### Fixed
- Opening a 16-bit PNG, TIFF or PSD quietly turned it into 8 bits per channel, and Save could
  then overwrite the original with the 8-bit copy. Now PairPaint says so when the file opens,
  and asks before saving over it.

## 0.9.2 — 2026-10-12

### Changed
- The downloads now include the licenses of the libraries they bundle (Qt and the code inside
  it, and on Linux libheif, libde265, ICU and system libraries): `THIRD-PARTY-NOTICES.txt`, also
  shown under Help > About PairPaint > Licenses. The macOS app now includes PairPaint's own
  license too.
- The Windows download is about 10 MB smaller: it no longer includes software OpenGL and the
  Direct3D compiler, which PairPaint doesn't use.

## 0.9.1 — 2026-10-12

### Fixed
Found by a code review of 0.8 and 0.9:
- Color Replacement mixed the plain foreground color into soft (partly transparent) edge
  pixels, which could leave a fringe of that color around cut-out objects.
- Reduce Noise washed out colors along the edges of objects on a transparent background, and
  Shadows/Highlights left a light halo there: transparent areas counted as gray or black.
- The Red Eye tool turned an editable text layer into pixels even when it found no red eye.
- Decontaminate Colors switched off mask editing (so the next brush stroke went to the layer
  instead of its mask), and with a group selected it said "no soft edges" instead of explaining
  that groups aren't supported.
- Alt-click or Ctrl-click to pick a color didn't work while a group was selected.
- Dragging the Amount slider in Decontaminate Colors is much faster on large images.

## 0.9.0 — 2026-10-12

### New
Everyday photo fixes, all working directly on the photo:
- **Image > Adjustments > Shadows/Highlights**: lightens dark areas and darkens bright ones,
  judged by their surroundings, so a backlit person gets lighter without washing out the sky.
- **Filter > Reduce Noise**: smooths grain from low-light and phone photos while keeping edges
  sharp, and removes color noise (blotches of color) separately.
- **Red Eye tool**: click on a red pupil, or drag a box around the eye, and it becomes a natural
  dark gray. Options: Pupil size and Darken amount.
- **Color Replacement brush** (Shift+B): paint over an object to give it the foreground color
  while keeping its shading, e.g. a red shirt becomes blue. Like the Background Eraser, it only
  changes the color under the + (Sampling, Tolerance, Contiguous); Mode can also change just
  the hue, saturation or luminosity.
- **Alt-click or Ctrl-click picks a color** from the image with the Brush, Color Replacement,
  Paint Bucket, Gradient, Line, Rectangle and Ellipse tools, without switching to the Eyedropper.

## 0.8.0 — 2026-10-11

### New
- **Background Eraser** (Shift+E): drag it along an object's edge with the + in its center over
  the background. It erases the color under the +, fading out softly at the tolerance, and leaves
  the object alone even where the brush covers it. Options: Sampling *Continuous* (follows the
  color under the +, for backgrounds that change) or *Once* (only the color clicked first),
  Tolerance, Contiguous (only background connected to the +) and Protect foreground color.
- **Layer > Matting > Decontaminate Colors**: after cutting an object out (with a layer mask or by
  erasing its background), the soft edge pixels still carry some of the old background's color,
  which shows as a halo on a new background. This gives them the colors of the object next to
  them instead, with a live preview and an Amount setting.

## 0.7.4 — 2026-10-09

### Changed
- **Layers can no longer be lost by saving to the wrong format.** Quick edits of a JPEG or PNG
  (crop, resize, adjustments: still a single plain layer) still save straight back to that file
  with Save (Ctrl+S). Once an image has layers, masks or editable text, Save writes a `.pairpaint`
  project (or PSD) instead; flattened PNG, JPEG, WebP and other copies are made with File > Export
  As. Save As offers only `.pairpaint` and PSD.
- Export As starts with the image you opened (e.g. `photo.jpg`, in JPEG) and its file type, and
  exporting a single-layer image back over its own file counts as saving it.

## 0.7.3 — 2026-10-09

### Fixed
Found by a code review of 0.4 to 0.7.2:
- Autosave: a recovery copy that couldn't be written (e.g. a full disk) counted as saved, so it
  wasn't tried again until the image changed. It is now retried on the next tick.
- Crash recovery: when one recovery copy was damaged, the copies that were recovered fine were
  offered again on the next start (and could reopen as stale duplicates). Now only the damaged
  copy is kept.
- Crash recovery on Windows: after a reboot, a crashed session could be missed when PairPaint
  happened to get the same process ID.
- AVIF images were handed to the HEIC decoder, which can't read them; they go to Qt's image
  plugins again.
- Dragging a guide out of a ruler while guides were hidden added an invisible guide; guides are
  now shown. Undo during a guide drag could move or delete the wrong guide.
- The Move tool no longer scans the whole layer on every click when snapping is off, and Auto
  Color converts the image once instead of twice.

## 0.7.2 — 2026-10-09

### Changed
- Built with Qt 6.12, the current long-term support release, on all systems (the Windows and
  Linux downloads used Qt 6.8, whose free updates have ended; macOS used 6.10). This brings Qt's
  latest fixes, including security fixes in its image decoders.
- The code now uses C++20.

## 0.7.1 — 2026-10-09

### Fixed
- Filling a shape with the Paint Bucket left a thin light gap inside its outline. Rectangles and
  ellipses are now drawn on the pixel grid, so straight edges are crisp, and the Paint Bucket also
  fills into soft (anti-aliased) edges, blending with the outline instead of stopping short.

## 0.7.0 — 2026-10-09

### New
- **Brush smoothing**: a Smoothing option for all brush tools steadies shaky strokes. The brush
  follows the pointer on a string (shown while painting) and catches up when you let go.
- **Rulers** (View > Rulers, Ctrl+R) along the top and left edge, showing where the pointer is.
- **Guides**: drag them out of the rulers, or add one at an exact position with View > New Guide.
  Move them with the Move tool, drop them back on a ruler to delete them, or Clear Guides. They
  follow crops, resizes, rotations and flips, can be undone, and are saved in projects and PSD files.
- **Snapping** (View > Snap): selections, shapes, crop, gradients and the Move tool snap to guides
  and to the canvas edges and center, so centering something is easy. The line snapped to is
  highlighted while you drag.

### Changed
- Project files are now version 8 (for guides).

## 0.6.0 — 2026-10-09

### New
- **Autosave and crash recovery**: every 2 minutes, images with unsaved changes are copied to a
  recovery folder, in the background so editing doesn't pause. If PairPaint crashes or the
  computer loses power, the next start offers to recover them (or discard them, or decide
  later). The copies are removed when you save, close the image or quit normally.

## 0.5.0 — 2026-10-09

### New
- **HEIC photos** (the default format of iPhone cameras) open on all systems, turned upright:
  - Linux: decoded with libheif, which the AppImage includes.
  - Windows: decoded by Windows itself, which needs the "HEIF Image Extensions" and
    "HEVC Video Extensions" from the Microsoft Store (often preinstalled). Without them,
    PairPaint says what to install.
  - macOS: decoded by macOS.

### Fixed
- Photos with a wide-gamut color profile (Display P3 from phones, Adobe RGB) looked dull: they
  are now converted to sRGB when opened.

## 0.4.0 — 2026-10-09

### New
- **Auto Tone**, **Auto Contrast** and **Auto Color** (Image > Adjustments): one-click fixes for
  dull or flat photos; Auto Color also removes color casts.
- **White Balance** adjustment: Temperature (cooler / warmer) and Tint (green / magenta).
- **Vibrance**, **Exposure** and **Color Balance** adjustments, also as adjustment layers. Photoshop
  files with these adjustment layers now open with them (Vibrance and Color Balance approximated).
- **JPEG and WebP quality** setting when exporting, remembered for next time.

### Changed
- Project files are now version 7 (for the new adjustment layers).

## 0.3.2 — 2026-10-09

### Fixed
A code review of 0.3.1 found attacks the fuzzer had missed. Files built on purpose could still
exhaust memory or crash PairPaint:
- PSD effects nested thousands of levels deep overflowed the stack (a crash).
- PSD and project files with many layers on a large canvas could use tens of gigabytes: every
  layer is a full-canvas image. Layers without pixels (groups, adjustments, empty layers) now share
  one image, and a file whose layers need more than 8× the image size limit in total is rejected.
- Small ZIP-compressed PSD channels or flattened images claiming huge sizes, and impossible channel
  counts, are rejected before memory is reserved.
- PNG, JPEG and other image files are checked for their size before they are decoded.
- Out-of-range Hue/Saturation color-range settings from files were not fully clamped.

### Changed
- Project files are now version 6: the text font is stored in a portable form instead of Qt's
  binary font format, which differs between Qt versions. Older projects still open; projects
  saved by this version need this version or newer.
- Fully transparent layers are stored without image data, so projects are smaller.

## 0.3.1 — 2026-10-09

### Fixed
Opening damaged files is much safer (some deliberately crafted files could still crash PairPaint
or use too much memory; fixed in 0.3.2). A fuzzing campaign (over 115,000 corrupted files,
run with AddressSanitizer and UndefinedBehaviorSanitizer) found and fixed:
- A PSD that could freeze PairPaint for minutes (a layer name claiming ~4 billion characters).
- PSD layer bounds that overflowed, which could cause huge memory use.
- Unknown or out-of-range values in project files (blend modes, opacity, effect and font sizes,
  adjustment settings) that caused undefined behavior.
- A corrupted project that made Qt try to reserve 48 GB and crash; running out of memory while
  reading a file now reports it as damaged.

### Other
- Images over 250 megapixels are rejected with a clear message.
- Every push is now also tested with sanitizers and a short fuzzing run.

## 0.3.0 — 2026-10-09

### New
- **Spot Healing Brush** (J): paint over spots and blemishes; a matching patch nearby is found
  automatically. The Healing Brush with a chosen source moves to Shift+J.
- **Polygonal Lasso** (Shift+L): click corner points for straight-edged selections.
- **Crop**: aspect ratio presets (1:1, 4:5, 3:2, 16:9, 9:16, original), move and resize the frame,
  and drag outside it to straighten (rotate) the image.
- **Blur** (Shift+R) and **Sharpen** brushes, and **Sponge** to saturate or desaturate.

## 0.2.0 — 2026-10-09

### New
- **Text on the canvas**: click and type directly on the image, click existing text to edit it in
  place, select, copy and paste; font, size, color and style apply live.
- **Layer groups**: folders in the Layers panel with their own opacity, blend mode and mask,
  including Photoshop's Pass Through. Group with Ctrl+G, ungroup with Ctrl+Shift+G.
- **Layer styles**: Drop Shadow, Outer Glow and Stroke, non-destructive (Layer > Layer Style or `fx`).
- **Clipping masks** (Ctrl+Alt+G) and **Fill opacity**.
- **All 27 Photoshop blend modes**, including Linear Burn, Vivid Light, Hard Mix, Hue and Luminosity.
- **Smudge, Dodge and Burn** tools.
- **Selections**: Feather, Expand, Contract, Border, Smooth, Color Range, Load Layer Transparency.

### Photoshop files
- Opening PSDs now matches Photoshop's own rendering for blend modes, clipping masks, Pass Through
  groups, shape layers and vector masks, solid color fills, Fill opacity, and Levels, Curves
  (per channel), Invert, Threshold, Posterize and legacy Brightness/Contrast adjustment layers;
  drop shadow, outer glow and stroke effects are imported too.
- PairPaint tells you when a file uses something it can't reproduce exactly.
- PSD export keeps groups, clipping, Fill and blend modes.

### Fixed
- A possible crash when a window closed with unsaved changes.
- PSDs without layers no longer open with washed-out semi-transparent areas.

## 0.1.0 — 2026-10-09

First release: layers with masks, adjustment layers and editable text; painting, selection, clone,
healing and transform tools; filters; pen pressure; PSD import and export; downloads for Linux,
Windows and macOS.
