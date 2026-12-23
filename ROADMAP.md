# ROADMAP — OpenSCAD extensions (cameras + technical drawings)

Plan for features defined in the model source code. For a guide to the code see `CLAUDE.md`.

**Goal / motivation:** the author used to do both with external tools (camera renders outside
OpenSCAD; technical documentation in FreeCAD / its openscad branch), which is clumsy — everything
must be redone after every model change. Both features should live in the `.scad` source and update
with the model.

**Order (decided):** first **Phase 1 (cameras)** as a self-contained usable thing, then
**Phase 2 (drawings + dimensions)** step by step.

**Development branch:** `master`. Compatibility with stable = a harmless warning is enough (see
below).

**Terminology:** work is split into **phases** ("Fáze N" in older commits and code comments), with
numbered **steps** inside. Each phase includes its **tests** — it is not done until they are green.

**Line numbers:** references to existing code were updated on 2026-12-23. References marked † belong to
the problem analysis of a phase: they point into the code as it was then, since rewritten.

---

## Implementation status

- **Phase 0 (baseline)** — ✅ **DONE**. Master builds, `ctest` baseline green (2721 tests). Note: a
  handful of `preview-*`/`render-*` image tests are flaky under software GL (llvmpipe) with `-j`;
  they pass with `-j1` — not a regression.
- **Phase 1 (cameras)** — ✅ **DONE** (branch `cam_and_drawings`, 5 commits on top of `master`).
  Builtin `camera()`, invisible geometry, camera collection, matrix→view conversion, offscreen
  snapshot render (with `color()` colors), "Cameras" dock + Save PNG, wireframe frustums in 3D,
  `marker=`, frustums hidden in F6. Unit + regression (`dump/echo-camera-node`) tests green; also
  verified visually in the GUI.
  - Commits: `f934423bd` core+math+tests · `e58cdc857` engine+dock+F5 · `a88628d89` frustum ·
    `859caac72` `marker=` · `b359bb7ab` frustum hidden in F6.
  - Optional follow-up (outside steps 1–9): CLI `--export-cameras` (headless batch render, also
    unlocks a render regression test), GUI test of the dock.
- **Phase 2 (drawings + dimensions)** — ✅ **DONE** (scope A + B + `kvota=` sugar; only the
  **two-point length dimension** at this point; interactive anchor creation by clicking a bare
  surface ("C") and diameter/angle = later extensions).
  - **2A** (`dff6172c8`): "Drawing" dock with three ortho views (front/side/top),
    `render_ortho_view` (OpenCSG, colors kept), refresh after F5, Save Sheet.
  - **2B-1** (`4fa85cb64`): `dimref("name", kvota=…)` node + `collectDimrefs` (invisible, empty
    geometry); dump/echo tests.
  - **2B-2** (`17e2f866a`): parsing `// @dim A B [proj=…] [label=…]` + `kvota=` sugar; length
    recomputed from world positions; 2D overlay (points + dimensions) by world→pixel projection
    with the render's GL matrices.
  - **2B-3** (`21ae9d742`): click two points in a view → writes `// @dim` (projection from the
    view). Verified visually in the GUI.
  - **2C-1/2** (`d6bb8dce8`): offset dimensions — `offset=` in `@dim` (mm in the view plane),
    extension lines + arrows; **draggable** in 2D → on release `offset=` is written back to the
    source. Ortho render with a margin (fov=75) + label clamp so offset dimensions do not vanish
    past the edge.
  - **2C-3** (`e8a19803a`): dimref points (blue crosses) + dimension lines (red) also in the
    **main 3D view** (like camera frustums; hidden in F6).
- **Phase 3 (OBJ export with colors / `.mtl`)** — ✅ **DONE** (`dfd3a8b86`). `export_obj.cc` groups
  faces by color → companion `.mtl` (`newmtl`/`Kd`/`d`), `mtllib` reference. Colorless models +
  stdout stay **bit-identical**. Regression test `export-obj_color-export` green. **Verified in
  Blender 4.3.2** (headless import): OBJ+MTL → 1 mesh, 3 materials with correct colors including
  transparency (α=0.5). The 3MF path works in official blender.org builds ≥ 4.1 (Debian's `blender`
  dfsg package does not ship the 3MF addon).
- **Phase 4 (follow-ups)** — ✅ **DONE** (commits `Phase 4A/4B/4C/4D`). 4A CLI `--export-cameras`;
  4B measuring modes + duplicate anchors `A#i` + ⌀/R + angle + chain/running; 4C vector drawing
  (silhouette+crease, hidden-line via CPU depth buffer, SVG+DXF); 4D zoom/pan + right-click jump to
  source. Verified visually in the GUI; relevant regressions (dimref/camera/obj dump-echo) green.
- **Phase 14 (`bend()`)** — ✅ **DONE** (2026-07-23). Builtin `bend(at, r, angle, xlim, ylim, zlim)`
  bends imported STL too (nonlinear map below mesh level, which libraries like BOSL2 cannot do).
  Analytic C1 map, triangles split only in the bend band and at mask planes, detection of tears and
  minimum radius, face colors kept. **14B**: the rest of the model is classified by **mesh
  connectivity** — what hangs on the bent end moves rigidly with it (a wide plate behind a narrow
  rib), what hangs on the fixed part stays; disconnected shells go by their own position. 26 tests
  (dump/echo, images on both backends, export-stl, 11 unit tests) green.
- **Phase 15 (`view()`)** — ✅ **DONE** (2026-07-27; 15A–F). Language core + GUI selector + headless
  batch + structural annotation scoping. Views = named model states (`view("name"){ … }`): one
  active path in a **view tree**, re-instantiation on switch, accumulation **downwards** (outer
  geometry and annotations also apply inside). Default = **root** (common only, previous behavior).
  - **15A/B**: builtin `view()` + `ViewNode` (transparent container) + special variable `$view`
    (vector of strings = remaining active path); children are instantiated only on the active path,
    rebinding `$view := tail`. Tests `dump/echo-view-node` (default root) + `dump-view-active`
    (`--model-view assembly/exploded`) green; nesting/accumulation verified.
  - **15C**: GUI selector (combo in the editor toolbar, indented tree), hidden without `view()`;
    selection → recompile with the active path → **preview, cameras and drawing are recomputed from
    the re-instantiated tree** (per-view geometry "for free", as both project `rootNode`).
  - **15F**: headless `--model-view A` (single), repeated / `A/B` (list), `--all-model-views` → one
    file per view (tag in the name). Verified on STL exports.
  - **15D/E**: structural annotation scoping by the enclosing `view()` block.
    `src/gui/ViewScope.{h,cc}` (pure, unit test `ViewScope_test.cc`, 26 assertions): brace matching
    → block ranges, `ownerPath(line)`, `isPrefix` (visible = owner is a prefix of the active path),
    `insertLine` (write target). `refreshDrawingViews` filters dimensions/labels by owner prefix and
    picks the **deepest `// @sheet` on the active path** (per-view sheet). Clicked `// @dim`/
    `// @label` and `// @sheet` are written **inside the active block** (root → EOF). Without
    `view()` the behavior is identical to before.
- **Phase 16 (per-view CLI cameras + CLI drawing)** — ✅ **DONE** (2026-07-27; 16A+16B).
  - **16A**: `--export-cameras` honors view selection — `--model-view A` also renders cameras inside
    `view("A")`, `--all-model-views` goes through all (view tag in the name). `export_cameras`
    rewritten as a loop over views, `resolveViewSpecs` shared with `cmdline`.
  - **16B**: CLI export of the **technical drawing** of selected views — `--export-drawing <prefix>`
    (+ `--drawing-format svg|pdf|png|dxf`). Reuses the whole GUI pipeline (runs headless under an
    offscreen `QApplication`), honors `--model-view`/`--all-model-views`. **PNG** export added (also
    in the GUI dock). Verified (SVG/PNG, single/all); regressions green.

---

## Phase 0 — baseline (before touching code)  ✅ DONE

Goal: be sure what we build on, and have a reference for "nothing else broke".

1. Create a development **git branch** (do not touch `master` directly).
2. **Build unmodified `master`** (see `README.md`; tune dependencies/GL if needed).
3. **Run the whole test suite** from the build directory: `ctest -j8` (render/GUI tests through
   `xvfb-run ctest`, see `doc/testing.md`).
4. **Record the result** (green / already failing) — that is the baseline. Existing
   `dump`/`echo`/`render` tests must stay the same after all our changes (our invisible nodes must
   not change any existing output).

No code is written before Phase 0 succeeds.

---

## Phase 1 — in-model cameras  ✅ DONE (see Implementation status)

### Requirements
Place one or more cameras with parameters (resolution, focal length) in the model. A key / menu item
opens a window with an image rendered from each camera, **including `color()` colors** (solves
Blender not reading colors from STL). Otherwise the camera does nothing and is invisible in
export/render.

### Decisions
- **Definition = builtin module `camera(...)`** (not a comment) — allows normal positioning with
  `translate()/rotate()`.
- **Lens = focal length + sensor**: `camera(focal=35, sensor=24, width=1920, height=1080)`. FOV is
  computed: `fov_v = 2·atan(sensor/(2·focal))` (`sensor` = vertical sensor size in mm, default 24 =
  full frame). Direct `fov=` allowed as an alternative.
- **Snapshot refresh = automatically after every preview (F5)**, but render only when the camera dock
  is visible.
- **Marker in the main 3D view = YES**: a **wireframe pyramid (frustum)** per camera showing
  position, view direction and FOV.
- **Compatibility with stable**: `camera()` is an unknown module there → prints
  `Ignoring unknown module 'camera'`, the model renders identically. Do NOT put `module camera(){}`
  in the model (it would override the builtin).

### Convention
- The camera looks along local **−Z**, up = **+Y** (refine/verify during implementation; get roll
  from the transformation matrix).

### Implementation steps
1. **Core:** `CameraNode : AbstractNode` (`src/core/CameraNode.{h,cc}`), no geometry. Fields: `focal,
   sensor` (or `fov`), `pixel_width/height`, `name`, `projection`. Template `ColorNode`.
2. **Registration:** `register_builtin_camera()` + entry in `Builtins.cc`.
3. **Empty geometry:** handle `CameraNode` in `GeometryEvaluator` / `CSGTreeEvaluator` to return
   nothing (must not break preview/render/export/measuring).
4. **Collecting cameras:** `collectCameras(node, parentMatrix)` — walk `rootNode`, accumulate
   `TransformNode::matrix`, store world matrix + parameters for each `CameraNode`.
5. **Conversion:** derive eye/center/up from the world matrix → set up `Camera` (possibly add
   `Camera::setFromMatrix(...)`). Focal length→FOV by the formula above.
6. **Snapshot render:** offscreen through the **preview renderer** (`OpenCSGRenderer` /
   `prepare_preview` from `export_png.cc`) into an FBO → `QImage` (captures colors).
7. **Camera dock:** `CameraViewDock` (template `AIDock`): camera list/tabs, preview, **Save PNG**
   button. Registered in `setupDocks()`.
8. **3D marker:** in `QGLView`, after drawing the scene, draw a wireframe frustum for each camera
   (from `collectCameras` data).
9. **Refresh hookup:** when preview (`csgRender`) finishes, re-collect cameras, always redraw
   markers, snapshots only when the dock is visible.

### Tests (part of the phase)
- **Unit (Catch2)** — most valuable, deterministic, no GL: `focal+sensor → fov` conversion;
  `collectCameras` (translate→rotate→camera tree → check world matrix/position);
  `Camera::setFromMatrix`. **Note:** the glob takes only `src/utils/*_test.cc` and
  `src/gui/*_test.cc` (at that time; now also `core`, `geometry`, `io`, `libsvg`, `CMakeLists.txt:1644`) → put pure logic in `src/utils/` or extend the glob.
- **Regression `dump`/`echo`** — `.scad` with `camera(...)` checks that it parses and creates an
  **empty node** (does not break the CSG tree). Pattern: `dump-cli-view-variables-7` /
  `echo-cli-view-variables-7` (`tests/data/scad/misc/test-view-variables.scad`,
  `tests/CMakeLists.txt:1214-1221`). A file under `tests/data/scad/3D/features/` is auto-globbed
  into dump/echo/render/preview.
- **Regression `render` (PNG)** — a normally rendered `camera()` is **invisible** in export (the
  frustum is only a preview overlay). Pattern: `openscad-cam*` over `camera-tests.scad`
  (`tests/CMakeLists.txt:1255-1279`).
- **Regenerating golden files:** `TEST_GENERATE=1 ctest -R <test>` → **verify by hand** →
  `ctest -R <test>`.
- **No breakage:** compare full `ctest` with the Phase 0 baseline — existing dump/echo/render must
  not turn red.

### Risks
- (3) correctly ignoring `CameraNode` in geometry; (6) offscreen render sharing the main GL context;
  (5) roll / orientation when converting a 4×4 matrix to `Camera`.

---

## Phase 2 — technical drawings and dimensions  ✅ DONE (A + B + sugar; see Status)

### Requirements
Front / side / top (orthographic) views + **length dimensions between two points**. Dimensions live
in `.scad` and **update when the source changes**. Previously the author used the FreeCAD openscad
branch, where the model can no longer be edited after it is created — the main pain.

**Scope for now:** **A + B (+ sugar)**, **two-point length dimensions only**. Interactive creation of
new anchors by clicking a bare surface (C) is **not done for now** (see below).
Diameter/radius/angle etc. = **later extension**. Author's impression: **B with sugar may be good
enough by itself.**

### Data model (DECIDED)
- **`dimref("name")`** = named **invisible marker node** (same kind as the camera). Written inside
  the same `translate()/rotate()` as the object, it **moves with it automatically** (shared
  transformation). World positions are collected by the **same code as cameras** (`collectCameras` →
  `collectDimrefs`).
- **A dimension references TWO named `dimref`s** (not "same name = pair"):
  `// @dim A B label proj=… offset=… dir=…`. Reasons: one anchor can be **reused** in several
  dimensions and projections; all **presentation** (label, offset, direction, **projection**) is in
  one editable place.
- **Projection is a field of the dimension** (`proj=front|side|top`), not of the anchor — a dimension
  is typically drawn in **only one** projection.
- **The value is computed at render time** = distance of the two world positions → updates itself.
  The label is either computed or overridden by hand.
- **Dimensions are collected in ONE place** (one collector) from **two sources**: (a) explicit `@dim`
  lines, (b) `kvota=` sugar (below). So the sugar is just another branch — it can be added without
  rewriting the overlay/editor.

### `kvota=` sugar (additive, planned right in B)
- Shortcut for **minimal typing without clicking**: `dimref(kvota="width")` on two nodes → the
  collector **automatically** creates dimension `width` between them (generates internal dimref
  names). Desugars to the basic model.
- **Created** by the shortcut (default presentation); **fine-tuning** offset/projection in the dock
  writes an explicit `// @dim width …` (or parameters) as an override.
- It is deliberately "same `kvota=` → pair" — harmless as **sugar**: whoever needs to share an anchor
  among dimensions uses explicit `@dim`.

### Drawing + selection (core of B — why it is easy)
- Dimension = **2D overlay** in the drawing dock: world points projected into the current ortho view,
  arrows + text in Qt. **Nothing is written to geometry.**
- **Selecting existing `dimref`s in 2D is easy:** world positions are known (collector) → forward
  projection to 2D → draw a **clickable named dot** → clicking two dots builds the dimension (writes
  `@dim`). Only a forward projection of **known** points, no geometry re-detection. Alternative: pick
  names from a list.
- Details (not blockers): overlapping projections (two dimrefs at the same 2D spot → use another
  projection / list), dot labels for unambiguity.

### Limits of automation
- Object moved/rotated → the point follows for free. ✅
- Object **size** changed (point on a moving wall) → works only if the point is expressed with the
  **same variable** as the size (`translate([w,0,0]) dimref("A")`). **Automatic re-detection of a
  geometric feature after an arbitrary edit is NOT possible in general** — we track through
  transformations and variables, not geometry re-detection.

### Steps (A/B)
- **A:** "Drawing" dock with orthographic views (front/side/top, reusing Phase 1 ortho cameras). View
  only.
- **B:** `dimref` node + `collectDimrefs`; reading `// @dim` (+ `kvota=` sugar); length recomputed
  from world positions; **2D dimension overlay**; **dimref selection in 2D** → write/edit `@dim`;
  form/click dimension editor in the dock.
- **"C" (interactively creating new `dimref`s by clicking a bare surface) — CANCELED** (author's
  decision). The user writes anchors by hand in the 3D code; clicking only builds dimensions from
  existing dimrefs (part of B).

### Tests (part of the phase)
- **Unit (Catch2)** — dimension length from world positions; `collectDimrefs` (shares code with
  cameras); parsing `// @dim` and `kvota=` desugaring.
- **Regression `dump`/`echo`** — `dimref` is an empty node, does not break the CSG tree (pattern:
  `dump/echo-camera-node`).
- **GUI test** (`src/guitests/`, `TestMainWindow` style) — round trip: select two dimrefs → insert
  `@dim` → edit offset/projection → check the editor text.

### Phase 2E — dock configuration + dimension editing (🔶 in progress)
Author's requests, grouped by difficulty.

**Quick (per-dimension attributes + dock toggles):**
- **2E-1 ✅** (`dcb1144bb`) **label template + precision + arrows** — `label="… %f …"` (substitutes
  the length, `prec=N` precision), `arrows=in|out`. Quoted label. Verified ("width 40.0 mm").
- **2E-3 ✅** (`37740ed4e`) **label offset** — `laboff=du,dv`, drag the label → write back. Verified.
- **2E-2 ✅** (`b620023ac`) **hide reference dots** — "Reference points" checkbox hides dimref
  dots+names (dimension labels stay). Verified.
- **2E-4 ✅** (`cb7d36fc9`) dropdown for coincident points — click a spot with several dimrefs → menu
  (A/H1). Verified.
- Note: attributes can always be edited directly in the `@dim` line too.
- **2E-5 🔶 dimension editing UI** — **double-click a dimension or its label** in a projection →
  small dialog: label template (`%f`), precision, arrows in/out, projection. Writes the same `@dim`
  tokens; manual editing in code stays possible.

**Medium (dock modes):**
- **✅ Color vs. line (black & white) mode** (`fcb9db24b`) — checkbox "Line drawing (b&w)": `color()`
  colors suppressed (white faces through a technical color scheme) + visible edges.
  `render_ortho_view` is now self-contained. Note: fixed a dangling pointer (GLView keeps the color
  scheme by pointer → the scheme must be static) + edge shader initialization offscreen.

**✅ Export to scale (SVG + PDF)** (`286bc3e67`):
- The dock preview stays responsive; scale is an export property. Spinbox "Scale 1:N" + button
  "Export SVG/PDF…".
- Output is vector **SVG and PDF**, units **mm**, no paper limit. Geometry to scale (model-mm :
  drawing-mm), **labels/arrows in fixed pt size** (true vector `<text>`, readable at any scale). The
  model as an embedded raster at the correct mm size, overlay (lines/arrows/text) as vector via
  QPainter on `QSvgGenerator`/`QPdfWriter`. Verified: SVG 504×1513 mm + PDF %PDF-1.4.

---

## Phase 4 — follow-ups (✅ DONE)

Implemented on branch `cam_and_drawings` (commits `Phase 4A/4B/4C/4D`):
- **4A** — CLI `--export-cameras <prefix>`: headless batch render of all `camera()` into
  `<prefix>_<name>.png` (reuses `render_camera_preview`, keeps `color()` colors). Separate path in
  `openscad.cc`, without `-o`.
- **4B** — dimensions: `measure=direct|planar|h|v` (4 modes relative to the projection, `h`/`v`
  axis-aligned); index-qualified duplicate anchors `A#i` + warning + self-correcting re-click; **⌀/R**
  (`dimref(d=/r=)` + `@dim … kind=diameter|radius angle=`); **angle** (`@dim angle V A B`, exact 3D);
  **chain/running** dimension series.
- **4C** — vector drawing: `FeatureEdges` (silhouette = per-edge front/back-facing, crease by
  dihedral, boundary; vertex welding), **hidden-line via CPU depth buffer**, output **SVG and DXF**
  (dock button "Line drawing (vector)…"). Facets of smooth surfaces disappear; occlusion is handled
  by the z-buffer.
- **4D** — dock UX: per-view **zoom (wheel) + pan (drag)** via `userZoom/userPan`; **right-click =
  jump to source** (dimension → `@dim` line, dimref anchor → `dimref()` line), left stays for
  creating/dragging dimensions.

Detailed design below.

### 4A — CLI `--export-cameras <prefix>`
Headless batch render of all `camera()` in the model (the author's real workflow + unlocks a render
regression test). Engine is ready (`render_camera_preview`); add the option to `CommandLine` and to
the `do_export`/cmdline paths in `openscad.cc` (note: `CommandLine` has `const&` members, initialized
in ~2 places). Output PNG `<prefix>_<name>.png` per camera. Test with a cmdline test.

### 4B — more dimension types
- **Radius / diameter** — the value CANNOT come from geometry (a cylinder is an N-gon by `$fn`; there
  is no circle in the final mesh). So the **value comes from the source**: a **parameter on
  `dimref`** — `dimref("A", d=5)` / `r=2.5` (may be a variable, OpenSCAD evaluates it). Center =
  world position of the dimref. Display (direction/rotation, projection, offset, label) on the `@dim`
  line: `// @dim A kind=diameter proj=top angle=45`. Label "⌀5"/"R2.5". (Not a new node — a parameter
  on dimref = 1 collector.)
- **Angle** — needs no stored value: computed from **three exact dimrefs** (vertex + 2 ends),
  `// @dim angle V A B` = angle at V between VA and VB. Exact.
- **Running / chain dimension** — layout over several length dimensions: chained (end to end on one
  line) or from a common baseline (running). A display mode over an ordered dimref list in one
  direction.

**Robustness — duplicate dimref names (loop + module):**
- A `dimref` in a **for loop** (typically deep in a module looped at the top) → several nodes with the
  **same name** at different positions. `byName[name]=pos` is overwritten → `@dim A B` silently takes
  the **last** one, a click connects the wrong instance. `str("A", i)` does NOT work when the dimref
  **cannot see** the loop variable (it is inside a module).
- **Identity vs. reference:** each instance HAS a unique identity (`idx`, world position); the
  collision is only in the flat textual reference `@dim A B`.
- **Two complementary stabilities** (a perfectly stable ref DOES NOT EXIST — instances of a looped
  dimref are ephemeral):
  - **index** (order in the tree): resistant to **geometry** (translate/rotate/scale keep the order),
    broken by a **structural** change (loop range).
  - **position** (global): resistant to **structure**, broken by **geometry**.
  - Geometric edits are much more common → **we choose INDEX**.
- **Solution (decided): reference = index among same-named anchors** in tree DFS order:
  `// @dim A#2 B#0`. A dimension is created by **clicking** a specific dot (we know the exact instance
  → write its index). **Self-correcting:** if the loop changes and the dimension jumps elsewhere, the
  user **clicks again** → the index is rewritten. Order is deterministic from `collectDimrefs`.
- Alternatives for special cases: an **id parameter** on the module
  (`widget(id=i){ dimref(str("A",id)); }`) when you write the module = most stable; a
  **radial/diameter** dimension in a loop needs no name — the dimref is **drawn automatically on
  every instance** (a row of holes → dimension each).
- **Tooling:** `collectDimrefs` **warns** about a duplicate name at several positions (a visible
  notice instead of silently wrong behavior).

**Measuring semantics — 4 modes (relative to the projection):**
The author's idea beats world axes: measuring is relative to the **projection plane**. `@dim` gets
`measure=`:
  - `measure=direct` (default) — **true 3D distance** `|b-a|`, view-independent, line between the
    points (aligned). *(previous behavior)*
  - `measure=planar` — **distance in the projection plane** `|proj(b)-proj(a)|` (ignores the depth of
    that view).
  - `measure=h` — **horizontal** component in the view (horizontal dimension).
  - `measure=v` — **vertical** component in the view (vertical dimension).
- **2/3/4 are tied to `proj=`** (h/v map to world axes by view: front h=X v=Z, top h=X v=Y, side h=Y
  v=Z). `h² + v² = planar²` holds.
- Solves "distance between two faces" (two points on opposite walls of a block with no edge between
  them): choose the view + `h`/`v` perpendicular to the walls → wall spacing (not a skewed 3D
  distance). `h`/`v`/`planar` are drawn **axis-aligned** with extension lines from the points to the
  dimension line, as is customary in drawings.

### 4C — vector projections (technical drawing)
Final geometry is polygons → projecting edges to 2D gives an **exact vector**. Goal = a clean, compact
vector drawing (not a huge SVG). **Do not draw faces** (painter's algorithm = thousands of polygons,
artifacts), draw only the right **edges**.

**Edge selection (per view):**
- **Silhouette = per-edge front/back-facing test** (NOT the `projection()` outline!): an edge shared
  by two facets is a silhouette when one facet faces the camera and the other faces away
  (`sign(nA·view) ≠ sign(nB·view)`). Also catches **inner view-dependent contours** — e.g. the round
  outline of a cylinder in front of a block (the block extends behind it, so it is not the outer
  outline, but the edge should be drawn). **This is the main silhouette source**; computed separately
  for each view.
- **Crease/feature edges** = sharp dihedral break between adjacent faces (angle > threshold).
  View-independent. Tessellation facets of smooth surfaces (cylinder side) are NOT creases → **they
  disappear automatically** (hence a clean drawing). The top/bottom circles of a cylinder (side↔cap)
  are creases → drawn.
- `projection()` only as a **bonus** for the outer outline of the whole scene, not the main source.

**Visibility (hidden-line) via GPU depth buffer (instead of analytic HLR):**
1. Offscreen render of the model **into the depth buffer only** (fast, almost supported already).
2. For each selected edge walk its 2D projection and **sample depth**: where the edge is nearest
   (depth ≈ buffer) → **visible segment** → vector line; behind a face → drop. The GPU solves
   occlusion.

**Output:** compact SVG/DXF — only visible feature+silhouette edges.

**Arcs are NOT handled** — OpenSCAD works with line segments, so does the drawing (a stepped cylinder
silhouette is OK with a reasonable `$fn`). The only exception where the value comes from the source is
the **radius/diameter dimension** (4B, `dimref(d=/r=)`).

### 4D — Drawing dock UX
- **Zoom + pan in views** — wheel = zoom, drag = pan in each ortho view (monitors are not infinite).
  Add a user zoom/pan transform to `mapToWidget` (fitScale/fitOffset) → overlay, dimensions, dragging
  and clicking shift consistently. Optionally "maximize one view".
- **Click → jump to source** (like the 3D right click: idx→`getNodeByID`→`modinst->location()`→line).
  Convention: **right click = jump**, left = create a dimension (so they do not clash). Two levels:
  - Right click on a **dimref** → its line (trivial, the node location is known). *(now)*
  - Right click on **geometry** → line of the object under the cursor. Needs an offscreen **idx
    buffer** (second pass like `MouseSelector`) + sampling. *(more work)*

---

## Phase 3 — OBJ export with colors (`.mtl`)  ✅ DONE (see Implementation status)

### Motivation
A reliable **color export to Blender** is missing. STL loses colors. Findings (see "How colors are
stored"):
- **3MF already exports colors** (per triangle, `basematerials`/color group) and **Blender ≥ 4.1
  imports it natively** → the ready, recommended path.
- **OBJ** has the data, but `export_obj.cc` **throws it away** — writes no `.mtl`, although Blender
  reads OBJ+MTL natively. So: add `.mtl` to OBJ export as a robust text alternative (1 Blender
  material per OpenSCAD color).

### How colors are stored (background)
- Color is **per region** — `color()` colors the whole subtree (`GeometryEvaluator.cc:495`
  `setColor`); Manifold tracks it per source object through the "original ID"
  (`ManifoldGeometry.h:81`), CSG operations carry it.
- Export flattens it to **per face**: `PolySet` has a `colors` palette + `color_indices` (one index
  per face) — `PolySet.h:27-28`.
- **No per-vertex colors, no UV, no texture** — a model = a set of flat color regions. → **A texture
  is the wrong tool** (needs UV unwrap, would rasterize sharp borders); the right representation =
  per face / material.

### Decisions
- Goal = **extend the existing `src/io/export_obj.cc`** to generate `.mtl` (no new format, no geometry
  changes).
- 1 `newmtl` per palette color; faces grouped by `color_index` with `usemtl`.

### Implementation steps
1. **`.mtl` content:** from the `PolySet` `colors` palette → `newmtl color_N` with `Kd r g b`; for
   transparent ones `d`/`Tr` from alpha. Faces with `color_index == -1` → default material.
2. **`.obj` hookup:** `mtllib <basename>.mtl` at the start; **sort / group faces by `color_index`**,
   print `usemtl color_N` before each group.
3. **Where `.mtl` goes:** next to the `.obj` (name from the output path). Handle writing to **stdout**
   (no path) — either omit `.mtl` + warn, or an agreed name; settle during implementation.
4. **Backward compatibility:** a colorless model must give a **bit-identical `.obj`** (no
   `mtllib`/`usemtl` if `color_indices` is empty) — otherwise existing golden files break.

### Tests (part of the phase)
- **Regression `export-obj`** (existing) — colorless model unchanged (step 4).
- **New regression** — `.scad` with `color()` → check the generated `.obj` (`mtllib`/`usemtl`) and
  `.mtl` (`newmtl`/`Kd`). Golden files `TEST_GENERATE=1` → verify by hand → green.
- No unit test needed (pure serialization).

### Risks
- Minimal — new output, geometry untouched. Watch (4) bit stability of colorless OBJ and (3) stdout
  behavior.

---

## Decision status
| Topic | Decision |
|---|---|
| Branch | `master` |
| Order | cameras → drawings |
| Stable compatibility | a warning is enough |
| Camera definition | builtin `camera()` |
| Lens | focal length + sensor |
| Snapshot refresh | automatic after F5, only when the dock is visible |
| Camera marker in 3D | yes, wireframe frustum |
| Dimension anchoring | named `dimref` + dimension references two; `// @dim A B …` |
| Writing dimensions without clicking | `kvota=` sugar (auto pair) + dimref selection in the 2D preview |
| Phase 2 scope | A + B + sugar; length dimension only; C (clicking anchors) and diameter = later |
| Dimension projection | field of the dimension (`proj=…`), typically one projection |
| Color export | 3MF (ready, Blender ≥ 4.1 natively) + add OBJ `.mtl` |

---

## Phase 5 — Drawings as a vector WYSIWYG editor (redesign) + bugfixes

**Decision (2026-07-04):** Colors are useless in drawings (and the raster lacks edges and looks bad).
**The color raster stays for cameras only** (practically finished). **Drawings use exclusively the
line (vector) model** and the dock becomes an **export editor** (WYSIWYG): what I see is what gets
exported.

### Behavior model (per the user)
- **Scale is set and visible** — geometry in model-mm, but text and line widths are **absolute mm**,
  so their size *relative to the geometry* matches the scale (1:2 → text relatively 2× larger).
  Changing scale only changes the relative size of text/lines and the physical export size.
- **Dimension/label offsets in mm** apply to this "drawing at scale".
- **Zoom/pan** is only navigation on top (does not change the export). Text visually grows/shrinks with
  zoom (drawn in mm space).
- The dock **practically serves as an export editor** — positioning dimensions and labels. (The user is
  not yet sure what is "right" → needs to see it.)

### Consequence: points 1 and 2 merge
- **Pixelation (point 1) disappears by itself** — a vector is not scaled from a 600×600 raster, no
  silent hi-res re-render needed.
- **WYSIWYG (point 2)** — the dock draws exactly what the export does; dimensions + scale are part of
  one vector sheet.

### Architecture
1. **Shared projector** (`export_line_drawing.cc`): extract the per-view 2D projection (FeatureEdges +
   DepthBuffer HLR + projection to view axes) into a reusable API consumed by **both the dock and file
   export** (one source of truth → WYSIWYG). Project dimensions (3D world from `resolveDrawing`) into
   the same 2D plane as the edges.
2. **`OrthoViewWidget`** (evolution, not rewrite): instead of `drawImage` draw **edge segments** in
   model-mm; the dimension/anchor overlay already works in that space. Pens/fonts/arrows in mm (÷
   scale) mapped by the transform → they scale with zoom. `QImage`/`pxPerMm` as raster goes away; fit +
   zoom + pan stay.
3. **`MainWindow::refreshDrawingViews`**: instead of `render_ortho_view` (raster) evaluate the **mesh**
   (reuse F6 geometry, else `GeometryEvaluator`), compute 2D edges per view + project dimensions, pass
   vector data to the dock. Mind the mesh evaluation cost (F6) — only when the dock is visible.
4. **Export** (SVG/PDF/DXF): from the same 2D sheet → guaranteed WYSIWYG; honor **scale** (geometry ×
   scale, text/lines absolute mm).
5. **UI cleanup**: remove the color/line toggle from drawings (always line); color raster only in the
   camera path.

### Bugfixes in this phase (separate, safe)
- **Point 5 — auto-refresh after a new dimension**: call `refreshDrawingViews()` right after inserting
  `// @dim` (a dimension is a comment, geometry does not change). **Done.**
- **Point 3 — missing silhouette edges**: `FeatureEdges::select` got a grazing tolerance (facets nearly
  tangent to the view / a neighbor parallel to the projection keep the contour without gaps).
  **Done** (verified by simulation, does not inflate the edge count).
- **Point 4 — right click → jump to source**: reproduce in the running app and fix (the wiring looks
  right, find the cause at runtime).

### Refactor (done, neutral)
- `resolveDrawing()` — resolving anchors/dimensions into the world extracted from the render loop
  (shared by the dock overlay and vector export).

---

## Phase 6 — Standard views, standardized layout (ISO-E) and sections

Extends drawings from 3 fixed views to a full technical sheet: up to 6 toggleable standard views placed
by projection method, plus **sections** defined by a marker in the code.

### Decisions (2026-07-05)
- **Projection direction is NOT freed** — for another angle the user rotates the model. Orthographic
  (eye at infinity) → "eye inside the solid" cannot happen.
- **ISO-E projection** (first angle / European method) as default; E/A toggle in the dock.
- **The drawing stays line-only** (ČSN EN ISO 128: color has no standardized meaning). Coloring/gray
  only as a non-normative on-screen aid, not in the default export → this closes the "fill" problem (do
  not add to export).
- **Section plane of the marker:** you look along local **+Z** (arrows = +Z), the half "behind" the
  plane is kept; parameter `flip` reverses.
- **Export:** default **one composed sheet**; checkbox "separate files" writes every view/section to its
  own file. Same primitives.

### A. 6 toggleable views + standardized layout
- `LineDrawingView`: extend the standard set to 6 (Front, Back, Left, Right, Top, Bottom) — still via
  axis indices + `depthSign` (no general direction). Back = −Y, Left/Right = ∓X, Bottom = −Z.
- **View selection:** checkboxes in the dock (default per ISO-E: Front + Top + Right).
- **Layout engine** (shared by dock + file export): canonical positions in a 3×3 grid around Front per
  ISO-E with **aligned axes** (Top exactly below Front at the same X; sides at the same height as
  Front). A section = a tile outside the grid. This unifies the two different layouts (dock stack vs.
  library 2×2).
- **Export:** one sheet vs. separate files (checkbox); both from the same tile list.

### B. Section marker in code (`section()`)
- New **`SectionNode`** (template: `DimrefNode`/`CameraNode`): `VISITABLE`, empty geometry (as an empty
  group in `NodeVisitor.h` → invisible in preview/render/export/measuring). Builtin
  `section(name="A", flip=false, hatch=…)` in `Builtins.cc`; `collectSections(root)` walks the tree
  accumulating `TransformNode::matrix`.
- **Plane from the marker:** origin = world translation; normal = world rotation × local +Z.
  Placement/orientation purely by transformations (`translate`/`rotate`), as with cameras/dimref →
  survives editing, scriptable.

### C. Drawing a section
- In `refreshDrawingViews`/export, for each `section`:
  1. `PolySet → ManifoldUtils::createManifoldFromPolySet → Manifold::TrimByPlane(normal, offset) →
     PolySet` (cuts and **caps** the cut face; verify the side sign, apply `flip`).
  2. **The same pipeline** `FeatureEdges` + HLR in the section frame (right/up from the marker, dir =
     +Z) → section view edges.
  3. **Cut cap:** faces with normal ≈ plane normal lying in the plane → **45° hatching** (thin solid,
     default spacing ~3 drawing-mm, clipped to the cap polygon). (The cap outline can also come from
     `projection(cut=true)` — `manifold->slice()` / `CGALUtils::project`,
     `GeometryEvaluator.cc:955,963`.)
  4. Tile **"Section A–A"** on the sheet.
- **Annotation in other views:** where the plane is an *edge* (contains that view's direction), draw a
  thick dash-dot line across the bbox + **arrows** (direction +Z) + **letters "A"** at the ends.

### D. Polish / tests
- Parameters: `flip`, hatch spacing/angle; **section cache** by (mesh hash, plane), compute only when
  the dock is visible (an extra boolean is expensive).
- **Unit tests** (`src/gui/LineDrawing_test.cc` style): cube cut in half → square hatched cap + closed
  outline; 6 directions project correctly; ISO-E tile positions; `TrimByPlane` sanity (cap
  volume/normal).

### Order (incremental)
A (views + layout + export) → B (marker) → C (section + annotation) → D (polish). A is useful by itself
and low-risk; B–C are the core of sections.

### Risks
- Sign/orientation of `TrimByPlane` — verify empirically.
- Recognizing the coplanar cap (position/normal tolerance).
- Boolean cost on every refresh → cache.
- DXF: hatching as `LINE` segments (ok), UTF-8 text "⌀/°" (old readers).

### Status (2026-07-05): DONE A–D
- **A** — 6 standard views with axis signs (`standardViews()`), dock in an ISO-E grid with view
  checkboxes, ISO-E export + "separate files". ✅
- **B** — `section()` marker (`SectionNode`, empty group), `collectSections()`. ✅
- **C** — `projectSection()` (TrimByPlane cut + projection + 45° hatching), "Section A–A" tile in dock
  and export, dash-dot cutting line with arrows + letters in the other views (where the plane is an
  edge). Verified in the GUI. ✅
- **D** — unit tests (6 directions + mirroring, section cut/hatch, kept-half sign) + cmdline regression
  `dump/echo-section-node`. ✅
- **Left as optimization:** section cache (the boolean runs on every dock refresh).

## Phase 7 — One drawing, one zoom (unified dock canvas)  ✅ DONE (2026-07-07, status under Phase 8)

**Motivation.** The dock should be WYSIWYG of the export (Phase 5). But it consisted of N independent
`OrthoViewWidget`s, each with its own fit/zoom/pan — and per-tile zoom breaks WYSIWYG (the dock looks
different from the export). Yet the **composed sheet already exists** — it is just used only for export.

**Key finding.** Export (`DrawingViewDock.cc:999`, `1198–1245` †) already composes all views on one sheet:
`Placement{v, ox, oy}` in drawing-mm, one shared `scale`, first-angle layout (columns/rows/margins/gaps).
The interactive dock is the only place using a `QGridLayout` of per-view widgets instead.

**Per-view export stays.** "Separate files" mode (`separateFilesCheck`, l. 1213–1223) goes through the
same `renderToFile(places,…)` and does not depend on how the dock displays → Phase 7 does **not touch**
it.

### A. Shared layout engine
- Extract the ISO-E layout computation (in `exportDrawing`, l. 1224–1245) into a shared
  `sheetLayout(tiles, scale) → {places, sheetWmm, sheetHmm}`.
- Used by (1) composed export (unchanged behavior), (2) the new canvas. "Separate files" branch unchanged.

### B. `DrawingSheetWidget` — one canvas
- Replaces the `QGridLayout` of `OrthoViewWidget`s with one widget holding: a list of `Placement`
  (`OrthoViewData` + `ox,oy`), one `scale`, one `fitScale/fitOffset` (fit of the whole sheet), one
  `userZoom/userPan`.
- `paint`: for each `Placement` translate to its position + draw
  edges/hatch/dims/angles/sectionLines through the common `scale` — **reuse the per-view drawing**,
  parameterized by offset (exactly as `map()` in export does).
- Wheel zoom + pan by dragging empty space → the whole sheet.

### C. Interaction via hit-test dispatch
- On a mouse event: find the `Placement` under the cursor (bbox test), map widget → view-local mm of that
  view (offset + scale + zoom/pan), then run **the same handlers** as `OrthoViewWidget`:
  dimension/label drag, ⌀/R rotation, anchor click, right click → jump, double-click → editor.
- Signals (`dimensionOffsetChanged`, …) carry `viewIndex` as before — determined by the `Placement` hit.
- Per-view checkboxes → sheet relayout (recompute `sheetLayout`); empty/unchecked ones take no space
  (follows from the layout).

### D. Polish / tests
- `showAnchors`, scale spinbox unchanged (global over the whole sheet).
- Optional "focus view" gesture (double-click empty space in a view → zoom to its bbox) — nice-to-have;
  otherwise zoom to detail = zoom in + pan.
- Test: canvas layout positions == export (regression of the shared function); hit-test maps a click in
  the composed sheet to the right view + point.

### Order
A (shared layout) → B (canvas paint) → C (interaction) → D (polish).

### Risks
- Interaction is the main volume — hit-test + remapping the transform to a per-view offset. Well bounded
  (handlers are reused 1:1).
- Canvas coordinates must match the export 1:1 → guaranteed by the shared `sheetLayout`.
- Zoom/pan state must survive a geometry refresh (keep it in `setViews`).

## Phase 8 — Detail (enlarged detail view)  ✅ DONE (2026-07-07; builds on Phase 7)

Standard ČSN EN ISO 128-34 / ISO 5455: frame the area in the parent view with a **thin circle** + a
**capital letter**; the enlargement separately, titled "**Detail A (5:1)**".

**Decisions (2026-07-07):**
- **No** 3D marker `detail()` — a detail is by definition tied to a specific view; "view independence" of
  a 3D sphere is only apparent. Detail belongs to the `@dim` family.
- **Annotation `// @detail`** (like `@dim`), created by **drawing a circle over a tile** (click →
  materialize). Design: `// @detail A parent=front cx=12.4 cy=8.1 r=6 scale=5`
- `parent` = **standard view or section** (`front/back/left/right/top/bottom` or `section<name>`).
  **Detail of a detail is not supported.**
- Center = **`cx,cy` in view-local mm** (bare coordinates; **drift** when the model moves is a risk the
  user accepts — possible upgrade to a world anchor later).
- **Scale is selectable** (independent of the drawing scale), "(5:1)" in the title.
- **Soft orphan:** if `parent` (a section) disappears, the detail is **skipped + warning** — same pattern
  as an unresolved `@dim` (`MainWindow.cc:4489,4532` † do `continue`). A detail over a standard view is
  never orphaned (those 6 views are fixed).
- New tile = parent's edges (and hatching) **clipped to the circle** (segment × circle over
  `OrthoViewData.edges`), drawn with `vd.scale = scale`; lands on the unified Phase 7 sheet.

### Status (2026-07-07): Phases 7 and 8 DONE
- **Phase 7** — `DrawingSheetWidget` replaced the grid of `OrthoViewWidget`s: one sheet, one fit+zoom/pan,
  shared `computeSheetLayout()` (dock and composed export; "separate files" unchanged). Interaction via
  `placementAt()` hit-test, signals carry `viewIndex`. Commit `a2fa889ad`. Verified headless (Xvfb :99 +
  screenshot): all selected views on one ISO-E sheet, titles, cutting line + "Section A–A", dimensions.
- **Phase 8** — `// @detail parent= cx= cy= r= scale=`: thin circle + letter on the parent
  (`OrthoDetailMark`), enlarged tile "Detail A (n:1)" (segment×circle clip), per-tile `drawScale` on
  canvas and in export, "New detail" button (rubber band → `detailRequested` → `onDetailRequested` writes
  the line). Parent = standard view or section; orphan softly skipped (warning). Commit `61ed51edb`.
  Verified headless: drawing a circle wrote `@detail`, mark "A" on Front + tile "Detail A (2:1)".
- **Minor leftovers:** `cx,cy` drift when the model moves (accepted); optional world anchor of the center;
  PNG "Save Sheet" grabs the canvas at the current zoom.

## Phase 9 — sheet layout: gaps + manual tile placement  ✅ DONE (2026-07-07)
- **Gaps/separation:** `gapMm` 12→16, extra `blockGapMm` before the section/detail block (rows ≥3) in
  `computeSheetLayout`; dock and export. Commit `3f8c7c763`.
- **Manual placement of a section/detail into free space** (decided A = drag + write to source):
  `OrthoViewData.movable/placeKey/hasAt/atMm`; a tile with `at=` floats at the given sheet-mm position
  (outside the grid, the sheet grows), others stay in ISO-E. The canvas drags a movable tile
  (`viewIndex==-1`) → `tilePlaced(placeKey,x,y)` → MainWindow writes `at=x,y` into the `// @detail` line,
  or into an existing/new `// @section <name> at=x,y`. Commit `f7211e8b7`. Verified headless: dragging
  "Section A–A" into an empty column wrote `// @section A at=92.686,87.173` and moved the tile there.

## Phase 10 — labels (3D text callouts) + drawing color fill  ✅ DONE (2026-07-11)

Two features (user's decision 2026-07-11):

### 10A — Labels (3D text with a leader line, in drawings and cameras)
- **Marker `label("A", "text")`** — new invisible node (`src/core/LabelNode.{h,cc}`, pattern
  `DimrefNode`): name + text, passes through transformations, empty group in `NodeVisitor`,
  `collectLabels()`. Registered in `Builtins.cc` + CMake. `text` default = name. Regression
  `dump/echo-label-node`.
- **Comment `// @label A [proj=front|…|cam:<name>] [laboff=dx,dy] [text="…"] [leader=on|off]`** — parsed
  by `resolveLabels()` (in `MainWindow.cc`, pattern `resolveDrawing`/`@dim`). `proj` says where the label
  is printed (empty = all ortho views; `cam:<name>` = a specific camera); `laboff` = text offset from the
  projected point (mm in a drawing, px in a camera; dx=right, dy=up). A **leader** is drawn between text
  and point. Duplicate names `A#i` as with dimref.
- **Drawings:** `OrthoLabel` in `OrthoViewData`; projection in the per-view loop (gate `proj==key`),
  drawn in `DrawingSheetWidget::paintPlacement` (black text + leader + dot at the anchor) and in vector
  export (SVG/PDF/DXF). Label markers = green clickable dots (gate "Reference points"). **Full parity with
  dimensions:** text drag → `laboff=` back (`onLabelTextMoved`), right-click jump, double-click editor
  (`onLabelDoubleClicked`, text/proj/leader/delete), click a green anchor → `// @label`
  (`onLabelAnchorClicked`).
- **Cameras:** `CameraViewDock` rewritten from a passive `QLabel` to `CameraImageView` (letterbox + overlay
  + dragging). `MainWindow::refreshCameras` projects labels with `proj=cam:<name>` through the snapshot's
  GL matrices (`FboSnapshotView.modelview/projection`, manual MVP) to pixels; draws text+leader, "Save PNG"
  saves the overlay too. **Full parity incl. creation:** `label()` markers are also projected onto the
  image as **green clickable dots** (even without a `@label` line); click → `// @label <name>
  proj=cam:<camera name>` (`onCameraLabelAnchorClicked`). Drag/jump/editor forwarded to the same slots
  (laboff in px). **Note:** the camera is named by `camera(name="main")` (named argument), not
  positionally — otherwise the name is empty and `proj=cam:main` does not match.

### 10B — Drawing color fill (live in the dock + SVG/PDF, black edges)
- `projectViewFaces()` in `export_line_drawing.{h,cc}`: per-face colors from
  `PolySet.color_indices`/`colors`, sorted by the painter's algorithm (farthest first), uncolored faces
  skipped (stay white).
- Checkbox **"Fill colors"** in the dock → `OrthoViewData.fills`, drawn **below** the edges (dock and
  SVG/PDF export). DXF stays line-only. Unit test `[fill]` (sorting + skipping uncolored).

Verified headless (Xvfb :99, screenshots): labels in Front/Top with leaders + per-projection gating,
red/green color fill with black edges, label "top face" on the image of camera `main`. Unit (190
assertions) + 56 deterministic regressions (incl. `label-node`) green.

**Minor leftover / possible extension:** visible edge (silhouette) detection bug — separate, the user is
looking for it.

## Phase 11 — Drawing dock usability: free the dimensions + performance on large meshes  ✅ 11A–C DONE (2026-07-20)

Motivation (user, 2026-07-20): with two imported PCB STLs the Drawing dock is "very frozen", and dimension
labels refuse to move outside the visible dock area.

### 11A — remove label clamping to the viewport  ✅
**Bug.** `DrawingSheetWidget::paintPlacement` forces the label box into the widget rectangle:
`DrawingViewDock.cc:373-375` † (lambda `drawLabel`, linear and radial dimensions) and
`DrawingViewDock.cc:508-510` † (angular dimensions):
```cpp
const double bx = std::clamp(box.x(), 1.0, width()  - box.width()  - 1.0);
const double by = std::clamp(box.y(), 1.0, height() - box.height() - 1.0);
```
A leftover from the per-view `OrthoViewWidget` era (each view its own widget, no zoom/pan), where the clamp
kept the label visible. On the single Phase 7 canvas it makes labels **stick to the dock edge** during
pan/zoom instead of moving with the drawing. Side effect: dragging a label to the edge visually stops, but
the unclamped `labAlongPx/labPerpPx` is written to the source → it "jumps" after refresh. Vector export has
no clamp → the dock is non-WYSIWYG.

**Fix:** remove the clamp in both places. Small independent change, done first.

### 11B — projection cache (biggest performance win)  ✅
**Diagnosis.** Every dimension/label/tile edit writes the source and calls `refreshDrawingViews()`
(`MainWindow.cc:4003, 4033, 4074, 4191, 4339, 4359, 4406` †), which at `MainWindow.cc:5249` † calls
`projectViewEdges()` **again for every tile**. That (`export_line_drawing.cc:311`) is the most expensive
link of the chain: `FeatureEdges::select` over all faces + building the `DepthBuffer` (rasterizing the whole
mesh) + HLR sampling with **up to 400 samples per edge**. For 6 views + sections + details over a PCB mesh
that is seconds — triggered on **mouse release after every dimension move**.

The comment at `MainWindow.cc:5136-5139` † claims repeated refreshes are cheap because `GeometryEvaluator`
hits the cache. True for the **mesh**, **not for the projection** — it had no cache.

**Design:** cache `projectViewEdges`/`projectViewFaces`/`projectSection` keyed by (geometry identity, view
direction, `scale`, fill flag, crease angle) → `edges/hatch/fills`. Changing `// @dim` / `// @label` / tile
position does not change geometry → cache hit → dimension editing is **instant regardless of mesh size**.
Estimate: ~80 % of the perceived freeze.

### 11C — cheap paint wins  ✅
Independent of 11B, local changes in `paintPlacement`:
- `painter.drawLines(QVector<QLineF>)` in one batch instead of N `drawLine` calls per edge.
- Leave mapping to `painter.setTransform()` instead of two `QPointF` transforms per edge.
- Cull edges outside the visible rectangle (when zoomed in, most edges are off-canvas).
- Antialiasing off while dragging / panning.

### 11D — layering + pixmap cache  → superseded by 13A
User's proposal: static layer (fills/hatch/edges/section lines) in a `QPixmap`, invalidated only on
geometry / zoom / widget size change; dimensions and labels drawn live on top. Adding/editing a dimension
then redraws only a thin layer.

Refinements:
- **Pan needs no re-render at all** — scale does not change, it is a pure blit with an offset.
- **Zoom** — immediate scaled (blurry) blit + re-render, as the user proposed. But re-render **not in a
  thread**: `QPainter` on `QPixmap` is not thread-safe and `places` would need a lock. Enough to delay the
  re-render by a `QTimer` ~150 ms after the wheel stops — visually the same, an order of magnitude less risk.

**Decision postponed:** 11D also touches `paintPlacement` and hit-testing, a much bigger change than 11A–C.
Do 11A–C first and **measure**; layering may not be needed. Decide by measurement.

### Order
11A (clamp) → 11B (projection cache) → 11C (paint) → measure → decide on 11D.

### Implementation status (2026-07-20)
- **11A** — clamp removed in **three** places, not two: `drawLabel` (linear + radial dimensions), angular
  dimensions, and **text labels `// @label`** (missed in the original analysis). Verified headless: after
  panning, dimensions move off with the view instead of stopping at the dock edge.
- **11B** — `MainWindow::DrawingProjCache`: `projectViewEdges` / `projectViewFaces` per view index,
  `projectSection` per (plane, flip, hatch, fills). Key = the geometry object, which the cache **holds by
  `shared_ptr`**, so a new mesh can never get a stale entry through a recycled address. Sections in a
  `std::deque` (not `vector`) — `cachedSection` hands out references into the container and a later insert
  must not invalidate them.
- **11C** — edges/hatching/fills go through the tile's `QTransform` + batched `drawLines` (no per-segment
  mapping, **zero copy** for a fully visible tile); a cosmetic pen keeps widths in device px; culling to the
  visible rectangle only when the tile is partly outside; antialiasing off while dragging (and `update()` on
  release so the last frame is drawn smooth).

## Phase 12 — dimensions and labels in sections (+ missing data in details)  ✅ DONE (2026-07-20)

The **section tile did not support dimensions**. Dimensions were computed only in the loop over the 6
standard views, gated on `proj == key`; `normalizeProj` (`MainWindow.cc:4163`, used when parsing `// @dim …
proj=` at `5151`) recognized only `front/back/left/right/top/bottom`. Sections are built in a separate loop
(`MainWindow.cc:5412-5446` †) that filled only `fills/edges/hatch/title` — never `vd.dims`, `vd.anchors` or
`vd.labels`. So `proj=sectionA` matched nothing.

### Decisions (2026-07-20)

**Sections stay general (any plane), NOT limited to axis directions.** Considered and rejected because:
- Generality is not an option that can be taken back: `section()` has no orientation parameter
  (`SectionNode.cc:49` takes only `name`, `flip`, `hatch`) — the plane comes **solely from the accumulated
  parent transformation** (`rotate([0,45,0]) … section("A")`), as with `camera()` and `dimref()`. "Limit to
  axes" would mean actively detecting a non-axis world matrix and reporting an error / snapping = extra work,
  not less, plus a breaking change.
- It would simplify nothing: `projectSection` already computes its local frame
  (`export_line_drawing.cc:461`, `const Transform3d L = worldFrame.inverse()`), so projecting an anchor is
  `L * anchorPos` → take `(x, y)`. An axis-aligned variant would save one line.
- An oblique section through an assembly is one of the main reasons to have sections.

**Anchors off the section plane = perpendicular projection onto the plane.** Not a new rule — exactly what
ortho views do: `MainWindow.cc:4476-4477` † picks `hAxis`/`vAxis` and drops the third coordinate. For a section
the view direction equals the plane normal, so "drop z in the local frame `L`" is the same operation.

**Open, decide during implementation:** an anchor in the **cut-away** half is also projected into the tile →
a dimension to a feature not visible in the section. This cannot happen in ortho views (the model is whole).
Options: (a) leave it — consistent with anchors being projected onto occluded features too; (b) warn; (c)
hide. Probably lean to (a).

### Work
1. **Extend `normalizeProj` with `section<name>`** — precedent: `// @detail parent=` already does it (lookup
   via `sectionKey`, `MainWindow.cc:6071`).
2. **Project anchors/dimensions/labels into the section frame** in the section loop (`MainWindow.cc:5412` †):
   `L * anchorPos` → `(x, y)` → `toLocal()` (same `minSx/maxSy` shift the edges use at l. 5424), plus `flip`
   handling. Fill `vd.dims`, `vd.anchors`, `vd.labels`.
3. **Interaction for free:** the section tile already goes through the same `placementAt()` hit-test and
   signals carry `viewIndex` — drag/jump/editor should work without further changes once the data is in `vd`.

### Implementation status (2026-07-20)
Verified headless (Xvfb :99): "Section A–A" shows dimension `// @dim L R proj=sectionA measure=h` (=60) and a
label with `proj=sectionA`; an unscoped dimension stayed in standard views only; dragging a dimension in the
section wrote `offset=21.56` back; double-click opened the editor with **Projection = sectiona**; color fill
works in the section.

Needed beyond the original plan:
- **`fillAnnotations(vd, key, takeUnscoped, proj)`** — projection of anchors/labels/dimensions extracted from
  the standard view loop into a shared lambda. `takeUnscoped` decides what a missing `proj=` means: "all" for
  the 6 standard views (documented behavior), **not** for sections — otherwise every unscoped dimension would
  land in every section.
- **`OrthoViewData.annotated` + `projKey`** — hit-testing (`hitDim`/`hitLabel`/anchors) was gated on
  `viewIndex >= 0`, so section dimensions could be drawn but not grabbed. Now gated on `annotated`, which
  keeps the **detail** tile display-only.
- **Signals `anchorClicked` / `labelAnchorClicked` / `detailRequested` carry `projKey` instead of
  `viewIndex`.** Otherwise clicking an anchor in a section would create a dimension with `proj=front`
  (viewIndex −1 → `clamp(…,0,5)` → 0), worse than nothing. Bonus: a detail can now be drawn over a section too
  (`parent=section<name>`).
- **Projection dropdown in the dimension editor** extended with the model's sections + fallback "(not on the
  sheet)" for a `proj=` that is not on the sheet.

### Bugfix (2026-07-24): `measure=h/v/planar` in a section computed a wrong value

Reported by the user: in a section the dimension is **drawn correctly** but the **value is wrong**; fine
elsewhere.

Cause: `measureAxes()` (`MainWindow.cc`) mapped `proj` to **world axis indices** and knew only the six
standard views. A section has `proj = "section<name>"`, which matches no branch and **silently fell through to
the default = front (XZ)** — so `h`/`v` in a section were measured along world X/Z regardless of the plane's
rotation. The line was right because it takes another path (`fillAnnotations` projects via
`info.world.inverse()`).

Axis indices could not express it in principle: a section is an **arbitrary frame in space** (screen x = its
local X, y = local Y). Replaced by `measureDirs()`, which returns two world directions — for a section,
columns 0 and 1 of `info.world` (normalized in case the transformation carries scale), otherwise unit axes as
before. `dimLength()` computes `|d·hDir|`; for standard views bitwise the same as before
(`d.dot(Unit(k)) == d[k]`). Section frames are collected by `collectSections()` and passed to
`resolveDrawing()`.

`measure=planar` and the **direction of radial dimensions** (`angle=`) in a section were affected too — fixed
together. `measure=direct` was fine (3D distance does not depend on the frame).

Verified headless in the GUI: section `rotate([90,0,90]) section("A")` has h = world Y; a `measure=h`
dimension between points differing only in Y by 15 shows **15** (would give 0 before). 107 regression tests
(dimref/camera/label/section/bend) green.

### Side bug (Phase 10B), fixed together
The **detail** tile (`MainWindow.cc:5481-5508` †) took only `edges` and `hatch` from the parent → a detail had
neither dimensions nor **color fill**, even if the parent did. `fills` were not clipped by `clipToCircle`
(polygons, not segments — needs Sutherland-Hodgman to a circle or a `QPainterPath` clip).

**Fixed 2026-07-20:** parent fills are clipped by `QPainterPath::intersected()` with the detail circle (the
circle is approximated by a polygon; an exact clip would mean curved edges) and drawn in the parent's painter's
order. Dimensions are **not** inherited by a detail — the detail tile stays display-only (`annotated=false`);
dimensioning a detail separately is its own decision, not a bugfix.

## Phase 13 — layered drawing display + adjustable spacing  ✅ DONE (2026-07-21)

Feedback from a real project (2 imported PCB STLs, 2026-07-21): Phase 11 (projection cache + cheap paint) did
**not** save usability. Two problems:

1. **Bug — clicking an anchor in a section does not work.** Anchor points are shown, but a left click in a
   section tile starts **moving the tile**, not creating a dimension. Cause: hit-test order in
   `DrawingSheetWidget::mousePressEvent` — the "drag a movable tile" check (`DrawingViewDock.cc:695` †) comes
   BEFORE "click an anchor" (`:704`), and sections are `movable`. Not in standard views (not `movable`).
2. **Performance — dragging a dimension or a section is slow.** The dimension does not follow the cursor, jumps
   only on release, then everything redraws. Cause: every drag frame (`mouseMoveEvent` → `update()` →
   `paintEvent`) redraws ALL geometry of all tiles. 11C made one paint cheaper, but with a large mesh even one
   full repaint takes longer than the mouse interval → Qt merges and drops frames. Confirms that 11B/11C are not
   enough and layering is necessary.

Split into **two steps** (13A rendering, then 13B layout), planned together, implemented one after the other.

### 13A — layers + pixmap cache (per tile)  ✅ DONE (2026-07-21)

Commit `dc5944b76`. Bug (hit-test order) fixed and verified headless (clicking an anchor in a section wrote
`// @dim TOP R proj=sectiona`). Layering: tile geometry in its own cached `QPixmap`
(`DrawingSheetWidget::TileLayer`, key `tileId`), `paintPlacement` split into `renderTileGeometry` (to the
pixmap) + `paintTileOverlay` (live). Two-stage zoom via `zoomSettleTimer` (150 ms); the scaled blit matches the
overlay because `ratio*builtScale == k`. The cache survives a dimension edit's `setSheet`, dropped on mesh
change via `drawingGeomVersion` (MainWindow bumps it with the projection cache). Verified headless: dimension
drag follows the cursor, pan and zoom aligned, no visual regression.

Decision (user, 2026-07-21): **every tile — view, section or detail — is its own layer (pixmap).** Moving a tile
on the sheet is then not a special case but "pan of one tile": its origin changes, the sheet is recomposed by
blitting. Unifies all operations:

| operation | what happens | cost |
|---|---|---|
| composing the sheet | blit each tile at its position | — |
| moving a tile (section/detail) | change one origin, re-blit | instant |
| pan | shift all blits | instant |
| dimension/label drag | live dimensions over finished pixmaps | instant |
| zoom | scaled (blurry) blit, re-render after ~150 ms | instant + sharpening |
| geometry change (F5/F6) | re-render pixmaps | once |

Work:
1. **Split `paintPlacement`** into `renderTileGeometry` (fills + hatch + edges → pixmap) and `paintTileOverlay`
   (title, dimensions, angles, cutting lines, detail marks, labels, anchors → drawn live over the blit).
2. **Pixmap cache per tile** (key = tile identity) with the scale it was built at. Invalidate only on geometry
   change, zoom change, exposure of a new area by pan.
3. **`paintEvent`**: for each visible tile ensure a current pixmap → blit at position → live overlay.
4. **Two-stage zoom**: `QTimer` ~150 ms; scaled blit while the wheel turns, re-render + swap after it stops.

Catch (a constraint, not a decision): at high zoom a tile's pixmap is much larger than the canvas → rasterize
only `bbox ∩ (canvas + margin)`. Consequence: dragging a tile very far at high zoom renders the edge with a
delay. At fit zoom (where tiles are really rearranged) it fits whole → smooth. Memory is bounded.

**The anchor-click bug in sections** is fixed separately and first (independent): test the anchor / label marker
BEFORE tile dragging. The anchor has a small hit radius (12 px), a click outside dots falls through to tile
dragging — the right priority.

### 13B — adjustable spacing + `// @sheet` (builds on 13A)  ✅ DONE (2026-07-21)

Standard views stay in the fixed ISO-E layout, only the **spacing between them** changes. Sections are still
dragged (`at=` to source) — unchanged. User's decisions (2026-07-21):

- **Numeric field "spacing (mm)"** next to the view checkboxes. Replaces the fixed `gapMm` (16) with a user value
  → goes into `computeSheetLayout`.
- **"auto" button**: computes the spacing from the dimension layout so that a target gap (default 10 mm) remains
  between adjacent tiles.

Clarifications (agreed):
1. **What "auto" measures:** the actually drawn extent of the tile **including overhang of dimensions and
   labels**, not just the geometry bbox — otherwise dimensions still overflow into the neighbor. Extent = geometry
   + dimension lines + labels; the gap is computed between these extended extents.
2. **One value, not separate H/V** (for a start): "auto" sets what the tighter direction needs. Possible split
   later.

**`// @sheet` carries the WHOLE sheet state** (user's decision 2026-07-21: gap + views + scale + fill). One
sheet-level comment, keeps WYSIWYG (dock == export) and survives reload:

```
// @sheet gap=12 scale=2 views=front,top,right fill=on
```

- **`gap=`** spacing in mm (13B core).
- **`views=`** which of the 6 standard views are checked (user's idea — previously only dock UI state; now it
  travels with the file).
- **`scale=`** sheet scale (previously the non-persistent "Scale" spinbox).
- **`fill=`** color fill on/off (previously a non-persistent checkbox).

Consequence: toggling a view checkbox / changing scale / fill / gap **writes to the source** (like
sections/dimensions), and `refreshDrawingViews` reads `// @sheet` and sets the dock controls from it. Beware of
feedback: **block signals** when setting controls from the source, otherwise a loop. Without `// @sheet` the
defaults apply; the first change creates the line (pattern `// @section … at=`).

### 13C — non-blocking pixmap rebuild (builds on 13A, after 13B)  ✅ DONE (2026-07-21)

Feedback (user, 2026-07-21): "while redrawing runs, you cannot drag" — the one-time pixmap rebuild (after F5 /
zoom sharpening / view switch) runs synchronously on the UI thread and freezes the UI for a while on a large mesh.
Control is otherwise "much better". Options:
- **Incremental render** (one tile per event-loop cycle, `QTimer(0)`), or
- **worker thread** (`QImage` in a thread → `QPixmap` on the UI when done).
Show the old (scaled) pixmap during the rebuild, as zoom does. Decided to handle it **after 13B and measure** —
the current state may be enough.

### Order
Bug (hit-test) ✅ → 13A (layers/pixmaps) ✅ → user measurement ✅ → 13B (spacing + `// @sheet`) ✅ → 13C
(non-blocking render) ✅. All of Phase 13 done 2026-07-21, verified headless; awaiting the user's measurement on a
real project.

---

## Phase 14 — `bend()`: bending geometry (flex PCB)  ✅ DONE (2026-07-23)

### Motivation

The user has an STL of a flexible PCB exported **flat** and needs it bent in the model. Previously impossible:
OpenSCAD has only affine transformations (`multmatrix`), and library solutions (BOSL2 `skin`/`path_sweep`) work only
on geometry they generate themselves — **they cannot deform an imported STL**. A builtin node below mesh level can.

### Considered alternative (rejected)

The original idea was a general `deform(from=[…], to=[…])` — two equally long point lists, geometry inside the convex
hull mapped to the output hull. Rejected: for N > 4 points no affine map exists, so "linear" must be piecewise linear
(Delaunay tetrahedralization + barycentric coordinates), a cage with generalized barycentric coordinates, or RBF/TPS —
each behaves differently and the user would have to hit the points right. For the real task (bending a flex) an analytic
bend is simpler, more accurate and easier to control.

### Specification (DECIDED 2026-07-23)

```scad
bend(at = 10, r = 2, angle = 90, xlim = [undef, 60], ylim = [-6, 6], zlim = [-1, 5])
  children();
```

- **Hardwired orientation**: the board lies in XY along +X, bends around the **Y** axis, neutral fiber **z = 0**,
  positive `angle` curves towards **+Z**. Other orientations by a wrapping `rotate()`. A selectable axis was
  **rejected** — it would change the meaning of `ylim`/`zlim` and be confusing.
- **`at`** — x of the dividing plane, **`r`** — neutral fiber radius (> 0), **`angle`** — bend angle in degrees (0 =
  identity).
- **`xlim`/`ylim`/`zlim`** — optional ranges `[lo, hi]`, `undef` in either position = unbounded. A vertex must pass
  **all** given limits, otherwise the bend **does not touch it at all** (identity). Limits are evaluated in **input**
  (i.e. current, possibly already bent) coordinates.
- **`$fa`/`$fs`/`$fn`** control the number of arc segments via `CurveDiscretizer` (same semantics as `cylinder`).
  ⚠️ **Beware the default `$fs = 2`**: for small radii it is the binding condition and the bend comes out coarse —
  `r=2, angle=90` gives only 2 segments with defaults and `$fa` changes nothing (min() picks the coarser of the two,
  exactly as in `cylinder`). Measured on a 30×10×0.4 board: defaults 84 triangles, `$fs=0.2` and `$fn=32` both 444. For
  a real flex set `$fn` or `$fs`.

### Map (single formula, C1 continuous)

`Θ` = `angle` in radians, `R = sign(Θ)·r`, `L = r·|Θ|`, center `C = (at, 0, R)`.

```
u = x - at
u ≤ 0  → θ = 0,    s = u        (fixed part, identity)
u ≥ L  → θ = Θ,    s = u - L    (rigid zone behind the arc)
else   → θ = u/R,  s = 0        (arc)

bent = C + Ry(-θ) · (s, y, z - R)
```

Check: for `u ≤ 0` it gives exactly `(x,y,z)`; at `u = L` both branches agree. Fibers above the neutral plane stretch,
below it compress — physically correct flex behavior, as the user wants.

The end frame of the arc is `translate([at + r·sin(angle), 0, r - r·cos(angle)]) rotate([0, -angle, 0])` — the user
applies its inverse to bring the result back to XY before the next bend.

### Chaining (the user's model)

The user **does not nest bends directly**; `rotate`/`translate` go in between so that the next bent part lies in XY
again:

```scad
bend(…)                      // 3rd bend
  rotate(…) translate(…)     // back to XY
    bend(…)                  // 2nd bend
      rotate(…) translate(…)
        bend(…)              // 1st bend
          import("pcb.stl");
```

Consequence: **`bend` is stateless**, works only in current coordinates, remembers no developed length and does not
depend on nesting order. Limits then solve real situations: `ylim` selects a narrow tab, `xlim` cuts off the rigid zone
from above, `zlim` excludes what previous bends already lifted and what happens to reach into the X range of the current
bend.

### Discretization

A flat STL has a rectangle made of two triangles — without splitting the bend would not show. Cutting planes
(Sutherland–Hodgman on triangles, halves fan-triangulated):

1. **mask planes** (`xlim`/`ylim`/`zlim`, finite limits only) — on all triangles; so a possible tear is a **clean opening
   with a straight edge** instead of a stretched membrane,
2. **band planes** `x = at + k·L/N`, `k = 0…N` (`N` from `CurveDiscretizer`) — only on triangles with at least one vertex
   inside the mask.

Triangles not crossing a plane pass unchanged → splitting is automatically local, nothing is added outside the band.

The split point is computed from a **canonically ordered** vertex pair (lexicographically) so that two adjacent triangles
sharing an edge get a bit-identical point and `PolySetBuilder` (Reindexer) merges them → the mesh stays manifold.

Face colors (`color_indices`/`colors`) are inherited when splitting.

### Checks

- **Tears**: an edge with one vertex passing the mask and the other not, **where also** the passing vertex really moves
  (in the `x < at` region the map is identity, those edges do not count). Reported as **Warning**, not Error — a torn
  model may be intended and a hard error would be annoying; but silence is not an option, because a non-manifold mesh
  makes later booleans in Manifold fail with an unintelligible error elsewhere.
  ```
  WARNING: bend(): region boundary cuts through material (247 edges, max gap 3.8)
  ```
- **Minimum bend radius**: `r ≤ max(z)` on the inner side → the map flips and the mesh self-intersects. Warning,
  physically = the flex's "minimum bend radius".
- `r ≤ 0` → Error, empty geometry. `angle == 0` → identity without splitting.
- 2D children → Warning "bend() requires 3D geometry", children pass unchanged.

### Engine integration

- `GeometryEvaluator::visit(BendNode)` following `visit(RenderNode)` (`GeometryEvaluator.cc:644`):
  `applyToChildren(UNION)` → `PolySetUtils::getGeometryAsPolySet()` → `bendPolySet()`.
- `CSGTreeEvaluator::visit(BendNode)` following `visit(RenderNode)` (`CSGTreeEvaluator.cc:359`): a nonlinear map does not
  fit the CSG tree (`CSGLeaf` carries a 4×4 matrix), so the subtree is **materialized as one leaf** — in F5 `bend()`
  behaves like `render()`. **In the target case the cost is zero**: the child is a single `import()`, i.e. a ready
  PolySet, no booleans.

### Implementation steps

1. `src/core/BendNode.{h,cc}` — node, `toString()` (must print `at/r/angle` and the limits, otherwise two different bends
   collide in `GeometryCache`), `register_builtin_bend()` following `color()`.
2. Hookup: `NodeVisitor.h`, `Builtins.cc`, `node_clone.cc`, `CMakeLists.txt`.
3. `src/geometry/bend.{h,cc}` — plane cutting, map, tear statistics.
4. `GeometryEvaluator` + `CSGTreeEvaluator`.
5. Tests.

### Tests  ✅ 23 tests, all green

- `tests/data/scad/misc/bend-node.scad` → `dump-bend-node`/`echo-bend-node`: the dump carries all parameters including
  limits and `$fn/$fa/$fs` (needed for `GeometryCache`), echo catches warnings for an invalid and an empty range.
- `tests/data/scad/3D/features/bend-tests.scad` — auto-globbed into
  `dump`/`render-{cgal,manifold}`/`preview-*`/`throwntogether-*`/`render-csg-cgal` (5 cases: 90°, negative angle, `ylim`
  on one of two tabs, chaining, `angle=0`). Golden PNGs checked by eye.
- `tests/data/scad/stl/bend-export.scad` in `EXPORT_STL_TEST_FILES` → `export-stl`, `-stdout`, `-manifold`,
  `export-binstl`, `-stdout`. **Both backends give byte-identical output**, so the shared golden file holds.
- `src/geometry/bend_test.cc` (8 Catch2 tests): identity for `angle=0`, bbox and watertightness after bending, locality
  of splitting (a 30 and a 60 board give the same triangle count), mask outside material = identity, tear detected and
  not detected, minimum radius flag, negative angle. The `CMakeLists.txt` glob takes only `src/utils/*_test.cc`, so the
  file is added **explicitly** with `list(APPEND TEST_SOURCES …)` — a wider glob would pull in the dead
  `src/geometry/linear_extrude_test.cc`.

### What the tests revealed

The "mask outside material" unit test found a real bug: in the fixed part (`u ≤ 0`) the map computed `at + (x - at)`,
which in floating point does **not return bit for bit**. A vertex on the mask boundary then differed by one ulp from its
neighbor on the unmasked side, `Reindexer` did not merge them and the mesh silently opened — without a warning, since a
~1e-16 shift is below the tear threshold. Fixed: for `u ≤ 0` the input point is returned unchanged.

### Regression

Whole suite `xvfb-run ctest -j6`: 5 failures, all from the handful of known flaky image tests under llvmpipe (Phase 0) —
100 % pass with `-j1`. Nothing new.

---

### 14B — classifying the rest by connectivity  ✅ DONE (2026-07-23)

**The problem 14A could not solve.** The mask says "what bends", and everything else freezes. But a typical flex is a
**narrow rib between two wide plates**: masking the rib width with `ylim` also drops the wide plate at the other end from
the mask, although it is physically attached to the bent end and must move with it. In 14A it stayed put and the board
tore.

**Rejected: manual `carry_*` regions.** Three more parameters, and the user would have to hit the region right. The user's
idea (2026-07-23) is better.

**Chosen — mesh connectivity.** No new parameter:

1. Triangles **inside the mask** get a label by `x`: `fixed` (`x < at`), `arc`, `carried` (`x > at+L`).
2. Triangles **outside the mask** are flood-filled into groups over **shared edges** (not a shared vertex).
3. A group inherits the fate of the masked material it touches: attached before the dividing plane → stays, attached
   behind the arc → moves rigidly.

The rigid motion is `BendMap::rigid()` — **deliberately the same expression** as the `u ≥ L` branch of `operator()`, so
carried material and the bent end join bit for bit and there is no seam. That is the main reason the whole scheme is
usable: the carry region need not be hit exactly.

**Pathologies, each reported:**

| case | behavior |
|---|---|
| group touches **both fixed and carried** (a bridge around the bend) | no rigid motion fits → freeze + Warning |
| group hangs on the **arc** | it tears off → Warning |
| group touches **nothing** (separate shell — a component just lying on the board) | judged by its **own position**: entirely behind the band → moves, else stays |
| disconnected group lies **across** the bend | same ambiguity as a bridge → freeze + counted in `conflict` |

Plus always a one-line summary (`message_group::NONE`) showing what happened: `bend(): 4 part(s) outside the bend region:
2 fixed, 2 carried along (0 of them connected to nothing, placed by position)`. `fixed + carried` always equals `groups`;
`conflict`/`on_arc`/`isolated` are orthogonal notes.

**Robustness.** The connectivity graph is built on **welded** positions (`Grid3d<int>(GRID_FINE)`, also checks neighboring
cells), so hairline cracks from a STEP conversion do not split the mesh. Welding does not change output geometry, only
classification. Verified that `import_stl.cc` builds the mesh through `PolySetBuilder`/`Reindexer`, i.e. **an imported STL
has unified vertices** (round trip: block = 12 triangles over 8 vertices, 0 unpaired half-edges).

**Step order (important).** Classification runs **after** mask cuts but **before** band cuts. If the band were cut first,
T-junctions would appear at the mask boundary (the bent triangle split, its unmasked neighbor not) and the edge would
vanish from the graph → wrong seeding of the group. Tear detection uses the same edge map and is now three-state.

**What it does not replace.** `zlim` stays. The mask decides what is **deformed**; connectivity decides what happens to the
**rest**. A tab lifted by a previous bend lies spatially inside the mask box, so without `zlim` it would still be deformed.

**Performance.** Connectivity analysis costs nothing measurable: a board with 149,004 faces (`import` STL) takes **1.55 s
with or without a mask** — time goes to import, tessellation and export, not the bend. No reason to make it optional.

**Tests:** +3 unit tests (rib between two plates: 4 groups, 2 stay, 2 move, 0 tears, watertight; bridge across the bend: 2
conflicts; disconnected shell before / behind / across the band) — 11 unit tests in total, 51 assertions. A sixth case
(rib) added to `bend-tests.scad`, golden PNGs regenerated and checked by eye. The test helper `makePlate()` builds the
plate on a **shared vertex grid** — blocks placed side by side are not edge-connected and would test nonsense.

**Regression.** Whole suite `-j6`: 1 failure (`render-dxf_text-metrics`), passes serially — again just llvmpipe flakiness,
and a different test than last time.

---

### 14C — `glue`: cohesion across a gap (disconnected imported STL)  ✅ DONE (2026-08-18)

**Problem.** 14B decides the fate of material outside the mask by **mesh connectivity** — flood fill over shared edges,
welded by `Grid3d(GRID_FINE)`, i.e. ~1e-6 mm tolerance. But real imported STLs are often **not** connected: components are
separate shells that only stand on the board, and format conversion can split a body into pieces that touch but share no
vertex. Such a piece ends up in `groups_isolated`, is decided by its **own x position**, and freezes when it lies across
the band — while the board under it moves away. The model falls apart.

**Rejected: make the mesh connected (weld / add bridges / union).** It would solve nothing extra — after joining, flood
fill would merge the pieces into one group, exactly what proximity gives. But it would cost much more: for overlapping
shells "connecting" means a boolean union (over ~150k faces with coplanar faces from a foreign STL, on the order of minutes
and frequent failures on self-intersections); for shells with a gap it means **generating new geometry** (where does the
bridge go? what cross-section?) that would reach the export as material that physically is not there and would itself deform
in the bend. Above all it would break the property 14B stands on: **welding is only for classification, the output mesh does
not change by a single vertex.** Whoever really wants a union can do it outside `bend()` — it is orthogonal.

**Chosen — proximity as a second cohesion relation.** New optional parameter:

```scad
bend(at = 10, r = 2, angle = 90, ylim = [-6, 6], glue = 0.1) import("pcb.stl");
```

- `glue` = tolerance in model units; **default 0 = exactly the previous behavior** (zero regression, existing golden files
  hold).
- **Vertex vs. triangle** metric: pieces belong together when some vertex of one is closer than `glue` to a triangle of the
  other. Vertex-vertex would not suffice — typically a component stands in the middle of a large board triangle, where the
  nearest board vertex is in a corner, far away.
- Proximity sets **the same** `TOUCH_FIXED/ARC/CARRIED` bits and `unite()`s groups like the edge relation, so all 14B logic
  (inheriting fate, conflicts, isolated pieces) applies unchanged.
- **Conflicts are handled as before**: a piece close to both the fixed and the moving side = a bridge across the bend, no
  rigid motion fits → freeze + Warning. No "closer side wins", which would silently hide a real problem.
- Tears are still counted **on edges only** (`findTears`). Pieces joined by proximity share no edge, so they do not "tear" —
  they would only drift apart, which `glue` prevents.

**Classification always runs**, even without a mask (`if (params.hasMask())` used to skip it). Verified safe: without a mask
`inRegion[i] = true` for everything, so no group arises and classification has nothing to change — only `findTears` is
added, i.e. extra diagnostics, not different geometry.

**Spatial index.** Vertices go into a uniform grid with cell `h = max(glue, median edge length)`; for each triangle, cells
intersecting its bbox inflated by `glue` are visited and the exact point–triangle distance computed. Deriving the cell from
triangle size, not `glue`, is essential: with a `glue`-sized cell a 100×100 mm board and `glue = 0.01` would mean 10^8
cells. With `glue = 0` the whole step is skipped, so existing models pay nothing.

**Order note.** Proximity runs where the edge flood fill does — **after** mask cuts and **before** band cuts (see 14B,
otherwise T-junctions).

### What the implementation revealed

**Contact point, not centroid.** The "vertex against face" unit test (board as a single `cube`, top face of two huge
triangles) revealed that `touchOf` decides by the region triangle's **centroid** — and because classification runs *before*
band cuts, one facet can span the whole arc. A component in the middle of such a facet then inherited `TOUCH_FIXED` from one
half and `TOUCH_CARRIED` from the other → false conflict and freeze. Proximity therefore takes the zone from the **x of the
contact point** (`touchAt(x)`), not the whole triangle. The edge path still uses the centroid; with a shared edge the
inaccuracy is smaller (the neighbor is always right next to it), but it is the same latent problem — see "Known leftovers".

**The spatial index must skip region×region.** The first version indexed all vertices and tested every triangle against all
— but the vast majority of pairs are "board against board", both in the region, and are discarded anyway. So the index is
built twice (everything / outside the region only) and a triangle **inside** the region queries only the second. Measured on
83,084 triangles: `glue = 0` 0.72 s, `glue = 0.2` **1.71 s before** this change and **1.18 s after**. So proximity costs
~0.45 s / 83k triangles and only with `glue` on; `glue = 0` skips the step and is bit for bit as before.

### Tests  ✅

- `src/geometry/bend_test.cc`: +5 tests (16 total, 76 assertions) — a component lying on the board across the arc end
  (freezes without glue, moves with glue and reports `on_arc`), vertex×face measurement on a board of two huge triangles,
  two shells of one part with a hairline gap, a bridge across the bend (conflict stays), and that `glue` does not reach
  farther than allowed (gap 0.5 vs. `glue = 0.2`).
- `tests/data/scad/misc/bend-node.scad`: `glue` in the dump only when used + warning for negative `glue`.
- `tests/data/scad/3D/features/bend-glue-tests.scad` (**new file**, so the golden PNGs of `bend-tests` need no regeneration)
  — 4 cases, auto-globbed into `dump`/`render-*`/`preview-*`/`throwntogether-*`/`render-csg-cgal`.
- Verified live: without `glue` the bbox ends at x = 24 (the component stays), with `glue = 0.2` at x = 17 (moved with the
  board).
- Full `xvfb-run ctest -j6`: 7 failures, all pass serially = known llvmpipe flakiness, none concerns `bend`. Unit tests 292
  assertions / 33 tests.

### Known leftovers (not solved in 14C)

- **The edge path still decides by centroid.** With a very coarse mesh, `touchOf` at a shared edge may point to material
  away from the contact. The fix would be to take the x of the shared edge; left alone because it would change 14B golden
  files and the deviation is small for an edge-connected mesh.
- **Tears are counted on edges only.** Pieces held by `glue` are not edge-connected, so they are not counted in
  `torn_edges` — but they cannot drift apart because they share a zone.
- `EPS = 1e-9` is still absolute, not relative to model size.

## Phase 15 — `view()`: switchable views (model states) + per-view drawings/cameras  ✅ DONE (2026-07-27)

### Requirements / motivation
There was **exactly one implicit scene** = the whole `rootNode`; drawing and cameras project/render the whole tree
(`MainWindow::refreshDrawingViews`, `refreshCameras`). The author needs to show and measure **different components and
assembly states** from **one source**: a single part with its dimensions, then the whole with other dimensions, possibly
"assembled / exploded". Goal: **named views** switchable in the GUI, and **headless** batch generation of PNGs (cameras)
and technical drawings from them.

### Decisions (discussed 2026-07-27)
- **Two orthogonal axes, not one list.** "View" = *what* is shown (selection/state). *How* you look at it (camera vs.
  drawing) stays a second axis → the two windows `CameraViewDock` and `DrawingViewDock` **stay separate**, just reacting to
  a common active view selector. A component can have both 3D and a drawing.
- **Syntax = structural module `view("name"){ … }`**, not a pile of `if ($view==…)`. More readable and — above all —
  annotations inside the block **structurally belong** to it (see scope below). In practice sugar: turns the active view on,
  others off.
- **Semantics = re-instantiation, NOT a visibility filter.** An inactive `view()` returns an empty group (like the
  camera/section markers, see CLAUDE.md), switching = re-evaluating the tree. **No new cross-cutting visibility concept** in
  CSG/Geometry/export/picking/measuring — an inactive block simply is not in the tree. (The tag variant "one evaluation +
  filter" was rejected precisely for that invasiveness.)
- **Handles "another position/state" too, not just show/hide.** A component is written in each block with its own
  transformation; a `dimref()` inside is instantiated with **that block's matrix**, so dimensions fit per view by themselves.

### Semantic model (6 rules)
1. **Geometry outside all `view()`s = common, always visible.** No `view()` in the model → exactly the **previous behavior**
   (everything visible, one implicit view) → backward compatibility for free.
2. **Views form a tree** (siblings = alternatives, children = refinement). **Active = one node.** Render = **common + all
   `view()` blocks that are the active node or its ancestors**; not siblings and unselected branches.
3. **Accumulation downwards** ("what is outside is also inside"): outer content flows into the inner view. E.g.
   `view("assembly"){ housing(); view("exploded") …lid; }` — with `exploded` active, both `housing` **and** the exploded
   `lid` are visible. The opposite direction would show the lid in two positions = nonsense. **Geometry and annotations
   accumulate the same way.**
4. **Default = root** (common only). **When the root is empty** (whole model inside blocks) → auto-move to the **first
   child**, otherwise root.
5. **A clicked dimension/label → inside the deepest active block** (before its closing `}`). Root/no view → **end of file as
   before**. Moving a dimension between views = moving its `// @dim` line.
6. **Selector = tree** (name the root `(all)`/`(common)`). **Completely hidden if the model has no `view()`** → zero UI
   change for existing models.

### Annotation scope = structural, by enclosure (also answers the "third question")
Annotations (`// @dim`, `// @sheet`, `// @detail`, `// @label`) bind to a view because their **line lies inside a `view()`
block** — **no `view=` key**. Mechanics: `view("x")` is a real `ModuleInstantiation` with a scope, the AST gives `[firstLine,
lastLine]` (up to `}`); collectors/`CommentParser` just put each annotation into the view whose range contains it (nesting →
deepest). `// @sheet` (formerly **a single global one**) thus becomes **per-view**. The view list + annotations can be obtained
**just by parsing the source** (no evaluation); a specific view's geometry only by evaluating with that view active.

> Note: writing "inside" needs the block form `{ }`. For `view("x") child();` without braces there is nowhere to insert →
> write-back **auto-wraps** the block in `{ }`, or we say a view carrying annotations must be a block.

### Implementation steps
- **15A — builtin `view()` marker.** ✅ DONE. `ViewNode` (transparent container, `src/core/ViewNode.{h,cc}`), registered in
  `Builtins.cc`, `$view` default, `NodeVisitor` forwards to `AbstractNode`. Inactive = 0 children = empty group (no special
  case in evaluators). **Tests:** `dump/echo-view-node` green.
- **15B — "active view" state + re-instantiation.** ✅ DONE (core). `$view` = vector of strings (remaining path); `view("x")`
  matches `$view[0]`, instantiates children with `$view := tail` (control-style builtin, `Children(inst->scope, childCtx)`).
  Injected via `RenderVariables.viewPath`. **Tests:** `dump-view-active` green; nesting + downward accumulation verified.
  (Auto-move to the first child for an empty root = postponed, cosmetic.)
- **15C — view tree + GUI selector.** ✅ DONE. `collectViews(SourceFile*)` from the **AST** (not nodes → also sees
  inactive/nested ones and across `include`). Combo in the editor toolbar
  (`setupViewSwitcher`/`refreshViewSwitcher`/`onViewSwitcherChanged`), indented tree, hidden without `view()`; selection →
  `actionRenderPreview()` with the active path → preview+cameras+drawing recomputed. Headless smoke test (Xvfb) without a
  crash; live clicking to be verified by the user. (Formal Qt Test = postponed.)
- **15D — bucketing annotations by enclosure.** ✅ DONE. `src/gui/ViewScope.{h,cc}` (pure, testable): `resolveBlocks` (brace
  matching, path-aware via `getFullpath`), `ownerPath`, `isPrefix`. `refreshDrawingViews`: per-view `// @sheet` (deepest owner
  prefix of the active path) + dimension/label filter by owner prefix (kvota= dims have sourceLine -1 → owner root → always).
  **Tests:** `ViewScope_test.cc` (26 assertions) green; regressions unchanged. Plan was: extend
  `collectSections/Dimrefs/Cameras` + reading `// @…` with **assignment to a view by line range** (deepest enclosure);
  `// @sheet` per view; the drawing shows the active view's annotations + those inherited from ancestors. **Planned tests:**
  cmdline echo — an annotation in a block belongs only to it; an ancestor's annotation is inherited by the child.
- **15E — write-back inside the block.** ✅ DONE. `MainWindow::insertAnnotationLine` inserts `// @dim`/`// @label` (and
  `// @sheet`) **before the `}` of the active block** (`ViewScope::insertLine`), indented; root or non-block `view()` → EOF
  (fallback = original behavior). `onDrawingSheetSettingsChanged` also **replaces** the `// @sheet` owned by exactly the active
  view. **Tests:** `ViewScope_test.cc` (insertLine targets `}`, single-statement → -1); GUI smoke without a crash. Live round
  trip to be verified by the user. (Auto-wrapping a one-line `view()` = postponed, falls back to EOF.)
- **15F — headless batch (two selection modes).** ✅ DONE. For each selected view `$view` is set and the tree re-evaluated,
  then the existing export runs (STL/PNG/…; cameras via `--export-cameras`, 4C drawing the same way). **View selection**
  (option `--model-view`, because `--view` is taken by viewport options):
  - **A) all views** — `--all-model-views` walks the whole `view()` tree, one file per view.
  - **B) selected list** — explicit subset, repeated `--model-view A --model-view B`; nested view as a path
    `--model-view assembly/exploded`.
  The view tag goes into the output name (`out.stl` → `out_A.stl`, `out_assembly_exploded.stl`); with a **single**
  `--model-view`, `-o` stays unchanged. Without `--model-view*` → root as before. **Tests:** `dump-view-active` (`--model-view`
  changes the tree) green; verified by hand: single/list/all/nested STL exports.

### Headless (key value) — two selection modes
> **Note:** the option is `--model-view` (and `--all-model-views`) because `--view` is taken (viewport display options:
> axes/edges/…). The view tag goes into the output name (`out.svg` → `out_assembly.svg`); with a **single** explicit
> `--model-view`, `-o` stays unchanged.

From one `.scad` (verified on geometry exports; camera/vector go the same way through the active `$view`):
- **A) all views** at once: `openscad model.scad --all-model-views -o out.stl` → `out_<view>.stl` for each `view()` (nested
  ones as `out_a_b.stl`).
- **B) selected list**: `openscad model.scad --model-view pcb --model-view housing -o out.stl` → `out_pcb.stl`,
  `out_housing.stl`. Nested view as a path: `--model-view assembly/exploded`.

Builds directly on 4A (cameras) and 4C (vector) — before evaluating each view, `$view` is set and the tree re-evaluated.

### Backward compatibility
A model without `view()` = one root = everything common = **no change** (selector hidden, dimensions at EOF, preview shows
everything). Existing drawings/cameras/`// @sheet` work as before (fall into the root).

### Import and multiple files (`import` / `include` / `use`)
Four cases, each different:
1. **`import("part.stl")` (mesh):** no special interaction — ordinary geometry in a `view()` block or the common part; an
   inactive view does not import it (see perf/mesh cache).
2. **`include <lib.scad>`:** inserts foreign top-level code → its `view()` blocks become part of the view tree.
   **Required:** (a) **path-aware annotation scope** — a `// @dim` belongs to a block only when both the **same file** and the
   line range match; bucket key = `(path, line)` (`Location` already carries `path`). (b) **annotations do not cross the file
   boundary** into an enclosing view (a `// @dim` in an included file is not assigned to a `view()` block in the main file).
   Note: verify that the grammar allows `include` **inside** a `view(){ }` block.
3. **`use <lib.scad>`:** definitions only, top-level `view()` is not executed; a view arises only by instantiating a module (→
   case 4).
4. **`view()` inside a module / loop (also from another file):** arises only by evaluation, a static source scan does not see
   it; moreover a nested inactive `view()` is not instantiated → **the whole nested tree cannot be enumerated at once**.
   **Decision for v1:** views must be **literal `view("name")` blocks** (also across `include`), enumerated by a source scan
   (path-aware). Views generated by a module/loop with a computed name = **outside v1** (they work geometrically when their name
   is active, but do not appear in the selector). Full enumeration by a separate pass = **later** (→ 17B).

### Risks
- **Re-evaluation performance** with heavy imports (149k-face STL, Phase 14) → switching may stutter. **Mesh cache of imports
  across re-evaluations = postponed** (decided not to solve now); handle by measurement if it becomes a problem.
- **Write-back into a block** is more fragile than appending at EOF (finding the right `}`, auto-wrapping a one-line
  `view()`). Well bounded, but watch edge cases (empty block, comment right before `}`).
- **An empty root** must not surprise the user with an empty preview → auto-move to the first child (rule 4).

### Postponed (forward-compat, not now)
Long-term "SCAD-like" variant: annotations as **real child modules** inside `view()` (`dim("a","b", offset=…)` instead of
`// @dim`) — location and world matrix from the AST for free, no source re-parsing or line bucketing. The `view()` container is a
**stepping stone** to it; migration = rewriting `comment_parser.y` + collection = a separate large project, **much later**.

## Phase 16 — CLI: per-view cameras + technical drawing to a file

### Requirements / motivation
From one `.scad` the author wants to generate in **headless/CLI** for selected views (`--model-view` / `--all-model-views`): (A)
**camera images** and (B) a **technical drawing** (ortho views + dimensions + sections + details + sheet) to **SVG / PDF / PNG**
(or DXF). Adds visual outputs to the Phase 15 headless batch.

### 16A — per-view CLI cameras  ✅ DONE (2026-07-27)
`export_cameras` (`src/openscad.cc`) rewritten from a single evaluation to a **loop over views** (`resolveViewSpecs`, shared with
`cmdline`): for each selected view it sets `$view`, re-instantiates the tree and renders its `camera()` markers
(`render_camera_preview` → offscreen GL). `--export-cameras out_` honors `--model-view A` (cameras inside `view("A")`) and
`--all-model-views` (view tag in the name: `out__A_hero.png`). No selection = root as before. Verified; regressions green.

### 16B — CLI technical drawing  ✅ DONE (2026-07-27)

**How it turned out.** Instead of a risky extraction of the 300-line `refreshDrawingViews`, a **low-risk path through the GUI** was
chosen: the CLI **reuses the whole existing pipeline** by running `MainWindow` **headless** under an offscreen `QApplication` (like
the GUI tests) and letting the dock build the data:
- **16B-1 (safe extraction)**: `renderToFile`+`Placement` moved to file-scope `renderSheetToFile` + added **PNG** (QImage); new
  public static `DrawingViewDock::exportDrawingSheet(...)` and `exportToPath(path)` (export without a dialog). The dock's
  `exportDrawing` is now a thin wrapper → no GUI behavior change.
- **16B-3 (control)**: `MainWindow::exportDrawingHeadless(modelViews, all, prefix, ext)` — for each view sets `$view`, calls
  `actionRenderPreview()` (**synchronous**: `compile`→`compileDone`→`csgRender`→`refreshDrawingViews`), then
  `dock->exportToPath()`. `gui()` got a `CliDrawingExport*` parameter and runs the export via `QTimer::singleShot`, then quits. New
  CLI option `--export-drawing <prefix>` (+ `--drawing-format`, default svg) in `openscad.cc` routes to `gui()` (guard
  `#ifndef OPENSCAD_NOGUI` — reports an error in headless-noQt).
- **16B-2 (extracting the build side)**: NOT needed — the headless dock run bypassed it. `refreshDrawingViews` stayed untouched →
  **zero GUI regression risk**.

**Runtime.** Needs Qt (full build) + offscreen GL/QPA: `xvfb-run openscad model.scad --export-drawing out --all-model-views` →
`out_<view>.svg`. Verified: SVG (25 polylines + text), PNG (325×280), single and `--all-model-views`.

--- (original plan below, kept as a record) ---

**Problem.** The whole drawing pipeline is **GUI-only and through Qt**:
- **building the sheet**: `MainWindow::refreshDrawingViews` (~300 lines) — geometry projection (silhouette + HLR), resolving
  dimensions/labels (`resolveDrawing`/`resolveLabels`), sections, details, `// @sheet`, per-view scoping (Phase 15D) →
  `OrthoViewData` per view; entangled with `MainWindow`/`DrawingViewDock` members.
- **export**: `DrawingViewDock::exportDrawing` → lambda `renderToFile` (~240 lines) — drawing primitives through **QPainter** → SVG
  (`QSvgGenerator`) / PDF (`QPrinter`), + a custom **DXF** writer. Sheet layout (ISO-E) is `sheetLayout`.

**Qt is OK.** `QSvgGenerator`/`QPainter`/`QPrinter` run **without a display** (offscreen), so the CLI drawing works in the full (Qt)
build without X. The headless-noQt variant was dropped (saving ~20 MB was not worth it), so Qt in the CLI does not matter.

**Steps (safely, each build+test, the GUI must not regress along the way):**
- **16B-1** — extract `renderToFile` + `sheetLayout` into **non-widget** functions (new `src/gui/DrawingExport.{h,cc}` or
  `src/io/`): `renderDrawingSheet(places, sheetWmm, sheetHmm, path, format)`, `format ∈ {SVG,PDF,DXF,PNG}`. **Add PNG** (via
  `QImage`+`QPainter`, DPI parameter). `DrawingViewDock::exportDrawing` then just calls it → neutral refactor.
- **16B-2** — extract sheet building from `refreshDrawingViews` into `buildDrawingSheet(rootNode, source, viewOptions,
  activeViewPath, sheetSettings) → {places, sheetW, sheetH}`, detached from `MainWindow`/dock (compute members such as
  `viewPxPerMm` locally). Both GUI `refreshDrawingViews` and the CLI then call the same builder. **This is the core risk** (large
  function, lots of state).
- **16B-3** — CLI `--export-drawing <prefix>` (+ `--drawing-format svg|pdf|png|dxf`, else by extension) under an **offscreen
  `QApplication`** (`QT_QPA_PLATFORM=offscreen`): parse+`collectParameters`, loop over `resolveViewSpecs` (shared with 16A), for
  each view `buildDrawingSheet` → `renderDrawingSheet` → `<prefix>_<view>.<ext>`. Optionally `--drawing-separate` ("each view to its
  own file" mode, already in the dock).

**Tests:** cmdline — `--export-drawing` on a model with `dimref`/`section` produces a non-empty SVG (and a PNG with more than a few px
of color); `--all-model-views` a file per view; layout == GUI export (shared `sheetLayout`/`renderDrawingSheet`). Mind offscreen Qt in
CI (`xvfb`/`-platform offscreen`).

**Risks.** 16B-2 is the main volume — detaching from GUI state. Verify that the dock draws and exports **unchanged** (visual regression +
comparing exports before/after). SVG/PDF through QPainter is OK without a display; PNG rasterization too (QImage), no GL needed.

## Phase 17 — per-view export flags for CI  ✅ DONE (2026-08-12)

### Requirements / motivation
A GitHub Action over a model repo should generate **only a selected subset** of outputs: camera images for some views ("how the device
goes together"), a technical drawing for others (assembly and components), only the model for others (components to print). The choice
belongs in the model, not the CI script, so the workflow need not change with every new view.

### Solution
Three independent optional flags on `view()`, all default `false`:

```scad
view(name = "assembly", camera_export = true)                        { … }
view(name = "whole",    drawings_export = true)                      { … }
view(name = "pcb",      drawings_export = true, model_export = true) { … }
view(name = "debug")                                                 { … }  // nothing
```

CLI `--default-model-views` selects the views marked for the **currently running** export (`--export-cameras`→`camera_export`,
`--export-drawing`→`drawings_export`, `-o`→`model_export`), always with the view tag in file names. Nothing marked = warning + no output,
not an error (the CI matrix runs over all models). `--list-model-views[=text|json]` lists views with flags for a matrix job.

Flags are read two ways: at instantiation (`Parameters`, also sees a computed value, goes to `toString()`) and from the AST in
`collectViews()` — there **only a literal** `true`/`false`, because the AST walk does not evaluate expressions. Export view selection uses
the AST path (works for inactive views too).

Implementation details, verification and the workflow template (`doc/ci/render-views.yml`): see `state.md` "Phase 17".

### 17B — enumerating views across scopes  ✅ DONE (2026-08-12)

`view()` is a **label, not an identity**: every block with the given name is active when the name is on the active path (a module called
repeatedly, `for` iterations, two blocks of the same name → union). Instantiation did this since Phase 15; what was added is **enumeration**
(`collectViews`), on which `--list/all/default-model-views` and the GUI selector stand: it also walks the bodies of called user modules
(including `use <>` via `SourceFileCache`, with the definition's scope chain and a recursion guard) and both `if/else` branches; consumers
use `uniqueViewPaths()`, so one path = one output file. Details in `state.md` "17B".

---

## Phase 18 — `slicer_modifier()`: PrusaSlicer modifiers in 3MF export  ✅ DONE (2026-10-15)

### Requirements / motivation

The author clicks slicer modifiers (a region with different infill, more perimeters around a hole, a support blocker…) by hand in
PrusaSlicer after every export. They should live in `.scad` and travel with the model in `.3mf`.

```scad
cube([40, 40, 10]);
slicer_modifier(fill_density = "80%", perimeters = 5)
    translate([15, 15, -1]) cylinder(d = 12, h = 12);
slicer_modifier(type = "support_blocker") translate([0, 0, 10]) cube(5);
```

### Format (verified in PrusaSlicer 2.9.2 sources, `src/libslic3r/Format/3mf.cpp`)

- Object parts = triangle ranges `firstid`/`lastid` (inclusive) in **one joined `<mesh>`**; `<components>` are not converted to parts. The
  vertices of each part must form a contiguous block (the importer takes vertices min..max of the range).
- Part descriptions in the attachment `Metadata/Slic3r_PE_model.config`: `<object id><volume firstid lastid><metadata type="volume" key
  value/>…`; the `type` attribute (`object`/`volume`) is required.
- Part type `volume_type`: `ModelPart`, `ParameterModifier`, `NegativeVolume`, `SupportEnforcer`, `SupportBlocker` (since Slic3r PE 1.42);
  the legacy `modifier="1"` is also written, as PrusaSlicer does.
- Settings = PrusaSlicer's own keys as text (`set_deserialize`). **An unknown key makes the whole file fail to load**
  (`UnknownOptionException`).
- `Metadata/Slic3r_PE.config` (profile) is **not written** — the file is then not a "project", does not overwrite the user's presets, is
  just centered on the bed.
- Coordinates: vertices in object coordinates, build transform identity → OpenSCAD world coordinates suffice.
- PrusaSlicer ignores colors (`basematerials`/`colorgroup`); filament only via the `extruder` key.
- Orca/Bambu read the Prusa format only with an `Application=PrusaSlicer…` header and even then drop everything except part type and
  `extruder` → **not a target**. A new (unreleased) PrusaSlicer branch may read the config only from files marked as PrusaSlicer ≤ 2.99.1 —
  **decided: do not imitate** the header, handle it when it happens.

### Decisions

- Name **`slicer_modifier`** (the word "modifier" already means `# % ! *` in OpenSCAD).
- `type = "modifier"` (default) | `"negative"` | `"support_blocker"` | `"support_enforcer"`; `name = "…"` (else `slicer_modifier N`).
- Settings = **named arguments mapped 1:1 to PrusaSlicer keys**. Values: number → text (integers without a decimal part), string literally
  (`"80%"`), bool → `1`/`0`; other types = warning + skip.
- **Builtin list of valid keys** = `PrintRegionConfig` from PrusaSlicer 2.9.2 + `extruder`, with option types (`PrintObjectConfig` only for
  better warnings — it has no effect on a modifier). Unknown key or value of the wrong type = warning and the key is **not written** (the
  file always loads). Settings on `negative`/`support_*` = warning + skip.
- The node is a **marker** like `camera()`: contributes nothing to geometry (F6, STL, …); in F5 preview children are drawn as background (`%`)
  so it is visible where the modifier is (superseded by 18D).
- Exported to **3MF only** (lib3mf v1 and v2 — both APIs support attachments). Without `slicer_modifier` in the model the output is bit for bit
  as before.
- **One object:** with modifiers the whole model goes into one mesh object (each lazy-union top-level piece = its own `ModelPart`) + modifiers
  as further parts. Assigning modifiers to several objects = outside v1.
- `view()`: nothing extra — a modifier inside a view is exported with the view.
- **Out of scope** (possible follow-ups): `color()` colors → parts with `extruder = N` in one export; `type = "part"`; per-object settings;
  Orca/Bambu.

### Steps

1. **18A language core:** `src/core/SlicerModifierNode.{h,cc}` (builtin, parsing arbitrary named arguments, key validation, `toString` for the
   dump), key list `src/core/prusaslicer_keys.h`, registration in `Builtins.cc`, `NodeVisitor` forward. `GeometryEvaluator`: prune → empty.
   `CSGTreeEvaluator`: children as background. Collection `collectSlicerModifiers(root)` (world matrix as with cameras).
2. **18B export:** `ExportInfo::slicerVolumes` (evaluated geometry in world coordinates + type + settings), filled in the CLI (`openscad.cc`),
   GUI 3MF export and "send to slicer" (`ExternalToolInterface`); `export_3mf_v1/v2`: one object, contiguous vertex blocks, triangle ranges,
   attachment `Slic3r_PE_model.config` (shared XML generator in `src/io/`).
3. **18C tests:** dump/echo `slicer-modifier` (+ unknown key warning), unit test of the XML generator, regression `export-3mf` with a modifier
   (`post_process_3mf` adds the attachment content if present), existing 3MF tests unchanged. Verification in PrusaSlicer (if available) / by the
   user.

### What the implementation revealed

- **Values verified against real PrusaSlicer 2.9.2** (`apt install prusa-slicer`, CLI `--export-3mf` round trip and `--export-gcode`):
  - a wrong **bool / int** (`thin_walls="5"`, `perimeters="abc"`) makes the whole file fail to load ("Invalid value provided for parameter …") → a
    key whitelist is not enough, the value **type** is validated too by option type (Bool/Int/Float/Percent/FloatOrPercent/Enum, table in
    `SlicerModifierNode.cc`);
  - for a wrong **enum** PrusaSlicer only substitutes the default with a warning → enum strings are passed unchanged;
  - **a bare number for a percent option is a ratio**: `fill_density = 50` → 5000 %. For `Percent` options (`fill_density`, `ironing_flowrate`,
    `scarf_seam_start_height`) `%` is appended to a number and a numeric string.
- **Locale:** `snprintf` wrote `2,5` under a Czech locale; numbers are now formatted in `std::locale::classic()`.
- The modifier really affects slicing (cube 40×40×10 with a `fill_density=100` center: 3929 mm of filament versus 2853 mm without it).

### Open / out of scope

- Regression tests were first run only with lib3mf v1 (local Debian 1.8.1); the v2 path (AppImage, lib3mf 2.4.1) was written as a mirror and
  checked with `-fsyntax-only`. Since then the 3MF tests also pass against lib3mf 2.4.1 (see `CLAUDE.md`).

### 18D — display: intersection with the model in color  ✅ DONE (2026-10-15)

**User's decision (2026-10-15).** OpenSCAD does not know *what* is different in the modifier region (infill, perimeters, extruder…), only *where*.
So it marks the **part of the model inside the modifier** (model ∩ M) in another color; the protruding modifier shape itself is normally not drawn.
The user shows the whole shape the standard way with **`#`** (highlight), like a negative volume in `difference()`.

- New parameter **`color`** on `slicer_modifier` (same forms as `color()`: name, `"#rrggbb"`, vector). **Without `color` a default color is used**, so
  the region is always visible in preview.
- **Default: visible everywhere** (F5, camera images, drawings), **can be hidden** (user's refinement 2026-10-15, replaces the original
  "cameras/drawings only with a switch"):
  - F5: toggle in the *View* menu ("Show Slicer Modifiers"), default on;
  - `camera(..., show_modifiers = false)` hides it in the image;
  - drawing: `// @sheet … modifiers=off` + a checkbox in the Drawing dock.
- **Preview / camera images (OpenCSG):** the model stays unchanged; each region is **its own set of CSG products** `model ∩ M` with recolored leaves
  (`CSGTreeEvaluator::getSlicerRegionNodes` → `CsgInfo::compileSlicerRegions` → `OpenCSGRenderer::setSlicerRegionProducts`), drawn **after the model
  with `glPolygonOffset`** (one step closer per further region → the later one wins in an overlap). No boolean computation. ThrownTogether does not draw
  regions (without CSG it would recolor the whole model). Drawing the whole shape as background (`%`) was dropped; `%slicer_modifier` still shows just the
  shape as background.
- **Vector drawing** works with a mesh → a **real boolean** (Manifold, `colorSlicerRegions` in `io/slicer_volumes.cc`): `(model − M) ∪ (model ∩ M)` with the
  second part colored (`setColor`); the union removes inner walls. The resulting mesh is in `DrawingProjCache::mesh` (key geometry + toggle). Visible in the
  existing "Fill colors" path.
- F6 / geometry export: unchanged (modifiers do not belong to geometry).
- Tests: dump `color`, image `preview-*` with a modifier (colored intersection, no protrusion) and with `#slicer_modifier` (whole shape), camera image
  with/without `show_modifiers`, drawing with/without `modifiers=off` (unit over the fill).

#### What the 18D implementation revealed

- **Rewriting the tree to `(R − M) ∪ (R′ ∩ M′)` does not work in OpenCSG.** OpenCSG draws a product's color with `glDepthFunc(GL_EQUAL)` against the depth
  left by previous products. `R′` has faces exactly where `R` does, so it recolored the whole model. Hence separate products with a polygon offset.
- A few pixels of polygon offset artifacts may appear on region edges (visible on the cylinder edge in the `preview-*_slicer-modifier-preview` test).
- **A drawing without "Fill colors" does not mark the region:** the region border lies in the plane of the face (no crease), so edge projection makes no line
  of it. Possible "outlines of color borders" would also change drawings for `color()` — not solved.
- `ManifoldGeometry::toPolySet()` reads the color scheme → the unit test must call `PlatformUtils::registerApplicationPath(current_path)`.
- Tests: `dump/echo-slicer-modifier` (+ `color`), `dump/echo-camera-node` (+ `show_modifiers`), new `3D/features/slicer-modifier-preview.scad` (auto-glob:
  dump/render/preview/throwntogether/render-csg), unit `colorSlicerRegions`. Also verified in `build-lib3mf2`. Verified by hand: camera image with/without
  `show_modifiers`, `--export-drawing` with/without `modifiers=off`, GUI smoke (Xvfb). The *View → Show Slicer Modifiers* toggle and the dock checkbox have no
  automatic test.
