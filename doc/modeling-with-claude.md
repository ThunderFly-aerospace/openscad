# Working on a model with this fork (guide for a Claude Code session)

For a session in **another repository** that holds the `.scad` model. To use it, add this to the
model repo's `CLAUDE.md` (adjust the path):

```
OpenSCAD: use the fork in /home/kaklik/repos/TF/openscad, read its doc/modeling-with-claude.md first.
```

## Which binary

- `<fork>/scripts/openscad-headless.sh` — for all CLI work. Runs `<fork>/build/openscad` on a private
  virtual display: no windows, works without a desktop. Same arguments as `openscad`.
- `<fork>/build/openscad model.scad` — GUI for the user (Cameras and Drawing docks, view selector).
- **Not plain `openscad`**: the one in `PATH` is usually the distribution's 2021.01. It ignores `view()`,
  `camera()`, `bend()` etc. with a mere "Ignoring unknown module" warning, so the geometry is silently wrong.

Language reference: "Cheatsheet" and the following sections of `<fork>/README.md`, up to "The original
(upstream)". The rest of that README is upstream's.

## Loop for an edit

```bash
OS=<fork>/scripts/openscad-headless.sh; OUT=$(mktemp -d)
$OS model.scad --list-model-views                                   # which views exist
$OS model.scad --model-view NAME -o $OUT/m.stl --summary all        # geometry, bounding box
$OS model.scad --model-view NAME --export-cameras $OUT/cam          # images from camera() markers
$OS model.scad --model-view NAME --export-cameras $OUT/cam --standard-views --imgsize 1000,800  # + top, front, right, iso; no camera() needed
$OS model.scad --model-view NAME --export-drawing $OUT/dwg --drawing-format png            # dimensions
```

1. Export **before** the edit too, and compare the bounding box and images with the result.
2. Read all of the output: rc is 0 even with `WARNING` (unknown module/variable, torn `bend()`, skipped slicer
   key). Add `--hardwarnings` to make the first warning fail the run.
3. Look at the PNG, do not judge the geometry from the code alone.
4. Need several angles? Do not run `-o p.png --camera ...` repeatedly, each run computes the model again.
   Use one `--export-cameras $OUT/cam --standard-views` run; for custom angles see "Many images from one
   evaluation" in `<fork>/README.md`.

## Things that go wrong

- `--export-cameras` ignores `-o` and `-p`/`-P`: export geometry in a separate run, set variables with `-D`.
  `--imgsize` applies only to `--standard-views`. With neither `camera()` nor `--standard-views`, nothing is
  written and rc is still 0.
- Without `--model-view` only the geometry **outside** `view()` is exported. If there is none: "Current top level
  object is empty", rc 1.
- `// @dim`, `// @sheet`, `// @detail`, `// @label` comments are drawing data written by the GUI, and a dimension
  inside a `view()` block belongs to that view. Do not delete, reformat or move them; when renaming a `dimref()`
  or `label()`, rename it in the comments too.
- The user may have the file open in the GUI: re-read it before editing.
- Do not define empty stub modules named `camera`, `view`, `bend`, … in the model, they override the builtins.
- `view()` export flags must be literal `true`/`false`.
- `slicer_modifier()` reaches only `.3mf`; colors reach `.obj`+`.mtl`, `.3mf` and `.off`, not `.stl`.
- `bend()`: set `$fn` explicitly; for imported boards with components use `zlim` + `glue`.
