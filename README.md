# OpenSCAD — extensions (fork `cam_and_drawings`)

This fork adds **in-model cameras**, **technical drawings with dimensions**,
**switchable views (assembly states)**, **geometry bending**, **slicer modifiers** and
**color export** to OpenSCAD. Everything is defined directly in the `.scad` file and updates as the
model changes. For the detailed design and status see [`ROADMAP.md`](ROADMAP.md),
for a guide to the code see [`CLAUDE.md`](CLAUDE.md).

## Cheatsheet — what the fork adds

**New modules in the source** (invisible "markers" that do not break render/export):

| module | purpose | main arguments |
|---|---|---|
| `camera(...)` | camera in the model → offscreen render (PNG, including colors) | `focal`,`sensor` **or** `fov`; `width`,`height`; `name`; `projection="perspective"\|"orthogonal"`; `marker` |
| `dimref(...)` | dimension anchor (clickable point for a dimension) | `name`; `d=`/`r=` (⌀/R value); `kvota=` (automatic pairing by name) |
| `section(...)` | section plane for a drawing (cut = local XY, looking along +Z) | `name`; `flip`; `hatch` (hatch spacing) |
| `label(...)` | 3D text label with a leader line | `name`; `text` |
| `view(...) { ... }` | **switchable view / state** of the model | `name` |
| `bend(...) { ... }` | bends geometry, including imported STL, around an axis ‖ Y | `at`,`r`,`angle`; `xlim`,`ylim`,`zlim` (mask); `glue` (gap tolerance) |
| `slicer_modifier(...) { ... }` | PrusaSlicer modifier region, exported to 3MF (not part of the model geometry) | `type`; `name`; `color`; PrusaSlicer settings, e.g. `fill_density`,`perimeters` |

**Comment annotations** (managed by the GUI — by clicking/dragging in the drawing; they
are written to the source automatically): `// @dim` (dimension), `// @sheet` (sheet
settings), `// @detail` (enlarged detail view), `// @label` (label text).

**Efficient for AI tools:** one run evaluates the model once and saves an image from every camera, see
[Many images from one evaluation](#many-images-from-one-evaluation-useful-for-ai-tools-and-ci).

**New CLI options:** `--export-cameras <prefix>`, `--standard-views`, `--model-view <path>`,
`--all-model-views`, `--default-model-views`, `--list-model-views`, `--export-drawing <prefix>`
(see [Extended CLI](#extended-cli) below).

**Color export:** `-o model.obj` also writes a companion `.mtl` (colors from `color()`),
so Blender can read them; OFF/3MF preserve colors too.


<img width="1678" height="1048" alt="openscad_cam_and_drawings" src="https://github.com/user-attachments/assets/1e412a96-f9d1-4be7-9609-59a8a267944f" />

---

## In-model cameras — `camera()`

A camera is a point in the model (it inherits its position and orientation from the
parent transformations) that carries lens and resolution parameters. The **"Cameras"**
GUI dock renders an offscreen image from each `camera()` (*Save PNG* button), including
colors from `color()`. In the main 3D view, cameras are drawn as wireframe frustums
(hidden in F6).

```scad
translate([50, 50, 60]) rotate([0,0,135]) rotate([45,0,0])
    camera(name = "hero", focal = 35, sensor = 24, width = 1920, height = 1080);

camera(name = "top", projection = "orthogonal", marker = 40);   // the lens can also be set with fov=
```

Specify the lens either with `focal`+`sensor` (the vertical FOV is computed) or directly
with `fov`. `marker` = frustum length in mm (default: auto). For headless batch
rendering use `--export-cameras`.

### Many images from one evaluation (useful for AI tools and CI)

`--export-cameras` renders **all cameras in a single run**: the model is parsed and evaluated once
and the computed geometry is reused, so each further image costs little more than drawing it.
Stock OpenSCAD takes one `--camera` per run, so every angle means computing the model again.
An AI agent that checks its edits by looking at the model can therefore afford several angles
after every change.

The model does not have to contain any `camera()` or be modified. `--standard-views` adds views
framed to fit the whole model:

```bash
scripts/openscad-headless.sh model.scad --export-cameras out --standard-views
# out_top.png, out_front.png, out_right.png, out_iso.png
scripts/openscad-headless.sh model.scad --export-cameras out --standard-views=iso,back --imgsize 1000,800
```

Available views: `top`, `bottom`, `front`, `back`, `left`, `right`, `iso`, or `all`. Image size and
projection come from `--imgsize` and `--projection`. Any `camera()` in the model is rendered too.

For close-ups and other custom angles, put cameras in a separate file that includes the model:

```scad
// shots.scad
include <model.scad>

shot_center = [20, 15, 5];   // point to look at
shot_dist   = 140;           // camera distance from it

module shot(name, rot)  // rot = the same angles as in --camera / $vpr
    translate(shot_center) rotate(rot) translate([0, 0, shot_dist])
        camera(name = name, fov = 30, width = 800, height = 600);

shot("top",   [ 0, 0,   0]);
shot("front", [90, 0,   0]);
shot("right", [90, 0,  90]);
shot("back",  [90, 0, 180]);
shot("iso",   [55, 0,  25]);
```

```bash
scripts/openscad-headless.sh shots.scad --export-cameras out   # out_top.png, out_front.png, ...
```

Measured on a small model whose geometry takes about 3 s to compute: six images from six separate
`--camera` runs 22 s, six camera images in one run 3.8 s. The saving grows with the time
the model needs to compute.

- `include` shares names with the model: a variable or module of the same name in `shots.scad` overrides
  the model's own and changes its geometry. Keep the names distinct (here `shot…`).
- With several views (`--all-model-views` or a repeated `--model-view`) the model is evaluated once
  per view, still in one run.
- `--camera`, `--viewall`, `--autocenter`, `-o` and customizer sets (`-p`/`-P`) have no effect together
  with `--export-cameras`; set variables with `-D`. The size of a `camera()` image comes from its
  `width`/`height`, `--imgsize` applies only to standard views.
- Without `--standard-views`, a model with no `camera()` writes nothing but the exit code is still 0.

## Technical drawings and dimensions — `dimref()`, `section()`, `label()` + the "Drawing" dock

The **"Drawing"** dock is a WYSIWYG vector drawing: standard ISO-E views
(front/side/top/…), sections, details, dimensions and labels on a single sheet; what you
see is what gets exported (SVG/DXF via *Save Sheet*).

- **`dimref("A")`** is a dimension anchor. Click two anchors in the drawing (or in 3D
  after F6) → `// @dim A B proj=front` is written to the source. You can then **drag the
  dimension with the mouse** (offset), rotate it (⌀/R), and double-click to edit it
  (label/precision/arrows/projection).
  - `dimref("A", d=8)` (or `r=`) carries the value for a **diameter/radius**;
    `dimref("A", kvota="width")` automatically pairs two anchors with the same `kvota`
    name.
  - Dimension types: length, ⌀/R, angle (`// @dim angle V A B`), chain/continuous
    (`// @dim chain A B C…`).
- **`section("A")`** defines a section plane (plane = local XY, looking along +Z);
  `flip` reverses it, `hatch` controls the hatching. In the drawing, the section is
  rendered as a "Section A–A" tile, with the cutting line shown in the corresponding view.
- **`label("A", text="Motor mount")`** is a 3D text label with a leader line;
  it works both in drawings and in camera images.
- **`// @sheet`** carries the sheet settings (enabled views, scale, spacing, fill),
  **`// @detail`** an enlarged detail view. Both are managed by the dock and written to
  the source.

Dimensions and labels are comments → they are recomputed without F6 (the geometry does
not change).

## Switchable views / states — `view()`

`view("name"){ … }` is a **switchable state of the model**. The GUI has a drop-down
**view selector** in the top toolbar; switching it re-evaluates the model, and the 3D
preview, cameras and drawing all show the selected view. In headless mode, select a view
with `--model-view`.

```scad
base();                       // common: outside view() = always visible

view("pcb")      pcb();
view("cover")    housing();

view("assembly") {            // the whole assembly; variants can be nested
    housing();
    pcb();
    view("exploded")          // "assembly/exploded" = assembly + exploded parts
        translate([0,0,30]) lid();
}
```

Rules: one view is active at a time; the model shows the **common geometry + the selected
view and its ancestors** (nested views **accumulate downwards**). The default is the
**root** (common geometry only = same behavior as without `view()`, fully backward
compatible). Dimensions/`// @sheet` written inside a block belong to that view; a
dimension is drawn only when its view is on the active path. This is controlled by the
special variable `$view` (a vector of names; you normally do not set it by hand).

## Geometry bending — `bend()`

`bend()` bends its children (**including imported STL** — nonlinearly, at the mesh level)
around an axis parallel to Y. Material at `x < at` stays put, the band
`[at, at+r·|angle|]` is wrapped onto an arc of radius `r`, and the rest follows it
rigidly. `angle > 0` lifts towards +Z.

```scad
bend(at = 20, r = 5, angle = 90)
    import("flex_pcb.stl");

bend(at = 0, r = 3, angle = 45, xlim = [10, 40])   // use a mask to limit what is bent
    children();
```

| parameter | meaning |
|---|---|
| `at` | X position of the plane where the bend starts |
| `r` | radius of the neutral fiber (z = 0), must be > 0 |
| `angle` | bend angle in degrees; 0 = no change |
| `xlim`, `ylim`, `zlim` | optional `[lo, hi]` mask; `undef` for either limit = unbounded |
| `glue` | gap tolerance in model units, default 0 = off |

The number of arc segments follows `$fn`/`$fa`/`$fs`. The default `$fs = 2` makes small
radii coarse, so set `$fn` or `$fs` explicitly (e.g. `$fn = 32`). For another bend
direction, or for several bends in a row, wrap `bend()` in `rotate()`/`translate()`.

**Mask.** The `xlim`/`ylim`/`zlim` mask limits what is deformed (multiple bends in different
places on a board are independent). Material outside the mask is classified by mesh
connectivity: parts attached to the fixed side stay put, parts attached to the bent end move
rigidly with it. `bend()` prints a warning when the mask tears the material or when `r` is
too small for the thickness.

**`glue` — disconnected imported STL.** In imported meshes, components often only sit on the
board without sharing any vertices with it. Such a part is placed by its own position, so it
can stay behind while the board bends away. With `glue`, parts outside the mask that are
closer than the given distance are treated as connected and travel together:

```scad
// 0.4 mm board with components on top: zlim bends only the board, components stay rigid
bend(at = 10, r = 2, angle = 90, zlim = [-1, 0.42], glue = 0.1, $fn = 32)
    import("pcb.stl");
```

`glue` affects only this classification; it does not merge the parts or add any geometry. Use
a value slightly larger than the actual gap.

## Slicer modifiers — `slicer_modifier()`

`slicer_modifier()` marks a region in which PrusaSlicer should use different settings (denser
infill, more perimeters around a hole, blocked supports, …). The region travels with the
model in the exported `.3mf`, so there is no need to add it by hand after every export.

```scad
cube([40, 40, 10]);

slicer_modifier(fill_density = "80%", perimeters = 5, name = "hole")
    translate([15, 15, -1]) cylinder(d = 12, h = 12);

slicer_modifier(type = "support_blocker")
    translate([0, 0, 10]) cube(5);
```

```bash
openscad model.scad -o model.3mf
```

| parameter | meaning |
|---|---|
| `type` | `"modifier"` (default), `"negative"`, `"support_blocker"` or `"support_enforcer"` |
| `name` | name of the part in the slicer |
| `color` | highlight color in OpenSCAD: a name, `"#rrggbb"` or a vector; default purple |
| any other name | a PrusaSlicer setting under its own key, e.g. `fill_density`, `perimeters`, `fill_pattern`, `extruder` |

- Settings apply only to `type = "modifier"`. All arguments must be named. Unknown keys, values
  of the wrong type and per-object settings (e.g. `layer_height`) are skipped with a warning.
- For percent settings, a plain number means percent: `fill_density = 50` is written as `50%`.
- Only 3MF export carries the modifiers; F6 and the other formats ignore them. A model with
  modifiers is exported as a single object. The target is **PrusaSlicer**; OrcaSlicer and
  Bambu Studio are not supported.
- The part of the model inside the region is highlighted in the preview (F5), camera images and
  drawings with *Fill colors*. To hide it, use *View → Show Slicer Modifiers*,
  `camera(..., show_modifiers = false)` or `modifiers=off` in `// @sheet`. Use
  `#slicer_modifier(...)` to show the whole region shape.

## Extended CLI

In addition to standard OpenSCAD (`-o out.stl`, `--camera`, `-D`, …):

| option | what it does |
|---|---|
| `--export-cameras <prefix>` | batch render of **all `camera()` markers** → `<prefix>_<name>.png`. Honors view selection: `--model-view A` also renders cameras inside `view("A")`; `--all-model-views` goes through all views (view tag in the file name) |
| `--standard-views[=list]` | with `--export-cameras`: also renders views framed to fit the whole model, **no `camera()` needed** → `<prefix>_<view>.png`. `list` = `top,bottom,front,back,left,right,iso` or `all`; default `top,front,right,iso`. Uses `--imgsize` and `--projection`. If a `camera()` has the same name, the standard view gets the suffix `_2` |
| `--model-view <path>` | selects the active view; a nested view is given as a path, `assembly/exploded`. **Repeatable** = batch of selected views (one file per view). A single `--model-view` leaves the `-o` name unchanged |
| `--all-model-views` | exports **every `view()`** in the model, one file per view |
| `--default-model-views` | exports only the views that **opted in to the given export in the model**: `camera_export=true` for `--export-cameras`, `drawings_export=true` for `--export-drawing`, `model_export=true` for `-o`. The view tag is always in the file name. If no view is marked → a warning and no output (not an error, so that a CI matrix does not fail) |
| `--list-model-views[=text\|json]` | lists the model's views and their flags, then exits (parse only) — for a **CI matrix job** |
| `--export-drawing <prefix>` | **technical drawing** (orthographic views + dimensions + sections) of the selected views → `<prefix>[_view].<fmt>`. `--drawing-format svg\|pdf\|png\|dxf` (default svg), `--drawing-dpi N` = PNG resolution (default 96; reduced for a huge sheet so that the PNG does not exceed 32000 px per side / 2^28 px). The sheet always expands to fit **everything drawn** (dimensions, labels, freely placed details/sections); nothing is cropped. Honors `--model-view`/`--all-model-views`. Needs Qt and an X display (without one, run under `xvfb-run`) |
| `-o model.obj` | OBJ **+ a companion `.mtl`** with colors from `color()` (for Blender) |

In a batch, the view tag is inserted into the output name: `out.stl` → `out_pcb.stl`,
`out_assembly_exploded.stl`. The same applies to `--summary-file` (each view has its own
JSON), and `-d deps.d` lists the file names actually written.

View and camera names are **sanitized** in file names: diacritics are transliterated to
ASCII, and spaces and other characters outside `[A-Za-z0-9._-]` become `_`
(`view("Café table")` → `out_Cafe_table.svg`, `camera(name="Front view")` →
`cam_Front_view.png`). If two names sanitize to the same tag, the second one gets the
suffix `_2`. The `<prefix>` you supply is left unchanged.

Precedence for view selection: `--all-model-views` > `--model-view` >
`--default-model-views` (combining them = a warning that `--default-model-views` is
ignored).

### Which views to export (flags in the model)

Each `view()` can declare which batch exports it belongs to — three independent optional
parameters, all `false` by default:

```scad
view(name = "assembly", camera_export = true)                      { … }  // camera images only
view(name = "whole",    drawings_export = true)                    { … }  // drawing only
view(name = "pcb",      drawings_export = true, model_export = true) { … } // drawing + STL
view(name = "debug")                                               { … }  // nothing
```

The flags are read from the AST, so they must be a **literal** `true`/`false` — a value
computed from a variable is read as `false` for view selection.

A view name is a **label, not an identity**: *all* blocks with that name are active at once
(a module called twice, every `for` iteration, two blocks with the same name). View
enumeration respects this — it also walks the bodies of called user modules (including
modules from `use <lib.scad>`) and both `if`/`else` branches, and **lists/exports each view
path only once**. A module called inside `view("outer")` yields the nested path
`outer/<its view>`.

> **Note:** `--view` remains the original viewport display option (axes/edges/…);
> model view selection is therefore `--model-view`.

Examples:

```bash
# render all cameras
openscad model.scad --export-cameras out                     # out_<name>.png

# one view to STL / all views at once
openscad model.scad --model-view pcb            -o pcb.stl
openscad model.scad --model-view assembly/exploded -o exploded.stl
openscad model.scad --all-model-views           -o out.stl   # -> out_<view>.stl

# colored OBJ for Blender
openscad model.scad -o model.obj

# technical drawing (dimensions!) to SVG/PNG — needs Qt and an X display; without one use xvfb-run
# (QT_QPA_PLATFORM=offscreen is not enough, it crashes)
xvfb-run -a openscad model.scad --export-drawing out --model-view pcb           # out_pcb.svg
xvfb-run -a openscad model.scad --export-drawing out --all-model-views --drawing-format pdf

# CI: only what the model has marked (see flags above)
openscad model.scad -o out.stl                --default-model-views  # model_export
xvfb-run -a openscad model.scad --export-cameras cam --default-model-views     # camera_export
xvfb-run -a openscad model.scad --export-drawing dwg --default-model-views     # drawings_export

# list views for a matrix job
openscad model.scad --list-model-views          # pcb<TAB>drawings_export,model_export
openscad model.scad --list-model-views=json | jq -r '.[]|select(.camera_export)|.path'
```

Using the fork from a Claude Code session on your own model:
[`doc/modeling-with-claude.md`](doc/modeling-with-claude.md).

A ready-made workflow template: [`doc/ci/render-views.yml`](doc/ci/render-views.yml)
(deliberately **not** in `.github/workflows/`, so that it does not run in this repo —
copy it into your own project alongside your model).

### Headless build (for CI / GitHub Actions)

The CLI + model extensions (`view()`, `--model-view`, `--export-cameras`, geometry
exports) also run **without the Qt GUI**, in a much smaller build with few dependencies.
The recommended variant keeps **OpenGL enabled** so that **camera rendering** works:

```bash
cmake -B build -G Ninja -DEXPERIMENTAL=1 -DCMAKE_BUILD_TYPE=Release -DHEADLESS=ON
cmake --build build -j"$(nproc)"
```

- `-DHEADLESS=ON` leaves out the Qt GUI frontend (Cameras/Drawing docks, editor). **No
  Qt**, ~50 libraries instead of ~120; camera rendering (`--export-cameras`, `-o *.png`)
  **works** through offscreen GL (`OffscreenView`).
- `-DNULLGL=ON` (in addition) also leaves out OpenGL → the **fewest** dependencies, but
  **camera/PNG rendering stops working**; only the geometry outputs remain
  (STL/OFF/3MF/OBJ/CSG/DXF/SVG) + `--model-view`/`--all-model-views`.
- Camera rendering needs a **GL context** → in CI, run it under `xvfb-run` (Mesa/EGL with
  a GLX fallback), e.g. `xvfb-run -a openscad --export-cameras out model.scad`.
- Interactive drawings/dimensions and the GUI view selector are part of the GUI → not
  available in headless builds; batch export of views with `--model-view` works.

**Portable AppImage** — two variants via `scripts/make-appimage.sh` (Docker,
Ubuntu 22.04 → glibc 2.35):

```bash
scripts/make-appimage.sh              # full GUI version
scripts/make-appimage.sh --headless   # CLI + GL (no Qt GUI), suffix _headless
```

---

<sub>⬆ The documentation above covers this fork. The original (upstream) OpenSCAD README follows below.</sub>

---

[![GitHub (master)](https://img.shields.io/github/checks-status/openscad/openscad/master.svg?logo=github&label=build&logoColor=black&colorA=f9d72c&style=plastic)](https://github.com/openscad/openscad/actions)
[![CircleCI (master)](https://img.shields.io/circleci/project/github/openscad/openscad/master.svg?logo=circleci&logoColor=black&colorA=f9d72c&style=plastic)](https://circleci.com/gh/openscad/openscad/tree/master)
[![Coverity Scan](https://img.shields.io/coverity/scan/2510.svg?colorA=f9d72c&logoColor=black&style=plastic)](https://scan.coverity.com/projects/2510)

[![Visit our IRC channel](https://kiwiirc.com/buttons/irc.libera.chat/openscad.png)](https://kiwiirc.com/client/irc.libera.chat/#openscad)

# What is OpenSCAD?
<p><a href="https://opencollective.com/openscad/donate"><img align="right" src="https://opencollective.com/openscad/donate/button@2x.png?color=white" width="200"/></a>

OpenSCAD is a software for creating solid 3D CAD objects. It is free software and
available for Linux/UNIX, MS Windows and macOS.</p>

Unlike most free software for creating 3D models (such as the famous
application Blender), OpenSCAD focuses on the CAD aspects rather than the
artistic aspects of 3D modeling. Thus this might be the application you are
looking for when you are planning to create 3D models of machine parts but
probably not the tool for creating computer-animated movies.

OpenSCAD is not an interactive modeler. Instead it is more like a
3D-compiler that reads a script file that describes the object and renders
the 3D model from this script file (see examples below). This gives you, the
designer, complete control over the modeling process and enables you to easily
change any step in the modeling process or make designs that are defined by
configurable parameters.

OpenSCAD provides two main modeling techniques: First there is constructive
solid geometry (aka CSG) and second there is extrusion of 2D outlines. As the data
exchange format for these 2D outlines Autocad DXF files are used. In
addition to 2D paths for extrusion it is also possible to read design parameters
from DXF files. Besides DXF files OpenSCAD can read and create 3D models in the
STL and OFF file formats.

# Contents

- [Getting Started](#getting-started)
- [Documentation](#documentation)
    - [Building OpenSCAD](#building-openscad)
        - [Prerequisites](#prerequisites)
        - [Getting the source code](#getting-the-source-code)
        - [Building for macOS](#building-for-macos)
        - [Building for Linux/BSD](#building-for-linuxbsd)
        - [Building for Linux/BSD on systems with older or missing dependencies](#building-for-linuxbsd-on-systems-with-older-or-missing-dependencies)
        - [Building for Windows](#building-for-windows)
        - [Compilation](#compilation)

# Getting started

You can download the latest binaries of OpenSCAD at
<https://www.openscad.org/downloads.html>. Install binaries as you would any other
software.

When you open OpenSCAD, you'll see three frames within the window. The
left frame is where you'll write code to model 3D objects. The right
frame is where you'll see the 3D rendering of your model.

Let's make a tree! Type the following code into the left frame:

```scad
cylinder(h = 30, r = 8);
```

Then render the 3D model by hitting F5. Now you can see a cylinder for
the trunk in our tree. Now let's add the bushy/leafy part of the tree
represented by a sphere. To do so, we will union a cylinder and a
sphere.

```scad
union() {
    cylinder(h = 30, r = 8);
    sphere(20);
}
```

But, it's not quite right! The bushy/leafy are around the base of the
tree. We need to move the sphere up the z-axis.

```scad
union() {
    cylinder(h = 30, r = 8);
    translate([0, 0, 40]) sphere(20);
}
```

And that's it! You made your first 3D model! There are other primitive
shapes that you can combine with other set operations (union,
intersection, difference) and transformations (rotate, scale,
translate) to make complex models! Check out all the other language
features in the [OpenSCAD
Manual](https://en.wikibooks.org/wiki/OpenSCAD_User_Manual).

# Documentation

Have a look at the OpenSCAD Homepage (https://www.openscad.org/documentation.html) for documentation.

## Building OpenSCAD

To build OpenSCAD from source, follow the instructions for the
platform applicable to you below.

### Prerequisites

To build OpenSCAD, you need some libraries and tools. The version
numbers in brackets specify the versions which have been used for
development. Other versions may or may not work as well.

If you're using a newer version of Ubuntu, you can install these
libraries from aptitude. If you're using Mac, or an older Linux/BSD, there
are build scripts that download and compile the libraries from source.
Follow the instructions for the platform you're compiling on below.

* A C++ compiler supporting C++17
* [cmake (3.5 ->)](https://cmake.org/)
* [Qt (5.15 ->)](https://qt.io/)
* [QScintilla2 (2.9 ->)](https://riverbankcomputing.com/software/qscintilla/)
* [CGAL (5.4 ->)](https://www.cgal.org/)
 * [GMP (5.x)](https://gmplib.org/)
 * [MPFR (3.x)](https://www.mpfr.org/)
* [boost (1.70 ->)](https://www.boost.org/)
* [OpenCSG (1.4.2 ->)](http://www.opencsg.org/)
* [GLEW (1.5.4 ->)](http://glew.sourceforge.net/)
* [Eigen (3.x)](https://eigen.tuxfamily.org/)
* [glib2 (2.x)](https://developer.gnome.org/glib/)
* [fontconfig (2.10 -> )](https://fontconfig.org/)
* [freetype2 (2.4 -> )](https://freetype.org/)
* [harfbuzz (0.9.19 -> )](https://www.freedesktop.org/wiki/Software/HarfBuzz/)
* [libzip (0.10.1 -> )](https://libzip.org/)
* [Bison (2.4 -> )](https://www.gnu.org/software/bison/)
* [Flex (2.5.35 -> )](http://flex.sourceforge.net/)
* [pkg-config (0.26 -> )](https://www.freedesktop.org/wiki/Software/pkg-config/)
* [double-conversion (2.0.1 -> )](https://github.com/google/double-conversion/)

For the test suite, additional requirements are:
* Python3 (3.9 -> )
* [Ghostscript (10.x ->)](https://www.ghostscript.com/index.html)
* [Catch2 (3.0 ->)](https://github.com/catchorg/Catch2)

### Getting the source code

Install git (https://git-scm.com/) onto your system. Then run a clone:

    git clone https://github.com/openscad/openscad.git

This will download the latest sources into a directory named `openscad`.

To pull the various submodules, do the following:

    cd openscad
    git submodule update --init --recursive

### Contributing Changes

You can create an issue to plan and discuss your change by visiting https://github.com/openscad/openscad/issues.

If you want to work on an existing issue and plan to contribute changes via a PR later, you can assign the issue to yourself by commenting:

`/assign-me`

in a comment on the issue.

### Building for macOS

Prerequisites:

* Xcode
* automake, libtool, cmake, pkg-config, wget, meson, python-packaging (we recommend installing these using Homebrew)

Install Dependencies:

After building dependencies using one of the following options, follow the instructions in the *Compilation* section.

1. **From source**

    Run the script that sets up the environment variables:

        source scripts/setenv-macos.sh

    Then run the script to compile all the dependencies:

        ./scripts/macosx-build-dependencies.sh

2. **Homebrew** (assumes [Homebrew](https://brew.sh/) is already installed)

        ./scripts/macosx-build-homebrew.sh

### Building for Linux/BSD

First, make sure that you have git installed (often packaged as 'git-core'
or 'scmgit'). Once you've cloned this git repository, download and install
the dependency packages listed above using your system's package
manager. A convenience script is provided that can help with this
process on some systems:

    sudo ./scripts/uni-get-dependencies.sh qt6

After installing dependencies, check their versions. You can run this
script to help you:

    ./scripts/check-dependencies.sh

Take care that you don't have old local copies anywhere (`/usr/local/`).
If all dependencies are present and of a high enough version, skip ahead
to the Compilation instructions.

### Building for Linux/BSD on systems with older or missing dependencies

If some of your system dependency libraries are missing or old, then you
can download and build newer versions into `$HOME/openscad_deps` by
following this process. First, run the script that sets up the
environment variables.

    source ./scripts/setenv-unibuild.sh

Then run the script to compile all the prerequisite libraries above:

    ./scripts/uni-build-dependencies.sh

Note that huge dependencies like gcc, qt, or glib2 are not included
here, only the smaller ones (boost, CGAL, opencsg, etc). After the
build, again check dependencies.

    ./scripts/check-dependencies.sh

After that, follow the Compilation instructions below.

### Building on Nix

A [development Nix shell](scripts/nix) is included for local, incremental compilation.

### Building for Windows

OpenSCAD for Windows is usually cross-compiled from Linux. If you wish to
attempt an MSVC build on Windows, please see this site:
https://en.wikibooks.org/wiki/OpenSCAD_User_Manual/Building_on_Windows

MSVC build support has been added to OpenSCAD. For instructions on how to build it,
refer to [building with MSVC](doc/win-build.md).

To cross-build, first make sure that you have all necessary dependencies
of the MXE project ( listed at https://mxe.cc/#requirements ). Don't install
MXE itself, the scripts below will do that for you under `$HOME/openscad_deps/mxe`

Then get your development tools installed to get GCC. Then after you've
cloned this git repository, start a new clean bash shell and run the
script that sets up the environment variables.

    source ./scripts/setenv-mingw-xbuild.sh 64

Then run the script to download & compile all the prerequisite libraries above:

    ./scripts/mingw-x-build-dependencies.sh 64

Note that this process can take several hours, and tens of gigabytes of
disk space, as it uses the [https://mxe.cc](https://mxe.cc) system to cross-build many
libraries. After it is complete, build OpenSCAD and package it to an
installer:

    ./scripts/release-common.sh mingw64

For a 32-bit Windows cross-build, replace 64 with 32 in the above instructions.

### Building for WebAssembly

We support building OpenSCAD headless for WebAssembly w/ Emscripten, using a premade Docker image built in [openscad/openscad-wasm](https://github.com/openscad/openscad-wasm) (which also has usage examples)

#### Browser

The following command creates `build-web/openscad.wasm` & `build-web/openscad.js`:

```bash
./scripts/wasm-base-docker-run.sh emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Debug -DEXPERIMENTAL=1
./scripts/wasm-base-docker-run.sh cmake --build build-web -j2
```

[openscad/openscad-playground](https://github.com/openscad/openscad-playground) uses this WASM build to provide a [Web UI](https://ochafik.com/openscad2/) with a subset of features of OpenSCAD.

> [!NOTE]
> With a debug build (`-DCMAKE_BUILD_TYPE=Debug`), you can set C++ breakpoints in Firefox and in Chrome (the latter [needs an extension](https://developer.chrome.com/docs/devtools/wasm)).

#### Standalone node.js build

The following command creates `build-node/openscad.js`, which is executable (requires `node`):

```bash
./scripts/wasm-base-docker-run.sh emcmake cmake -B build-node -DWASM_BUILD_TYPE=node -DCMAKE_BUILD_TYPE=Debug -DEXPERIMENTAL=1
./scripts/wasm-base-docker-run.sh cmake --build build-node -j2
build-node/openscad.js --help
```

> [!NOTE]
> With a debug build (`-DCMAKE_BUILD_TYPE=Debug`), you can set C++ breakpoints in VSCode + Node ([needs an extension](https://code.visualstudio.com/docs/nodejs/nodejs-debugging#_debugging-webassembly)).

#### node.js module build

The following command creates `build-node/openscad.js`, which is a node module that can be imported into other node programs:

```bash
./scripts/wasm-base-docker-run.sh emcmake cmake -B build-node -DWASM_BUILD_TYPE=node-module -DCMAKE_BUILD_TYPE=Debug -DEXPERIMENTAL=1
./scripts/wasm-base-docker-run.sh cmake --build build-node -j2
```

Example usage:

```js
import OpenSCAD from "./build-node/openscad.js";

const instance = await OpenSCAD({
    noInitialRun: true,
    print: (text) => {
        console.debug('stdout: ' + text);
    },
    printErr: (text) => {
        console.debug('stderr: ' + text);
    },
});

const inFile = "model.scad";
const outFile = "model.stl";

instance.callMain([
    inFile,
    "-o", outFile,
    "--backend=manifold",
    "--export-format=binstl",
]);

// Model is now generated
```

### Compilation

First, run `cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DEXPERIMENTAL=1` to generate a Makefile in the `build` folder.
Without `CMAKE_BUILD_TYPE`, CMake adds no optimization flags and the build is much slower; use `Debug` instead of `RelWithDebInfo` for a debug build.

Then run `cmake --build build`. Finally, on Linux you might run `cmake --install build` as root.

If you had problems compiling from source, raise a new issue in the
[issue tracker on the github page](https://github.com/openscad/openscad/issues).

This site and it's subpages can also be helpful:
https://en.wikibooks.org/wiki/OpenSCAD_User_Manual/Building_OpenSCAD_from_Sources

Once built, you can run tests with `ctest` from the `build` directory.

Note: Both `cmake --build` and `ctest` accepts a `-j N` argument for distributing the load over `N` parallel processes.

### Running CI workflows locally

*   Install [circleci-cli](https://circleci.com/docs/2.0/local-cli/) (you'll need an API key)

    *Note*: we also use GitHub Workflows, but only to run tests on Windows (which we cross-build for in the Linux-based CircleCI workflows below). Also, [act](https://github.com/nektos/act) doesn't like our submodule setup anyway.

*   Run the CI jobs

	```bash
	# When "successful", these will fail to upload at the very end of the workflow.
	circleci local execute --job  openscad-mxe-64bit
	circleci local execute --job  openscad-mxe-32bit
	circleci local execute --job  openscad-appimage-64bit
	```

	*Note*: openscad-macos can't be built locally.

*   If/when GCC gets randomly killed, give docker more RAM (e.g. 4GB per concurrent image you plan to run)

*   To debug the jobs more interactively, you can go the manual route (inspect .circleci/config.yml to get the actual docker image you need)

	```bash
	docker run --entrypoint=/bin/bash -it openscad/mxe-x86_64-gui:latest
	```

	Then once you get the console:

	```bash
	git clone https://github.com/%your username%/openscad.git workspace
	cd workspace
	git checkout %your branch%
	git submodule init
	git submodule update

	# Then execute the commands from .circleci/config.yml:
	#    export NUMCPU=2
	#    ...
	#    ./scripts/release-common.sh -snapshot -mingw64 -v "$OPENSCAD_VERSION"
	```
