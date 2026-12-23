#pragma once

#include <QAction>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QEvent>
#include <QFile>
#include <QIODevice>
#include <QIcon>
#include <QLabel>
#include <QList>
#include <QMainWindow>
#include <QMap>
#include <QMutex>
#include <QObject>
#include <QPoint>
#include <QShortcut>
#include <QSignalMapper>
#include <QSoundEffect>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <ctime>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/Context.h"
#include "core/SourceFile.h"
#include "glview/Camera.h"
#include "glview/Renderer.h"
#include "io/export_line_drawing.h"
#ifdef STATIC_QT_SVG_PLUGIN
#include <QtPlugin>
Q_IMPORT_PLUGIN(QSvgPlugin)
#endif

class BuiltinContext;
class GeometryWorker;
class CSGNode;
class CSGProducts;
class FontListDialog;
class LibraryInfoDialog;
class Preferences;
class ProgressWidget;
class ThrownTogetherRenderer;
class AIDock;
class CameraViewDock;
class DrawingViewDock;
namespace ViewScope { struct Block; }

#include "RenderStatistic.h"
#include "core/Tree.h"
#include "geometry/Geometry.h"
#include "gui/Editor.h"
#include "gui/Measurement.h"
#include "gui/RubberBandManager.h"
#include "gui/TabManager.h"
#include "gui/UIUtils.h"
#include "gui/input/InputDriverEvent.h"
#include "gui/qt-obsolete.h"  // IWYU pragma: keep
#include "gui/qtgettext.h"    // IWYU pragma: keep
#include "io/export.h"
#include "io/export_enums.h"
#include "ui_MainWindow.h"
#include "utils/printutils.h"
#include "utils/scope_guard.hpp"

class UXTest;
class MainWindow : public QMainWindow, public Ui::MainWindow, public InputEventHandler
{
  Q_OBJECT

  friend UXTest;

public:
  Preferences *prefs;

  QTimer *consoleUpdater;

  bool isPreview;

  QTimer *autoReloadTimer;
  QTimer *waitAfterReloadTimer;
  RenderStatistic renderStatistic;

  std::shared_ptr<SourceFile> rootFile;            // Result of parsing
  std::shared_ptr<SourceFile> parsedFile;          // Last parse for include list
  std::shared_ptr<AbstractNode> absoluteRootNode;  // Result of tree evaluation
  std::shared_ptr<AbstractNode> rootNode;          // Root if the root modifier (!) is used
#ifdef ENABLE_PYTHON
  bool python_active;
  std::string trusted_edit_document_name;
  std::string untrusted_edit_document_name;
  bool trust_python_file(const std::string& file, const std::string& content);
#endif
  Tree tree;
  EditorInterface *activeEditor = nullptr;
  TabManager *tabManager;
  AIDock *aiDock;
  CameraViewDock *cameraDock;
  DrawingViewDock *drawingDock;

  // Fáze 15: switchable model views. `viewSwitcher` is a combo on the editor
  // toolbar (hidden when the model has no view()); `activeViewPath` is the
  // selected view path fed into $view on every compile (empty = root).
  class QComboBox *viewSwitcher = nullptr;
  std::vector<std::string> activeViewPath;

  std::shared_ptr<const Geometry> rootGeom;
  std::shared_ptr<Renderer> geomRenderer;
#ifdef ENABLE_OPENCSG
  std::shared_ptr<Renderer> previewRenderer;
#endif
  std::shared_ptr<Renderer> thrownTogetherRenderer;

  QString lastCompiledDoc;

  std::vector<QAction *> fileActionRecentFiles;
  QShortcut *shortcutNextWindow{nullptr};
  QShortcut *shortcutPreviousWindow{nullptr};

  Measurement::Measurement meas;

  int compileErrors = 0;
  int compileWarnings = 0;

  MainWindow(const QStringList& filenames);
  ~MainWindow() override;

private:
  QLabel versionLabel;
  QLabel backend3DLabel;

  RubberBandManager rubberBandManager;

  std::vector<std::pair<Dock *, QString>> docks;

  volatile bool isClosing = false;
  void saveWindowState();
  void consoleOutputRaw(const QString& msg);
  void clearAllSelectionIndicators();
  void setSelectionIndicatorStatus(EditorInterface *editor, int nodeIndex,
                                   EditorSelectionIndicatorStatus status);

  void setupWindow();
  void setupCoreSubsystems();
  void setupStatusBar();
  void setupConsole();
  void setupErrorLog();
  void setupEditor(const QStringList& filenames);
  void setupCustomizer();
  void setupAnimate();
  void setupFontList();
  void setupColorList();
  void setupViewportControl();
  void setupPreferences();
  void setup3DView();
  void setupInput();
  void setupDocks();
  void setupMenusAndActions();
  void restoreWindowState();
  void restoreToolBarVisibility();
  void openRemainingFiles(const QStringList& filenames);
  void setupAIDock();
  void setupCameraDock();
  void setupDrawingDock();
  void setupViewSwitcher();
  void refreshViewSwitcher();
  void onViewSwitcherChanged(int index);

public:
  // Headless CLI drawing export (Fáze 16B): resolve the selected views (from
  // --model-view / --all-model-views), and for each set it active, run a
  // (synchronous) preview compile so the Drawing dock rebuilds, and write the
  // sheet to `prefix`[_view]`ext` (`dpi` = raster resolution for .png). Reuses the exact GUI pipeline. Returns true if
  // every requested view produced a file.
  // With defaultModelViews, the set is the view()s marked drawings_export = true
  // (Fáze 17); when none is marked, nothing is exported (a warning, not a failure).
  bool exportDrawingHeadless(const std::vector<std::string>& modelViews, bool allModelViews,
                             bool defaultModelViews, const QString& prefix, const QString& ext,
                             double dpi);

private:
  // Resolve the view() blocks of the current source (main file) to line ranges,
  // for scoping annotations to the active view (Fáze 15D/E).
  std::vector<ViewScope::Block> resolveViewBlocks(const QString& source) const;
  // Insert a new annotation line (// @dim / // @label) inside the active view's
  // block (before its closing brace), or at end of file when the active view is
  // the root or has no brace body.
  void insertAnnotationLine(const QString& annLine);
  // Re-render offscreen snapshots from the model's camera() markers into the
  // camera dock (only when it is visible). Called after each preview.
  void refreshCameras();
  void refreshDrawingViews();
  void onDrawingAnchorClicked(const QString& projKey, const QString& name);
  // "diameter"/"radius" if the anchor ref resolves to a dimref carrying d=/r=.
  QString radialKindOfAnchor(const QString& ref) const;
  void onDimensionOffsetChanged(int viewIndex, int id, double offsetPx, bool finished);
  void onDimensionAngleChanged(int viewIndex, int id, double angleDeg, bool finished);
  void onLabelOffsetChanged(int viewIndex, int id, double alongPx, double perpPx, bool finished);
  void onDimensionDoubleClicked(int id);
  // Label (// @label) interaction: create from a marker click, drag its text, edit.
  void onLabelAnchorClicked(const QString& projKey, const QString& name);
  void onCameraLabelAnchorClicked(int cameraIndex, const QString& cameraName, const QString& name);
  // Give the cameraIndex-th camera() a name= in the source (a // @label targets a
  // camera by name); returns the name, or empty if the call could not be edited.
  QString nameCameraInSource(int cameraIndex);
  void onLabelTextMoved(int viewIndex, int id, double dxMm, double dyMm, bool finished);
  void onLabelDoubleClicked(int id);
  void onMaterializeKvotas();
  // A detail circle was drawn over a standard view: append a // @detail line.
  void onDetailRequested(const QString& projKey, double cx, double cy, double r);
  // A section / detail tile was dragged to free space: write its at=x,y back.
  void onTilePlaced(const QString& placeKey, double x, double y);
  // A persisted sheet setting changed in the dock: write the // @sheet comment from
  // the dock's current state, then reproject.
  void onDrawingSheetSettingsChanged();

  // Interactive dimension creation: the first anchor clicked in the drawing
  // dock, pending the second. Empty = no pending pick.
  QString pendingDimAnchor;
  // Pixels per model unit (mm) in each ortho view, for offset px<->mm mapping.
  double viewPxPerMm[6]{1.0, 1.0, 1.0, 1.0, 1.0, 1.0};

  // Cache of the expensive drawing projections (hidden-line removal over the whole
  // mesh). Editing a // @dim or // @label comment re-runs refreshDrawingViews but
  // does not change the geometry, so without this every dimension drag reprojected
  // every tile — seconds on a large imported mesh. Keyed on the geometry object:
  // `geom` both identifies the entry and keeps that object alive, so a later
  // geometry can never be handed back a stale entry by reusing its address.
  struct DrawingProjCache {
    std::shared_ptr<const Geometry> geom;               // cache key + keep-alive
    bool modifiers{true};                               // cache key: slicer regions marked
    std::shared_ptr<const PolySet> mesh;                // drawn mesh (regions baked in)
    std::map<int, std::vector<LineDrawingSeg2D>> edges;  // standard view index -> edges
    std::map<int, std::vector<LineDrawingFace2D>> faces; // standard view index -> fills
    // Sections are keyed on their own parameters too: moving a section() marker
    // changes the cutting plane without necessarily changing the geometry.
    struct SectionEntry {
      Transform3d world;
      bool flip{false};
      double hatchMm{-1.0};
      bool fills{false};
      SectionDrawing result;
    };
    // deque, not vector: cachedSection() hands out references into this container
    // and later inserts must not invalidate them.
    std::deque<SectionEntry> sections;
    void clear() { edges.clear(); faces.clear(); sections.clear(); }
  };
  DrawingProjCache drawingProjCache;
  // Bumped whenever the drawing mesh changes; handed to the dock so its per-tile
  // geometry pixmap cache is dropped only on a real geometry change, not on a
  // dimension edit (which re-runs refreshDrawingViews with the same mesh).
  int drawingGeomVersion{0};
  // Last fill-colors mode the tile pixmaps were built for. A change bumps the version
  // above, since fills are baked into those pixmaps (default off).
  bool drawingLastFill{false};

protected:
  void closeEvent(QCloseEvent *event) override;
  void changeEvent(QEvent *event) override;

private slots:
  void updateUndockMode(bool undockMode);
  void updateReorderMode(bool reorderMode);
  void setFont(const QString& family, uint size);
  void setColorScheme(const QString& cs);
  void showProgress();
  void openCSGSettingsChanged();
  void consoleOutput(const Message& msgObj);
  void setSelection(int index);
  void updateBackend3DLabel();

  // implements the actions to be done when the selection menu is closing
  // the seclection menu is the one that show up when right click on the geometry in the 3d view.
  void onHoveredObjectInSelectionMenu();

  void measureFinished();
  void errorLogOutput(const Message& log_msg);
  void onNavigationOpenContextMenu();
  void onNavigationCloseContextMenu();
  void onNavigationHoveredContextMenuEntry();
  void onNavigationTriggerContextMenuEntry();
  void setAllMouseViewActions();

  // implement the different actions needed when
  // the tab manager editor is changed.
  void onTabManagerEditorChanged(EditorInterface *);

  // implement the different actions needed when
  // the tab manager editor is about to close one of the tab
  void onTabManagerAboutToCloseEditor(EditorInterface *);

  // implement the different actions needed when an editor
  // has its content replaced (because of load)
  void onTabManagerEditorContentReloaded(EditorInterface *reloadedEditor);

public:
  static void consoleOutput(const Message& msgObj, void *userdata);
  static void errorLogOutput(const Message& log_msg, void *userdata);
  static void noOutputConsole(const Message&, void *) {}   // /dev/null
  static void noOutputErrorLog(const Message&, void *) {}  // /dev/null

  bool fileChangedOnDisk();

  // Parse the document contained in the editor, update the editors's parameters and returns a SourceFile
  // object if parsing suceeded. Nullptr otherwise.
  std::shared_ptr<SourceFile> parseDocument(EditorInterface *editor);

  void parseTopLevelDocument();
  void exceptionCleanup();
  void setLastFocus(QWidget *widget);
  void UnknownExceptionCleanup(std::string msg = "");
  void showFind(bool doFindAndReplace);

private:
  [[nodiscard]] QString getCurrentFileName() const;

  void setRenderVariables(ContextHandle<BuiltinContext>& context);
  void updateCompileResult();
  void compile(bool reload, bool forcedone = false);
  void compileCSG();
  bool checkEditorModified();
  QString dumpCSGTree(const std::shared_ptr<AbstractNode>& root);

  // Opens an independent windows with a text area showing the text given in argument
  // The "type" is used to specify the type of content with the title of the window,
  void showTextInWindow(const QString& type, const QString& textToShow);

  // Change the perspective mode of the 3D view.
  typedef Camera::ProjectionType ProjectionType;
  void setProjectionType(ProjectionType mode);

  void loadViewSettings();
  void loadDesignSettings();
  void prepareCompile(const char *afterCompileSlot, bool procevents, bool preview);
  void saveBackup();
  void writeBackup(QFile *file);
  void show_examples();
  void addKeyboardShortCut(const QList<QAction *>& actions);
  void updateStatusBar(ProgressWidget *progressWidget);
  void activateDock(Dock *);
  Dock *findVisibleDockToActivate(int offset) const;
  Dock *getNextDockFromSender(QObject *sender);
  void addExportActions(QToolBar *toolbar, QAction *action) const;
  QAction *formatIdentifierToAction(const std::string& identifier) const;
  QString getDockBaseName(const QString& title) const;

  LibraryInfoDialog *libraryInfoDialog{nullptr};
  FontListDialog *fontListDialog{nullptr};
  QSignalMapper *exportFormatMapper;

public slots:
  void updateExportActions();
  void updateRecentFiles(const QString& FileSavedOrOpened);
  void updateDockTitles();
  void updateRecentFileActions();
  void handleFileDrop(const QUrl& url);

private slots:
  void on_fileActionOpen_triggered();
  void on_fileActionNewWindow_triggered();
  void on_fileActionOpenWindow_triggered();
  void actionOpenRecent();
  void actionOpenExample();
  void on_fileActionClearRecent_triggered();
  void on_fileActionSave_triggered();
  void on_fileActionSaveAs_triggered();
  void on_fileActionPythonRevoke_triggered();
  void on_fileActionPythonCreateVenv_triggered();
  void on_fileActionPythonSelectVenv_triggered();
  void on_fileActionSaveACopy_triggered();
  void on_fileActionReload_triggered();
  void on_fileShowLibraryFolder_triggered();
  void on_editActionConvertTabsToSpaces_triggered();
  void on_editActionCopy_triggered();

  void instantiateRoot();
  void compileDone(bool didchange);
  void compileEnded();
  void resetCompileMessageCounts();
  void selectPreviewViewMode();

private slots:
  void on_editActionCopyVPT_triggered();
  void on_editActionCopyVPR_triggered();
  void on_editActionCopyVPD_triggered();
  void on_editActionCopyVPF_triggered();
  void on_editActionPreferences_triggered();
  void on_viewActionHideEditorToolBar_toggled(bool checked);
  void on_viewActionHide3DViewToolBar_toggled(bool checked);
  void showLink(const QString&);

  // Handle the Next/Prev dock menu action when the is hovered, currently this activate the rubberband
  void onWindowActionNextPrevHovered();

  // Handle the Next/Prev dock menu action when the is validatee, currently switch to the targetted dock
  // and remove the rubberband
  void onWindowActionNextPrevTriggered();

  // Handle the Next/Prev shortcut, currently switch to the targetted dock
  // and adds the rubberband, the rubbreband is removed on shortcut key release.
  void onWindowShortcutNextPrevActivated();
  void onWindowShortcutExport3DActivated();

  void onEditorDockVisibilityChanged(bool isVisible);
  void onConsoleDockVisibilityChanged(bool isVisible);
  void onErrorLogDockVisibilityChanged(bool isVisible);
  void onAnimateDockVisibilityChanged(bool isVisible);
  void onFontListDockVisibilityChanged(bool isVisible);
  void onColorListDockVisibilityChanged(bool isVisible);
  void onViewportControlDockVisibilityChanged(bool isVisible);
  void onParametersDockVisibilityChanged(bool isVisible);

  void onAIDockVisibilityChanged(bool isVisible);
  void onExperimentalChanged();

  void onColorListColorSelected(const QString&);

  void on_editActionInsertTemplate_triggered();
  void on_editActionFoldAll_triggered();

public slots:
  void hideFind();
  void on_editActionFind_triggered();
  void on_editActionFindAndReplace_triggered();

private slots:
  void actionSelectFind(int);
  void findString(const QString&);
  void on_editActionFindNext_triggered();
  void on_editActionFindPrevious_triggered();
  void on_editActionUseSelectionForFind_triggered();
  void replace();
  void replaceAll();

  // Mac OSX FindBuffer support
  void findBufferChanged();
  void updateFindBuffer(const QString&);
  bool event(QEvent *event) override;

protected:
  bool eventFilter(QObject *obj, QEvent *event) override;

public slots:
  void actionRenderPreview();
  void on_designActionPreview_triggered();
private slots:
  void csgRender();
  void csgReloadRender();
  void on_designAction3DPrint_triggered();
  void sendToExternalTool(class ExternalToolInterface& externalToolService);
  void on_designActionRender_triggered();
  void actionRenderDone(const std::shared_ptr<const Geometry>&);
  void cgalRender();
  void handleMeasurementClicked(QAction *clickedAction);
  void on_designCheckValidity_triggered();
  void on_designActionDisplayAST_triggered();
  void on_designActionDisplayCSGTree_triggered();
  void on_designActionDisplayCSGProducts_triggered();
  bool canExport(unsigned int dim);
  void actionExport(unsigned int dim, ExportInfo& exportInfo);
  void actionExportFileFormat(int fmt);
  void on_editActionCopyViewport_triggered();
  void on_designActionFlushCaches_triggered();

public:
  void viewModeActionsUncheck();
  void setCurrentOutput();
  void clearCurrentOutput();
  void hideCurrentOutput();
  auto scopedSetCurrentOutput()
  {
    setCurrentOutput();
    return sg::make_scope_guard([this] { clearCurrentOutput(); });
  }
  bool isEmpty();

  void onAxisChanged(InputEventAxisChanged *event) override;
  void onButtonChanged(InputEventButtonChanged *event) override;

  void onTranslateEvent(InputEventTranslate *event) override;
  void onRotateEvent(InputEventRotate *event) override;
  void onRotate2Event(InputEventRotate2 *event) override;
  void onActionEvent(InputEventAction *event) override;
  void onZoomEvent(InputEventZoom *event) override;

  QList<double> getTranslation() const;
  QList<double> getRotation() const;
  std::unordered_map<FileFormat, QAction *> exportMap;

public slots:
  void actionReloadRenderPreview();
  void on_designActionReloadAndPreview_triggered();
  void on_toolButtonCompileResultClose_clicked();
  void processEvents();
  void jumpToLine(int, int);
  void openFileFromPath(const QString&, int);

  void viewModeRender();
#ifdef ENABLE_OPENCSG
  void viewModePreview();
  void on_viewActionPreview_triggered();
#endif
  void viewModeThrownTogether();
  void on_viewActionThrownTogether_triggered();
  void updateViewModeAfterGLInit();
  void on_viewActionShowEdges_toggled(bool checked);
  void on_viewActionShowSlicerModifiers_toggled(bool checked);
  void on_viewActionShowAxes_toggled(bool checked);
  void on_viewActionShowScaleProportional_toggled(bool checked);
  void on_viewActionShowCrosshairs_toggled(bool checked);
  void on_viewActionTop_triggered();
  void on_viewActionBottom_triggered();
  void on_viewActionLeft_triggered();
  void on_viewActionRight_triggered();
  void on_viewActionFront_triggered();
  void on_viewActionBack_triggered();
  void on_viewActionDiagonal_triggered();
  void on_viewActionCenter_triggered();
  void on_viewActionPerspective_toggled(bool checked);
  void on_viewActionOrthogonal_toggled(bool checked);
  void viewTogglePerspective();
  void on_viewActionResetView_triggered();
  void on_viewActionViewAll_triggered();
  void editorContentChanged();
  void leftClick(QPoint coordinate);
  void rightClick(QPoint coordinate);
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dropEvent(QDropEvent *event) override;
  void on_helpActionAbout_triggered();
  void on_helpActionHomepage_triggered();
  void on_helpActionManual_triggered();
  void on_helpActionOfflineManual_triggered();
  void on_helpActionCheatSheet_triggered();
  void on_helpActionOfflineCheatSheet_triggered();
  void on_helpActionLibraryInfo_triggered();
  void checkAutoReload();
  void waitAfterReload();
  void on_designActionAutoReload_toggled(bool);

private:
  bool network_progress_func(const double permille);
  static void report_func(const std::shared_ptr<const AbstractNode>&, void *vp, int mark);
  static bool undockMode;
  static bool reorderMode;
  static const int tabStopWidth;
  static QElapsedTimer *progressThrottle;
  QWidget *lastFocus;  // keep track of active copyable widget (Editor|Console) for global menu action
                       // Edit->Copy

  std::shared_ptr<CSGNode> csgRoot;         // Result of the CSGTreeEvaluator
  std::shared_ptr<CSGNode> normalizedRoot;  // Normalized CSG tree
  std::shared_ptr<CSGProducts> rootProduct;
  std::shared_ptr<CSGProducts> highlightsProducts;
  std::shared_ptr<CSGProducts> backgroundProducts;
  std::vector<std::shared_ptr<CSGProducts>> slicerRegionProducts;
  int currentlySelectedObject{-1};

  char const *afterCompileSlot;
  bool procevents{false};
  ProgressWidget *progresswidget{nullptr};
  GeometryWorker *geometryWorker;
  QMutex consolemutex;
  EditorInterface *renderedEditor;  // stores pointer to editor which has been most recently rendered
  time_t includesMTime{0};          // latest include mod time
  time_t depsMTime{0};              // latest dependency mod time
  std::unordered_map<QString, QString> exportPaths;  // for each file type, where it was exported to last
  // look up the last export path and generate one if not found
  QString exportPath(const QString& suffix, const QString& basename = "");
  // The editor whose content the last render (F6), and so rootGeom, came from
  EditorInterface *rootGeomEditor = nullptr;
  int lastParserErrorPos{-1};  // last highlighted error position
  int tabCount = 0;
  ExportPdfPaperSize sizeString2Enum(const QString& current);
  ExportPdfPaperOrientation orientationsString2Enum(const QString& current);

  QMenu *navigationMenu{nullptr};
  QSoundEffect *renderCompleteSoundEffect;

  void resetMeasurementsState(bool enable, const QString& tooltipMessage);
  QActionGroup *measurementGroup;
  QAction *activeMeasurement = nullptr;

  QActionGroup *viewActionProjectionGroup;
  QActionGroup *previewModeGroup;

signals:
  void highlightError(int);
  void unhighlightLastError();

#ifdef ENABLE_GUI_TESTS
public:
  std::shared_ptr<AbstractNode> instantiateRootFromSource(SourceFile *file);
signals:
  // This is a new signal introduced while drafting the testing framework, while in experimental mode
  // we protected it using the #ifdef/endif so it should not be considered as part of the MainWindow API.
  void compilationDone(SourceFile *);
#endif  //
};

class GuiLocker
{
public:
  GuiLocker() { GuiLocker::lock(); }
  ~GuiLocker() { GuiLocker::unlock(); }
  static bool isLocked() { return guiLocked > 0; }
  static void lock() { guiLocked++; }
  static void unlock() { guiLocked--; }

private:
  static unsigned int guiLocked;
};
