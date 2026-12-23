# CLAUDE.md — guide to the OpenSCAD code for the fork's extensions

Where the infrastructure lives that the fork's features build on (see `ROADMAP.md`), mainly
**(1) in-model cameras** and **(2) technical drawings with dimensions**. Paths are relative to
the repo root.

**Editing a model with the fork** (not the fork itself): `doc/modeling-with-claude.md`, CLI wrapper
`scripts/openscad-headless.sh`.

## Versions

- The stable version the author normally uses is about **2021.01**.
- Development happens on `master`, ~2976 commits ahead (tag `openscad-2026.01.01-TEST2`).
  **Build new features on `master`** — it has the infrastructure 2021.01 lacks (colors in
  preview/export, measuring tool, object selection → jump to source, `$vpf`).

## Parser, AST and comments

- Main grammar: `src/core/lexer.l`, `src/core/parser.y`. **Comments are dropped during lexing**
  (`lexer.l:243-257`) and never reach the AST.
- The Customizer therefore **re-reads the source text** and mines comment metadata separately:
  `CommentParser::collectParameters(fulltext, root_file)`
  (`src/core/customizer/CommentParser.cc:292`). Called after parse: GUI
  `src/gui/MainWindow.cc:1845`, CLI `src/openscad.cc:916`.
  - Mini-grammar for the content of one comment: `comment_lexer.l`, `comment_parser.y`
    (prefix `comment_`).
  - Annotations bind to assignments **by line number** (`assignment->location().firstLine()`).
- `Annotation` (`src/core/customizer/Annotation.h`) = name + `Expression`, no location of its own
  (the owning `Assignment` has it).
- **The Customizer NEVER writes back to `.scad`** — values go to a JSON sidecar
  (`ParameterSet.cc`) and only temporarily into the in-memory AST
  (`ParameterObject.cc:596` `apply()` → `assignment->setExpr(...)`). Writing metadata back to the
  source would be new code (can be anchored via `location().firstLine()`).

### AST / nodes — key classes
- `Location` — `src/core/AST.h:12-49` (first/last line/col + `path`).
- `ASTNode` (holds `Location loc`) — `src/core/AST.h:51-65`.
- `Assignment` — `src/core/Assignment.h` (`getExpr/setExpr`, annotations).
- `ModuleInstantiation : ASTNode` — `src/core/ModuleInstantiation.h` (holds `arguments`, `scope`,
  `modname`, `location()`).
- `AbstractNode` — `src/core/node.h:31`. Each node holds `const ModuleInstantiation *modinst`
  (`node.h:58`) and a unique `int idx` (`node.h:66`, `index()`) assigned in the constructor
  (`node.cc:44`). → `node->modinst->location()` = source location.
- `TransformNode` (`src/core/TransformNode.h`) holds the 4×4 `matrix` computed at instantiation —
  **key for deriving world positions of marker nodes** (cameras, dimension anchors) by walking
  the tree.
- Helpers: `AbstractNode::getNodeByID(idx, path)` (`node.cc:53`), `getCodeLocation(...)`
  (`node.cc:71`), `findNodesWithSameMod(...)` (`node.cc:117`).

### Registering a builtin module (template for `camera()`)
- `Builtins::init(...)` and `register_builtin_*()` in `src/core/Builtins.cc:21-113`.
- Closest template: `register_builtin_color()` + `ColorNode` (`src/core/ColorNode.{h,cc}`).
- **Unknown module = only a warning** (`Context.cc:127` "Ignoring unknown module"), rendering
  continues. **A user module overrides a builtin** (`ScopeContext.cc:55` tries
  `scope->lookup<UserModule*>` before the builtin) — so do NOT put an empty `module camera(){}`
  in a model, it would override the builtin.

## Camera and rendering

- `Camera` — `src/glview/Camera.h`. Holds `object_trans`, `object_rot` (Euler), `fov` (vertical,
  degrees; **focal length is converted by hand**), `pixel_width/height`, `projection`
  (ORTHOGONAL/PERSPECTIVE), `viewer_distance`. `setup(params)`: 7 numbers = gimbal, 6 = vector
  (eye+center). A model natively controls **one** camera via `$vpt/$vpr/$vpd/$vpf`
  (`Camera::updateView`, `Camera.cc:112`).
- GL matrices: `GLView::setupCamera()` (`src/glview/GLView.cc:190-226`,
  `local_gluPerspective(cam.fov, aspect, ...)`). Scene drawing: `GLView::paintGL()` (`GLView.cc:228+`).
- Renderers: `Renderer` (`src/glview/Renderer.*`), `VBORenderer`, **`OpenCSGRenderer`** (default
  preview, `src/glview/preview/`), `ThrownTogetherRenderer`, `PolySetRenderer`/`CGALRenderer`
  (F6/export).
- **Colors from `color()` are shown in preview** straight from CSG nodes
  (`OpenCSGRenderer.cc:240-265`; the color lives on `CSGLeaf::color`, `CSGNode.h:99`). STL loses
  color (`export_stl.cc` has none); OFF/3MF keep it. → **A preview camera image captures those
  colors** = the answer to "Blender cannot read colors from STL".
- **Offscreen rendering to PNG already exists**: `OffscreenView` (`src/glview/OffscreenView.*`,
  FBO + GL context) and `export_png.cc` (`export_png(...)`,
  `prepare_preview(tree, options, camera)` builds the OpenCSG/ThrownTogether renderer). Main
  point of reuse for camera rendering.
- CLI `--camera` is parsed in `get_camera(vm)` (`src/openscad.cc:353-421`); `camera.setup(...)`
  sets `locked=true`.

## GUI (Qt)

- `MainWindow` — `src/gui/MainWindow.{h,cc}` (+ `MainWindow.ui`, `setupUi` in `setupWindow()`).
  Actions/menus are in `.ui`, connected by name (`on_<action>_triggered()`) or in
  `setupMenusAndActions()` (`MainWindow.cc:6232`).
- **Docks**: base class `Dock : QDockWidget` (`src/gui/Dock.{h,cc}`). Registered in `setupDocks()`
  (`MainWindow.cc:6173`, list `docks`). **Best template for a new dock = `AIDock`**
  (`src/gui/ai/AIDock.*`, `setupAIDock()` `MainWindow.cc:3836`): subclass `Dock`, `new` +
  `addDockWidget()`, add to `docks`, `visibilityChanged` slot.
- **Editor**: `EditorInterface` (`src/gui/Editor.h`), impl `ScintillaEditor` (QScintilla). Insert
  text at line/column: `activeEditor->setCursorPosition(line, col)` (0-based) + `insert(text)`, or
  `insertOrReplaceText(...)`. `MainWindow::jumpToLine(line,col)` (`MainWindow.cc:3562`).
- **Preview (F5)**: `on_designActionPreview_triggered()` → `actionRenderPreview()` → `csgRender()`
  (`MainWindow.cc:1942-1994`). **Render (F6)**: `on_designActionRender_triggered()` →
  `cgalRender()` (async `CGALWorker`, `MainWindow.cc:2060-2093`).

## Object selection, source mapping, measuring (basis for dimensions)

- **Picking an object → source line ALREADY WORKS** (right button): GPU color picking encodes
  `AbstractNode::idx` into RGB.
  - `MouseSelector` (`src/gui/MouseSelector.{h,cc}`, shaders `MouseSelector.vert/.frag`),
    `select(renderer,x,y)` returns idx.
  - `QGLView::pickObject(QPoint)` (`QGLView.cc:662`).
  - `MainWindow::rightClick` (`MainWindow.cc:2208`) → `rootNode->getNodeByID(index, path)` → menu
    with `modinst->location()`.
  - `MainWindow::setSelection(index)` (`MainWindow.cc:2367`) puts the cursor at
    `location.firstLine()/firstColumn()`.
  - The index propagates into geometry: `CSGLeaf::index == AbstractNode::idx`
    (`CSGTreeEvaluator.cc:295`); the leaf also has the color and bbox.
- **Measuring (selecting 3D points/edges)**: `SelectedObject` (`src/core/Selection.h`,
  `SELECTION_POINT`/`SELECTION_LINE`, `p1/p2`), `QGLView::selectPoint`/`findObject`,
  `MainWindow::leftClick` (`MainWindow.cc:2172`), `Measurement` (`src/gui/Measurement.*`).
  **Needs an F6 render** (mesh). Basis for clicking dimension endpoints.
- **Per-object bounding box**: `CSGLeaf::bbox` (world space, `CSGNode.cc:145`),
  `CSGProduct(s)::getBoundingBox` (`CSGNode.cc:267-305`), `PolySet::getBoundingBox`
  (`PolySet.cc:82`). `BoundingBox` = `Eigen::AlignedBox<double,3>` (`linalg.h:30`).

## Implementation notes
- A new invisible "marker" node (camera, dimension anchor) must be handled in
  `GeometryEvaluator`/`CSGTreeEvaluator` so that it returns empty geometry (like an empty group) —
  it must not break preview/render/export/measuring.
- World position of a marker = walk the `rootNode` tree accumulating `TransformNode::matrix`.
- The fork's GUI code needs **Qt6** (it does not compile with Qt5).

## Testing

Everything runs through **CTest** from the build directory. Docs: `doc/testing.md`. Run:
`ctest -j8`, `ctest -R <regex>`, configs `Default`/`Heavy`/`Examples`/`Bugs`/`All`. Render/GUI
tests need a display → headless `xvfb-run ctest`. Logs `build/Testing/Temporary` (+ `index.html`),
actual outputs `build/tests/output/*`, golden (expected) `tests/regression/*`.

⚠️ With a build directory outside the repo the binary does not find `shaders/`, `color-schemes/`
and test data (`ViewEdges.frag` errors, failing colorscheme/view-edges/GUI tests) — build in
`<repo>/build*`.

**Three layers:**
1. **Regression / cmdline** (`tests/CMakeLists.txt`, function `add_cmdline_test` in
   `tests/cmake/TestFunctions.cmake:393`; driver `tests/test_cmdline_tool.py`). Runs openscad on a
   `.scad` and compares the output:
   - `dump` → CSG tree `.csg`, `astdump` → `.ast`, `echo` → `.echo` (text diff), `export-*` →
     the exact exported file.
   - `render-*` / `preview-*` → PNG via image comparison (`tests/image_compare.py`, venv with
     numpy/Pillow; fallback ImageMagick/`diffpng`).
   - Inputs `tests/data/scad/**` (files in `3D/features/` are auto-globbed into the
     dump/echo/render/preview groups).
2. **Unit tests — Catch2 v3.** `*_test.cc` files **co-located with the source**, globbed under
   `src/{utils,core,geometry,io,libsvg,gui}` (`CMakeLists.txt:1644-1656`) → linked
   into `OpenSCADUnitTests`, auto-discovered (`catch_discover_tests`). Direct run:
   `./OpenSCADUnitTests "*phrase*"` or `-# #test_name`. Examples: `src/utils/vector_math_test.cc`,
   `src/gui/Measurement_test.cc`.
3. **GUI tests — Qt Test.** `src/guitests/` (`TestMainWindow`, `TestTabManager`,
   `TestModuleCache`), run by `OpenSCAD --run-all-gui-tests` (`src/openscad.cc`), build option
   `-DENABLE_GUI_TESTS=ON`. New one: add `TestXxx.{h,cc}`, register in `CMakeLists.txt:1608-1627`
   and in `runAllTest()`.

**lib3mf v1 vs. v2.** Debian has only lib3mf 1.8 → `build/` compiles
`export_3mf_v1.cc`/`import_3mf_v1.cc`. The AppImage uses lib3mf 2.4.1 (v2 exporter). For local v2
testing, build lib3mf 2.4.1 from source into `~/.local/opt/lib3mf-2.4.1` (GCC 14 needs
`-DCMAKE_CXX_FLAGS="-include algorithm"`) and use a second build directory `build-lib3mf2/`
(configure: `PKG_CONFIG_PATH=$P/lib/pkgconfig cmake -B build-lib3mf2 -GNinja …
-DCMAKE_PREFIX_PATH=$P -DCMAKE_BUILD_RPATH=$P/lib`). 3MF tests against v2:
`cd build-lib3mf2 && ctest -R '3mf|slicer'`. Golden files are shared (`post_process_3mf`
normalizes v1/v2 differences).

**Adding a test** (`doc/testing.md:95`): `.scad` into `tests/data/`, register in
`tests/CMakeLists.txt`, `TEST_GENERATE=1 ctest -R <test>` generates the golden file → **verify by
hand** → `ctest -R <test>` must pass.

**Precedents for cameras** (patterns to copy):
- `dump`/`echo` with `--camera`: `test-view-variables.scad`, `tests/CMakeLists.txt:1214-1221`.
- image tests: `openscad-cam*` over `camera-tests.scad`, `tests/CMakeLists.txt:1255-1279`.

## Building on Windows (MSYS2 UCRT64) + portable .zip

Reference: `.github/workflows/windows.yml` — **MSYS2 UCRT64** environment (MinGW-w64 +
`ucrtbase.dll`), Ninja generator, Qt6. The MSVC/vcpkg route (`doc/win-build.md`) builds **only the
headless CLI**, the GUI is unfinished there → unusable for this branch.

### One-time setup

1. MSYS2 from https://www.msys2.org into **`C:\msys64`** (short path without spaces).
2. Start menu **"MSYS2 UCRT64"**, then `pacman -Syu` repeatedly until it says "nothing to do" (the
   first pass updates `msys2-runtime` and closes the window).
3. `git submodule update --init --recursive` (manifold, Clipper2, OpenCSG, mimalloc,
   sanitizers-cmake — the build fails without them).
4. `./scripts/msys2-install-dependencies.sh qt6` — outside GitHub Actions the script installs the
   whole set itself via `pacboy` (~240 packages, ~3 GB). Optionally `pacboy -S ccache:p`
   (`USE_CCACHE` is ON by default).

### Build

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DEXPERIMENTAL=ON -DSNAPSHOT=ON -DUSE_QT6=ON
cmake --build build -j<N>
```
Produces `build/openscad.exe`, `build/OpenSCADUnitTests.exe` and `build/winconsole/openscad.com`.

### Portable .zip for other Windows machines

```sh
scripts/win-make-portable.sh          # -> build/deploy/openscad-cam-<version>-win64.zip
```
The script runs `cmake --install` (on WIN32 everything goes into `.`, see `CMakeLists.txt:1753`),
adds Qt plugins via `windeployqt6`, and collects the remaining DLLs from `/ucrt64/bin` recursively
with `objdump` until a fixed point.

**Two easily forgotten things without which the package is broken:**
- **`fonts/fonts.conf`.** `FontCache.cc:144` sets `FONTCONFIG_PATH` only when `fonts/fonts.conf`
  sits next to the binary. It is not in the repo → fontconfig would use the compiled-in path
  `/ucrt64/etc/fonts`, missing on other PCs, and `text()` would stop working. Solved by copying
  `/ucrt64/etc/fonts/` into `fonts/` (as the official mingw package does,
  `scripts/release-common.sh:280`).
- **`openscad.com`.** `openscad.exe` is a GUI binary (`WIN32_EXECUTABLE`, `CMakeLists.txt:399`), it
  detaches from the console and CLI output disappears. In cmd.exe / PowerShell call
  `openscad.com`, otherwise `--export-drawing` / `--export-cameras` seem to do nothing.

### Tests

⚠️ **On Windows, `install` is required before `ctest`:**
```sh
cmake --install build --prefix build
ctest --test-dir build -R '^(dump|astdump|echo|export)' -j2
```
`tests/CMakeLists.txt:62` looks for the binary as `${CMAKE_BINARY_DIR}/openscad.com`, and only the
install rule from `winconsole/CMakeLists.txt` (`DESTINATION "."`) puts it there. Without the
install step **100 % of tests** fail with "openscad.com not found". That is why `windows.yml` calls
`cmake --install . --prefix=.` before `ctest`.

Image tests (`render-*`, `preview-*`, `throwntogether-*`, `openscad-cam*`) need working OpenGL;
they fail in a VM without a GPU and **that is not a build defect**. The `dump` / `astdump` / `echo`
/ `export` groups (403 tests) give a signal without GL.

**Known Windows failures (as of 2026-08-10, 400/403 + unit tests 28/28):**
- `export-stl*_bend-export` (3 tests) — the golden `.stl` was generated on Linux, Windows differs
  in one vertex by **1 ULP** (`7.03755181085572` vs `7.037551810855721`, relative 1.3e-16). A
  glibc vs. mingw libm difference, not a `bend()` bug. The text diff is exact, so it cannot be
  "allowed by tolerance" — either live with the known failure or keep per-platform golden files.

⚠️ **Unit tests must not hardcode paths.** `registerApplicationPath()` calls
`lookupResourcesPath()` → `fs::canonical`, which throws on a nonexistent path. Pass
`std::filesystem::current_path()`, not an absolute path from a developer machine (see
`LineDrawing_test.cc`).
