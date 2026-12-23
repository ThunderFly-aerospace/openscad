# STATE — implementation status from Phase 15 (`view()`) on

Design and decisions: see `ROADMAP.md`. This file holds the **implementation status** (what is done/verified, what
remains). "Fáze N" in older commits and code comments = "Phase N".

# Phase 15 — `view()` (switchable views)

## Semantics (decided)
- `view("name"){ … }` = structural container; **re-instantiation** on switch (inactive block = 0 children = invisible), NOT
  a visibility filter.
- Active = one node of the view tree; render = common + ancestors-and-self; **accumulation downwards** (outer ⊂ inner),
  geometry and annotations alike.
- Default = **root** (common only = behavior without views); auto-move to the first child only when the root is empty.
- Mechanics: special variable **`$view` = vector of strings** = remaining active path from this point down. `view("x")`
  matches when `$view[0]=="x"`; then instantiates children with `$view := $view[1:]`. Default `[]` → nothing matches → root.
- Annotations are scoped **structurally by the enclosing `view()` block** (line range from the AST, path-aware), no `view=`
  key. Views are enumerated from the **AST** (rootFile scope), not the instantiated tree → works for inactive/nested ones and
  across `include`. v1: only literal `view("name")`.

## Steps
- [x] **15A** builtin `view()` + `ViewNode` (transparent container) + registration + `$view` default + NodeVisitor + CMake.
      Test: dump/echo `view-node` GREEN. Verified: default root = common only; `-D '$view=["a"]'` activates a branch; nesting
      accumulates downwards; empty view is graceful (STL/PNG OK).
- [x] **15B** active path → re-instantiation. DONE. `$view` = vector of strings; injected via `RenderVariables.viewPath`. Test
      `dump-view-active` green.
- [x] **15C** `collectViews` (AST) → combo selector in the editor toolbar
      (`setupViewSwitcher`/`refreshViewSwitcher`/`onViewSwitcherChanged`), hidden without views. Build+smoke (Xvfb) OK; live
      clicking = user visual check.
- [x] **15D** annotation scoping: `src/gui/ViewScope.{h,cc}` (pure, unit test `ViewScope_test.cc`, 26 assertions) —
      brace-matching blocks, ownerPath, isPrefix. `refreshDrawingViews` filters dimensions/labels + per-view `// @sheet`.
- [x] **15E** write-back: `insertAnnotationLine` writes `// @dim`/`// @label`/`// @sheet` inside the active block (root→EOF);
      `onDrawingSheetSettingsChanged` replaces the sheet owned by the active view.
- [x] **15F** headless: `--model-view A` / `--model-view A --model-view B` / `--all-model-views`, one file per view (tag in the
      name; a single one keeps -o). Verified on STL exports (single/list/all/nested).

## Key files
- `src/core/ViewNode.{h,cc}` — `ViewNode` + `builtin_view` (re-instantiation) + `collectViews(SourceFile*)` (AST walk,
  path-aware, literal names).
- `src/core/Builtins.cc` — extern+registration+`$view` default (empty Vector).
- `src/core/NodeVisitor.h` — `Visitor<ViewNode>` forward to AbstractNode.
- `src/core/RenderVariables.{h,cc}` — `viewPath` → `$view`.
- `src/openscad.cc` — `--model-view`/`--all-model-views`, `CommandLine.modelViews/allModelViews`, view-spec loop in `cmdline()`.
- `src/gui/MainWindow.{h,cc}` — `viewSwitcher`/`activeViewPath`, `setRenderVariables` sets viewPath, `csgRender()` calls
  `refreshViewSwitcher()`.
- `tests/data/scad/misc/view-node.scad`, `view-active.scad` + registration in tests/CMakeLists.

## IMPORTANT finding for 15D/E
- Per-view **geometry of drawings and cameras comes for free**: both project `rootNode`, which reflects the active view.
  15D/E are only about **annotations**: per-view scoping of `// @sheet` and writing dimensions inside the block. A global
  dimension is drawn when its `dimref` exists in the active tree (working basis).
- For 15D: `collectViews` gives `ViewInfo{path, firstLine, lastLine, fullPath}` — bucketing an annotation = find the deepest
  `ViewInfo` with the same `path` (file) and `firstLine<=line<=lastLine`. NOTE: verify that `mi->location().lastLine()` reaches
  the `}` (otherwise compute from the children's max lastLine).
- For 15E: `// @dim` used to be appended at EOF (`onDrawingAnchorClicked` etc. in MainWindow); the target became the end of the
  active `view()` block.

## Working notes
- Branch: `cam_and_drawings`. Build: `cmake --build build -j6`; tests
  `cd build && xvfb-run -a ctest -R <r> --output-on-failure`. Commit only on request.
- Patterns: `CameraNode`/`SectionNode` (marker), `BendNode` (container+VISITABLE), `control.cc` `builtin_if`/`builtin_for`
  (signature `(inst, context)` + `Children(inst->scope, childCtx).instantiate(node)`), `RenderVariables.cc` (special variable
  injection), `Builtins.cc:124-148` (`$vp*` defaults).

# Phase 16 — per-view CLI cameras + CLI drawing
- [x] **16A per-view/all CLI cameras** DONE. `export_cameras` in `openscad.cc` rewritten as a loop over views; shared
      `resolveViewSpecs` (dedup with `cmdline`). `--export-cameras` honors `--model-view`/`--all-model-views` (cameras inside
      `view()` blocks; view tag in batch names). Verified +36 tests.
- [x] **16B CLI drawing (SVG/PDF/PNG/DXF)** DONE. Low-risk path: the CLI reuses the whole GUI pipeline through a **headless
      MainWindow** (offscreen QApplication), so `refreshDrawingViews` stayed untouched (16B-2 not needed).
      - 16B-1: `DrawingViewDock.cc` — `renderToFile`→file-scope `renderSheetToFile` (+PNG), public `exportDrawingSheet(...)` and
        `exportToPath(path)`; `exportDrawing` = thin wrapper. Public methods in `.h`.
      - 16B-3: `MainWindow::exportDrawingHeadless(modelViews, all, prefix, ext)` (synchronous `actionRenderPreview` per view →
        `dock->exportToPath`). `gui()` + `CliDrawingExport` (openscad_gui.{h,cc}) → `QTimer::singleShot`. `openscad.cc`:
        `--export-drawing`/`--drawing-format`/`--drawing-dpi` routes to `gui()` (guard `#ifndef OPENSCAD_NOGUI`).
      - `renderSheetToFile` expands the sheet to the bbox of all drawn primitives (dimensions, labels, `at=` tiles also at
        negative coordinates, +5 mm) — the layout counts only view geometry, so dimensions past the edge used to be cropped. PNG is
        capped at 32000 px/side and 2^28 px (lowers dpi with a warning).
      - File names from `view()`/`camera(name=)` go through `sanitizedViewTag` / `sanitizeFilenamePart`
        (`src/utils/filename_utils.*`, `g_str_to_ascii`), collisions → `uniqueFilename` (`_2`, `_3`). The prefix is not sanitized.
      - Verified under xvfb: `--model-view a` → out_a.svg (25 polylines+text); PNG 325×280; `--all-model-views` → both views. Full
        ctest green (9 flaky images, OK serially).

# Phase 17 — per-view export flags (CI) ✅ DONE (2026-08-12)

Motivation: a GitHub Action should produce **only a selected subset** of outputs from a model — camera images for some views, a
drawing for others, STL for others. Solved by three independent flags directly on `view()` (default `false`), so the decision is in the
model, not the CI script:

```scad
view(name = "pcb", camera_export = false, drawings_export = true, model_export = true) { … }
```

- `src/core/ViewNode.{h,cc}` — `ViewNode::{camera_export,drawings_export,model_export}` (+ in `toString()`, so visible in the dump),
  `ViewInfo::{cameraExport,drawingsExport,modelExport}` read from the AST (`literalBoolArg`, **literal** `true`/`false` **only**), `enum
  ViewExportKind` + `viewIsDefaultFor()` (shared by core and GUI).
- `src/openscad.cc` — `--default-model-views` (meaning depends on the running export: cameras/drawings/model), `resolveViewSpecs(...,
  defaultModelViews, kind)`; `--list-model-views[=text|json]` (`list_model_views()`, parse only) for a matrix job. Precedence
  `--all-model-views` > `--model-view` > `--default-model-views` (else a warning). Nothing marked = warning, no output, **rc 0** (so the
  CI matrix does not fail on a model lacking that type).
- Batch side fixes: `--summary-file` is tagged per view (each view used to overwrite it) and `-d deps.d` lists **actually written** names
  (`CommandLine::writtenFiles`, including animation frames) instead of the `-o` template.
- `src/gui/MainWindow.{h,cc}` + `openscad_gui.{h,cc}` — `exportDrawingHeadless(..., defaultModelViews, ...)` filters by
  `drawings_export`; `CliDrawingExport::defaultModelViews`.
- Tests: `tests/data/scad/misc/view-defaults.scad` + `dump-view-defaults`, `list-view-defaults`, `list-view-defaults-json` (STDIO =
  stdout comparison). Golden files verified by hand; they also pin that `camera_export = <variable>` reads as `false` from the AST.
- Verified on a model with 5 views: `-o` → `out_pcb.stl` + `sum_pcb.json` + deps; `--export-cameras` → `cam_case_iso.png`,
  `cam_assembly_exploded_top.png`; `--export-drawing` (xvfb) → `dwg_pcb.svg`, `dwg_case.svg`; negative cases (nothing marked / combined
  flags) warn.

### 17B — view enumeration: modules, if/else, duplicates (2026-08-12)

Found while analyzing "what happens to `view()` in a loop / module": **instantiation** was always right (name = label, not identity → all
occurrences active at once), but **`collectViews` (AST walk)** had three holes that hit CI directly:

| case | before | now |
|---|---|---|
| `view` in a `module` (even called repeatedly) | **not found** → `--default-model-views` silently nothing | found (via definition lookup) |
| `view` in a module from `use <lib.scad>` | not found | found (mirrors `FileContext::lookup_local_module`) |
| `view` in an `else` branch | not found (`else_scope` not walked) | found (both branches) |
| 2 blocks of the same name | 2 records → exported twice to the same file | 1 (dedup by path) |
| `view` in a `for` | OK (1 record, all iterations active) | unchanged |

- `ViewNode.cc`: `struct ViewWalk` (scope stack + `usedlibs` file + recursion guard + memo `walkedBodies` against an exponential walk with
  many calls), `lookupUserModule()` (innermost scope first, then `SourceFileCache` over `usedlibs`), `collectViewsInModule()` (descends into
  the body with the scope chain of the **definition**, not the call), walks `IfElseModuleInstantiation::getElseScope()`.
- `uniqueViewPaths(views)` (first occurrence per path) — **deliberately outside `collectViews`**, because GUI annotation scoping
  (`ViewScope`, `ownerPath`) needs *all* occurrences for line ranges. Applied in `resolveViewSpecs`, `list_model_views`,
  `MainWindow::exportDrawingHeadless`.
- A module called inside `view("outer")` → path `outer/<view>` (verified).
- Test `tests/data/scad/misc/view-scopes.scad` (+ `view-lib.scad` for `use<>`) and `list-view-scopes`. With it a new **`STDOUT`** option in
  `add_cmdline_test` (`tests/cmake/TestFunctions.cmake`) — compares stdout, but with the real input file (stdin could not resolve a `use <>`
  path).

- `doc/ci/render-views.yml` — workflow template (**outside** `.github/workflows/`, so it does not run in this repo): three steps with
  `--default-model-views` + a matrix job variant via `--list-model-views=json | jq`. Note: `--export-drawing` needs the **full (Qt)
  AppImage**, cameras/geometry work with `_headless` too.

# Log
- 2026-07-27: 15A/B/C/F DONE and tested (language core + GUI selector + headless). Full `ctest -j6` green (3 image fails = known llvmpipe
  flakiness, pass serially).
- 2026-07-27: 15D/E DONE. `src/gui/ViewScope.{h,cc}` + `ViewScope_test.cc` (26 assertions). `MainWindow`: dimension/label filter + per-view
  `// @sheet` in `refreshDrawingViews`; `insertAnnotationLine` (writes into the block); sheet write replaces the one owned by the active view.
  Full `ctest -j6` = 2 image fails, pass serially (llvmpipe). GUI smoke with annotations in a block without a crash. **ALL OF PHASE 15 DONE.**
  - Not automated (GUI only, user to verify): visuals of per-view dimensions/`// @sheet` in the Drawing dock and that a clicked dimension
    physically lands in the right block; live round trip of dimensions/selector.
- 2026-08-18: Phase 14C DONE — `bend(..., glue = <tolerance>)` holds disconnected imported STLs together (vertex×triangle proximity as a second
  cohesion relation; `glue = 0` = unchanged). Description and decisions in `ROADMAP.md` 14C.
- 2026-10-15: merge of upstream `openscad/master` (126 commits; only conflict `GLView::setupCamera` — our near/far now goes through upstream
  `local_gluPerspective`).
- 2026-10-15: Phase 18 DONE — `slicer_modifier()` (PrusaSlicer modifiers, negative volume, support blocker/enforcer) in 3MF export:
  `src/core/SlicerModifierNode.{h,cc}` (builtin + typed table of PrusaSlicer 2.9.2 keys), `src/io/slicer_volumes.{h,cc}` (collection, one object
  with triangle ranges, `Metadata/Slic3r_PE_model.config`), branches in `export_3mf_v1/v2.cc`; filled in the CLI, GUI 3MF export and "send to
  slicer". Tests `dump/echo-slicer-modifier`, `export-3mf_3mf-slicer-modifier`, unit `[slicer]`. Verified by a PrusaSlicer 2.9.2 round trip.
  Description and decisions in `ROADMAP.md` "Phase 18".
- 2026-10-15: `camera()` images and ortho drawing views do not draw modifiers (`CsgInfo::compile_products(tree, false)`); 3MF tests also
  verified against lib3mf 2.4.1 (`build-lib3mf2/`, 65/65). Followed by 18D (colored intersection, visible by default, can be hidden) —
  `ROADMAP.md`.
- 2026-10-15: 18D DONE — intersection model ∩ `slicer_modifier` in color (`color=`, else purple) in F5, camera images and drawings; visible by
  default, hide with *View → Show Slicer Modifiers*, `camera(show_modifiers=false)`, `// @sheet … modifiers=off` + "Slicer modifiers" checkbox in
  the dock. Whole shape via `#`. Details in `ROADMAP.md` 18D.
- 2026-12-23: merge of upstream `openscad/master` (205 commits, `c7cd1ba47`); conflicts in `export.cc`, `export_3mf_v2.cc`,
  `tests/CMakeLists.txt`. Full ctest 2952/2952, unit and GUI tests, 3MF tests also against lib3mf 2.4.1.
- 2026-12-23: docs in English; README examples run against the build and corrected (camera prefix, `glue` example, X display for
  drawings). Known: `--export-drawing` with `QT_QPA_PLATFORM=offscreen` crashes in Qt (`QPlatformBackingStore::rhiFlush`, Qt 6.4.2) → use
  an X display/Xvfb. Added `scripts/openscad-headless.sh` and `doc/modeling-with-claude.md`.
