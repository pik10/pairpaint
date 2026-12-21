// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Gniewek and PairPaint contributors

#include "MainWindow.h"

#include "Blending.h"
#include "Canvas.h"
#include "ColorWidgets.h"
#include "Dialogs.h"
#include "Document.h"
#include "FileIO.h"
#include "Filters.h"
#include "Icons.h"
#include "LayersPanel.h"
#include "ToolSettings.h"

#include <QAbstractSpinBox>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSignalBlocker>
#include <QTextEdit>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QToolBar>
#include <QToolButton>
#include <QUndoGroup>
#include <QUndoView>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <memory>

namespace {

constexpr int kMaxRecent = 10;

QList<int> optionsForTool(int id)
{
    using T = Tool;
    // Same order as MainWindow::Option.
    enum { Size, Hardness, Opacity, Tolerance, Contiguous, SampleMerged, Fill, Antialias, Radial, Font, Pressure, Range,
           Sponge, CropRatio, Smoothing, Sampling, Protect, ReplaceMode, Pupil, Darken };
    switch (id) {
    case T::Brush:
    case T::Eraser: return {Size, Hardness, Opacity, Smoothing, Pressure};
    case T::ColorReplacement: return {Size, Hardness, ReplaceMode, Sampling, Tolerance, Contiguous, Smoothing, Pressure};
    case T::RedEye: return {Pupil, Darken};
    case T::BackgroundEraser: return {Size, Hardness, Sampling, Tolerance, Contiguous, Protect, Smoothing, Pressure};
    case T::CloneStamp:
    case T::Healing: return {Size, Hardness, Opacity, Smoothing, SampleMerged, Pressure};
    case T::Smudge:
    case T::Blur:
    case T::Sharpen: return {Size, Hardness, Opacity, Smoothing, Pressure};
    case T::SpotHealing: return {Size, Hardness, Smoothing, Pressure};
    case T::Remove: return {Size, Smoothing, Pressure};
    case T::Sponge: return {Size, Hardness, Sponge, Opacity, Smoothing, Pressure};
    case T::Crop: return {CropRatio};
    case T::PolyLasso: return {Antialias};
    case T::Dodge:
    case T::Burn: return {Size, Hardness, Range, Opacity, Smoothing, Pressure};
    case T::Fill: return {Tolerance, Contiguous, SampleMerged, Opacity};
    case T::MagicWand: return {Tolerance, Contiguous, SampleMerged};
    case T::QuickSelect: return {Size, SampleMerged};
    case T::Gradient: return {Opacity, Radial};
    case T::LineShape: return {Size, Opacity, Antialias};
    case T::RectShape:
    case T::EllipseShape: return {Size, Opacity, Fill, Antialias};
    case T::Text: return {Font, Antialias};
    case T::EllipseSelect:
    case T::Lasso: return {Antialias};
    default: return {};
    }
}

// The licenses of the libraries shipped with a release download, which the release workflow puts
// next to the program (Windows), in share/doc (Linux AppImage) or in Resources (macOS app).
QString thirdPartyNoticesPath()
{
    const QDir dir(QCoreApplication::applicationDirPath());
    for (const char *path : {"THIRD-PARTY-NOTICES.txt", "../share/doc/pairpaint/THIRD-PARTY-NOTICES.txt",
                             "../Resources/THIRD-PARTY-NOTICES.txt"}) {
        if (QFileInfo::exists(dir.filePath(QLatin1String(path))))
            return dir.filePath(QLatin1String(path));
    }
    return {};
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowIcon(appIcon());
    setAcceptDrops(true);
    setDockNestingEnabled(true);

    m_settings = new ToolSettings(this);
    m_tools = new ToolManager(m_settings, this);
    m_undoGroup = new QUndoGroup(this);

    m_tabs = new QTabWidget;
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    setCentralWidget(m_tabs);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onCurrentTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);

    createDocks();
    createMenus();
    createToolBox();
    createOptionsBar();
    createStatusBar();

    connect(m_tools, &ToolManager::toolChanged, this, &MainWindow::onToolChanged);
    // Text being typed takes the foreground color; editing existing text shows its style.
    connect(m_settings, &ToolSettings::colorsChanged, this, [this] { m_tools->current()->settingsChanged(); });
    connect(m_settings, &ToolSettings::textStyleChanged, this, [this] {
        const QSignalBlocker b1(m_fontBox), b2(m_fontSize), b3(m_bold), b4(m_italic), b5(m_antialiasBox);
        const QFont &f = m_settings->font;
        m_fontBox->setCurrentFont(f);
        m_fontSize->setValue(f.pixelSize() > 0 ? f.pixelSize() : 48);
        m_bold->setChecked(f.bold());
        m_italic->setChecked(f.italic());
        m_antialiasBox->setChecked(m_settings->antialias);
    });
    onToolChanged(m_tools->currentId());

    m_autosave = new Autosave(this);
    m_autosave->setBusyCheck([this] {
        for (int i = 0; i < m_tabs->count(); ++i)
            if (auto *c = qobject_cast<Canvas *>(m_tabs->widget(i)); c && c->isToolPressed())
                return true;
        return false;
    });

    QSettings s;
    if (!restoreGeometry(s.value("window/geometry").toByteArray())) {
        const QRect avail = screen()->availableGeometry();
        resize(avail.size() * 0.85);
    }
    restoreState(s.value("window/state").toByteArray());
    onCurrentTabChanged();
}

Canvas *MainWindow::canvas() const { return qobject_cast<Canvas *>(m_tabs->currentWidget()); }

Document *MainWindow::doc() const
{
    Canvas *c = canvas();
    return c ? c->document() : nullptr;
}

bool MainWindow::hasPixels(Document *d)
{
    if (d->canEditPixels())
        return true;
    statusBar()->showMessage(tr("A group is selected. Select a layer inside it, or add a mask to the group."), 4000);
    return false;
}

void MainWindow::withDoc(const std::function<void(Document *)> &fn)
{
    if (Document *d = doc()) {
        m_tools->current()->cancel();
        fn(d);
    }
}

QAction *MainWindow::addAction(QMenu *menu, const QString &text, const QKeySequence &key,
                               const std::function<void()> &fn, bool needsDocument)
{
    QAction *a = menu->addAction(text);
    if (!key.isEmpty())
        a->setShortcut(key);
    connect(a, &QAction::triggered, this, [fn] { fn(); });
    if (needsDocument)
        m_docActions << a;
    return a;
}

// ---------------------------------------------------------------------------
// UI construction

void MainWindow::createDocks()
{
    auto *colorDock = new QDockWidget(tr("Swatches"), this);
    colorDock->setObjectName("swatchesDock");
    auto *colorHolder = new QWidget;
    auto *colorLayout = new QVBoxLayout(colorHolder);
    colorLayout->setContentsMargins(6, 6, 6, 6);
    colorLayout->addWidget(new SwatchPalette(m_settings));
    colorDock->setWidget(colorHolder);
    addDockWidget(Qt::RightDockWidgetArea, colorDock);

    auto *layersDock = new QDockWidget(tr("Layers"), this);
    layersDock->setObjectName("layersDock");
    m_layers = new LayersPanel;
    connect(m_layers, &LayersPanel::newAdjustmentRequested, this, &MainWindow::newAdjustmentLayer);
    connect(m_layers, &LayersPanel::editAdjustmentRequested, this, &MainWindow::editLayer);
    connect(m_layers, &LayersPanel::editTextRequested, this, &MainWindow::editLayer);
    connect(m_layers, &LayersPanel::layerStyleRequested, this, &MainWindow::layerStyle);
    layersDock->setWidget(m_layers);
    addDockWidget(Qt::RightDockWidgetArea, layersDock);

    auto *historyDock = new QDockWidget(tr("History"), this);
    historyDock->setObjectName("historyDock");
    auto *history = new QUndoView(m_undoGroup);
    history->setEmptyLabel(tr("<Open>"));
    historyDock->setWidget(history);
    addDockWidget(Qt::RightDockWidgetArea, historyDock);

    resizeDocks({colorDock, layersDock, historyDock}, {110, 420, 200}, Qt::Vertical);
    resizeDocks({layersDock}, {280}, Qt::Horizontal);

    m_viewMenu = new QMenu(tr("&Panels"), this);
    m_viewMenu->addAction(layersDock->toggleViewAction());
    m_viewMenu->addAction(historyDock->toggleViewAction());
    m_viewMenu->addAction(colorDock->toggleViewAction());
    m_docks = {layersDock, historyDock, colorDock};
    m_viewMenu->addSeparator();
    addAction(m_viewMenu, tr("Show/Hide &All Panels"), QKeySequence(Qt::Key_Tab), [this] { togglePanels(); });
}

// Tab hides every open panel to give the canvas the whole window; Tab again brings back the
// ones it hid (or all of them, if they were closed one by one).
void MainWindow::togglePanels()
{
    // While typing in a field (a layer name, a tool option), Tab moves to the next field as usual.
    QWidget *focus = QApplication::focusWidget();
    if (qobject_cast<QLineEdit *>(focus) || qobject_cast<QAbstractSpinBox *>(focus)
        || qobject_cast<QPlainTextEdit *>(focus) || qobject_cast<QTextEdit *>(focus)) {
        focusNextChild();
        return;
    }
    QList<QDockWidget *> open;
    for (QDockWidget *d : std::as_const(m_docks))
        if (!d->isHidden())
            open << d;
    if (!open.isEmpty()) {
        m_panelsHiddenByTab = open;
        for (QDockWidget *d : std::as_const(open))
            d->hide();
        return;
    }
    for (QDockWidget *d : m_panelsHiddenByTab.isEmpty() ? m_docks : m_panelsHiddenByTab)
        d->show();
    m_panelsHiddenByTab.clear();
}

void MainWindow::createMenus()
{
    // File
    QMenu *file = menuBar()->addMenu(tr("&File"));
    addAction(file, tr("&New…"), QKeySequence::New, [this] { newImage(); }, false);
    addAction(file, tr("&Open…"), QKeySequence::Open, [this] { openDialog(); }, false);
    m_recentMenu = file->addMenu(tr("Open &Recent"));
    connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu);
    file->addSeparator();
    addAction(file, tr("&Save"), QKeySequence::Save, [this] { saveDocument(m_tabs->currentIndex(), false); });
    addAction(file, tr("Save &As…"), QKeySequence("Ctrl+Shift+S"), [this] { saveDocument(m_tabs->currentIndex(), true); });
    addAction(file, tr("&Export As…"), QKeySequence("Ctrl+Shift+E"), [this] { exportDocument(); });
    file->addSeparator();
    addAction(file, tr("&Close"), QKeySequence("Ctrl+W"), [this] { closeTab(m_tabs->currentIndex()); });
    addAction(file, tr("&Quit"), QKeySequence("Ctrl+Q"), [this] { close(); }, false);

    // Edit
    QMenu *edit = menuBar()->addMenu(tr("&Edit"));
    // Own undo/redo actions so an in-progress tool interaction (e.g. a free
    // transform) is finished before the history changes.
    m_undoAction = edit->addAction(tr("&Undo"));
    m_undoAction->setShortcut(QKeySequence::Undo);
    connect(m_undoAction, &QAction::triggered, this, [this] {
        m_tools->current()->cancel();
        m_undoGroup->undo();
    });
    m_redoAction = edit->addAction(tr("&Redo"));
    m_redoAction->setShortcuts({QKeySequence("Ctrl+Shift+Z"), QKeySequence("Ctrl+Y")});
    connect(m_redoAction, &QAction::triggered, this, [this] {
        m_tools->current()->cancel();
        m_undoGroup->redo();
    });
    auto updateUndo = [this] {
        m_undoAction->setEnabled(m_undoGroup->canUndo());
        m_redoAction->setEnabled(m_undoGroup->canRedo());
        const QString u = m_undoGroup->undoText(), r = m_undoGroup->redoText();
        m_undoAction->setText(u.isEmpty() ? tr("&Undo") : tr("&Undo %1").arg(u));
        m_redoAction->setText(r.isEmpty() ? tr("&Redo") : tr("&Redo %1").arg(r));
    };
    connect(m_undoGroup, &QUndoGroup::canUndoChanged, this, updateUndo);
    connect(m_undoGroup, &QUndoGroup::canRedoChanged, this, updateUndo);
    connect(m_undoGroup, &QUndoGroup::undoTextChanged, this, updateUndo);
    connect(m_undoGroup, &QUndoGroup::redoTextChanged, this, updateUndo);
    connect(m_undoGroup, &QUndoGroup::activeStackChanged, this, updateUndo);
    updateUndo();
    edit->addSeparator();
    addAction(edit, tr("Cu&t"), QKeySequence::Cut, [this] { cut(); });
    addAction(edit, tr("&Copy"), QKeySequence::Copy, [this] { copy(false); });
    addAction(edit, tr("Copy &Merged"), QKeySequence("Ctrl+Shift+C"), [this] { copy(true); });
    addAction(edit, tr("&Paste"), QKeySequence::Paste, [this] { paste(); }, false);
    addAction(edit, tr("Paste as New &Image"), QKeySequence("Ctrl+Alt+V"), [this] { pasteAsNew(); }, false);
    edit->addSeparator();
    addAction(edit, tr("C&lear"), QKeySequence::Delete, [this] { withDoc([this](Document *d) { if (hasPixels(d)) d->clearSelected(); }); });
    addAction(edit, tr("&Fill with Foreground"), QKeySequence("Alt+Backspace"),
              [this] { withDoc([this](Document *d) { if (hasPixels(d)) d->fillSelected(m_settings->foreground()); }); });
    addAction(edit, tr("Fill with &Background"), QKeySequence("Ctrl+Backspace"),
              [this] { withDoc([this](Document *d) { if (hasPixels(d)) d->fillSelected(m_settings->background()); }); });
    addAction(edit, tr("Content-&Aware Fill"), QKeySequence("Shift+Backspace"), [this] {
        withDoc([this](Document *d) {
            if (!hasPixels(d))
                return;
            if (!d->hasSelection()) {
                statusBar()->showMessage(tr("Select the area to fill first, a little larger than the object to remove."), 5000);
                return;
            }
            QApplication::setOverrideCursor(Qt::WaitCursor);
            d->fillSelectedFromSurroundings();
            QApplication::restoreOverrideCursor();
        });
    });
    edit->addSeparator();
    addAction(edit, tr("Free &Transform") + QStringLiteral("\tCtrl+T"), {}, [this] {
        m_tools->setCurrent(Tool::Transform);
        if (canvas())
            canvas()->activateTool();
    });

    // Image
    QMenu *image = menuBar()->addMenu(tr("&Image"));
    QMenu *adjust = image->addMenu(tr("&Adjustments"));
    const QList<QPair<Adjustment::Type, QKeySequence>> adjustments = {
        {Adjustment::BrightnessContrast, {}}, {Adjustment::Levels, QKeySequence("Ctrl+L")},
        {Adjustment::Curves, QKeySequence("Ctrl+M")},
        {Adjustment::Exposure, {}}, {Adjustment::Vibrance, {}}, {Adjustment::HueSaturation, QKeySequence("Ctrl+U")},
        {Adjustment::ColorBalance, QKeySequence("Ctrl+B")}, {Adjustment::WhiteBalance, {}},
        {Adjustment::Invert, QKeySequence("Ctrl+I")}, {Adjustment::Threshold, {}}, {Adjustment::Posterize, {}},
    };
    for (const auto &entry : adjustments) {
        const Adjustment::Type type = entry.first;  // a named copy, so the lambda below can capture it
        const QKeySequence key = entry.second;
        const QString suffix = type == Adjustment::Invert ? QString() : QStringLiteral("…");
        addAction(adjust, Adjustments::name(type) + suffix, key, [this, type] { runAdjustment(type); });
    }
    addAction(adjust, tr("Shado&ws/Highlights…"), {}, [this] {
        runFilter(tr("Shadows/Highlights"),
                  {{tr("Shadows"), 0, 100, 35, QStringLiteral("%")},
                   {tr("Highlights"), 0, 100, 0, QStringLiteral("%")},
                   {tr("Radius"), 1, 250, 30, tr(" px")}},
                  [](const QImage &img, const QList<int> &v) { return Filters::shadowsHighlights(img, v[0], v[1], v[2]); });
    });
    adjust->addSeparator();
    const QList<std::tuple<QString, QKeySequence, Adjustments::Auto>> autos = {
        {tr("Auto &Tone"), QKeySequence("Ctrl+Shift+L"), Adjustments::Auto::Tone},
        {tr("Auto C&ontrast"), QKeySequence("Ctrl+Alt+Shift+L"), Adjustments::Auto::Contrast},
        {tr("Auto Co&lor"), QKeySequence("Ctrl+Shift+B"), Adjustments::Auto::Color},
    };
    for (const auto &[title, key, mode] : autos) {
        const Adjustments::Auto m = mode;  // named copies for the lambda
        const QString t = QString(title).remove(QLatin1Char('&'));
        addAction(adjust, title, key, [this, t, m] {
            runFilter(t, {}, [m](const QImage &img, const QList<int> &) {
                return Adjustments::apply(img, Adjustment::Levels, Adjustments::autoLevels(img, m));
            });
        });
    }
    adjust->addSeparator();
    addAction(adjust, tr("&Desaturate"), QKeySequence("Ctrl+Shift+U"), [this] {
        runFilter(tr("Desaturate"), {}, [](const QImage &img, const QList<int> &) { return Filters::desaturate(img); });
    });
    image->addSeparator();
    addAction(image, tr("Image &Size…"), QKeySequence("Ctrl+Alt+I"), [this] { imageSize(); });
    addAction(image, tr("&Canvas Size…"), QKeySequence("Ctrl+Alt+C"), [this] { canvasSize(); });
    addAction(image, tr("Crop to Se&lection"), {}, [this] {
        withDoc([](Document *d) {
            if (d->hasSelection())
                d->crop(d->selectionBounds());
        });
    });
    QMenu *rotate = image->addMenu(tr("&Rotate / Flip"));
    addAction(rotate, tr("Rotate 90° &Clockwise"), {}, [this] { withDoc([](Document *d) { d->rotate(90); }); });
    addAction(rotate, tr("Rotate 90° C&ounterclockwise"), {}, [this] { withDoc([](Document *d) { d->rotate(-90); }); });
    addAction(rotate, tr("Rotate &180°"), {}, [this] { withDoc([](Document *d) { d->rotate(180); }); });
    rotate->addSeparator();
    addAction(rotate, tr("Flip &Horizontal"), {}, [this] { withDoc([](Document *d) { d->flip(Qt::Horizontal); }); });
    addAction(rotate, tr("Flip &Vertical"), {}, [this] { withDoc([](Document *d) { d->flip(Qt::Vertical); }); });
    image->addSeparator();
    addAction(image, tr("&Flatten Image"), {}, [this] { withDoc([](Document *d) { d->flatten(); }); });

    // Layer
    QMenu *layer = menuBar()->addMenu(tr("&Layer"));
    addAction(layer, tr("&New Layer"), QKeySequence("Ctrl+Shift+N"), [this] { withDoc([](Document *d) { d->addLayer(); }); });
    addAction(layer, tr("&Duplicate Layer"), QKeySequence("Ctrl+J"), [this] { withDoc([](Document *d) { d->duplicateLayer(); }); });
    addAction(layer, tr("De&lete Layer"), {}, [this] { withDoc([](Document *d) { d->deleteLayer(); }); });
    addAction(layer, tr("New &Group"), {}, [this] { withDoc([](Document *d) { d->newGroup(); }); });
    addAction(layer, tr("&Group Layers"), QKeySequence("Ctrl+G"), [this] { withDoc([](Document *d) { d->groupActiveLayer(); }); });
    addAction(layer, tr("&Ungroup Layers"), QKeySequence("Ctrl+Shift+G"), [this] { withDoc([](Document *d) { d->ungroup(); }); });
    QMenu *adjLayer = layer->addMenu(tr("New &Adjustment Layer"));
    for (int t = Adjustment::BrightnessContrast; t < Adjustment::TypeCount; ++t) {
        const auto type = Adjustment::Type(t);
        addAction(adjLayer, Adjustments::name(type) + QStringLiteral("…"), {}, [this, type] { newAdjustmentLayer(type); });
    }
    addAction(layer, tr("Layer &Content Options…"), {}, [this] { if (doc()) editLayer(doc()->activeIndex()); });
    addAction(layer, tr("Create / Release &Clipping Mask"), QKeySequence("Ctrl+Alt+G"), [this] {
        withDoc([](Document *d) { d->setLayerClipped(d->activeIndex(), !d->activeLayer().clipped); });
    });
    addAction(layer, tr("Layer St&yle…"), {}, [this] { layerStyle(); });
    addAction(layer, tr("Clear Layer Style"), {}, [this] {
        withDoc([](Document *d) { d->setLayerStyle(d->activeIndex(), LayerStyle()); });
    });
    addAction(layer, tr("Rasteri&ze Layer"), {}, [this] {
        withDoc([](Document *d) { d->rasterizeLayer(d->activeIndex()); });
    });
    layer->addSeparator();
    QMenu *matting = layer->addMenu(tr("Matti&ng"));
    addAction(matting, tr("&Decontaminate Colors…"), {}, [this] { decontaminateColors(); });
    QMenu *maskMenu = layer->addMenu(tr("Layer M&ask"));
    addAction(maskMenu, tr("&Reveal All"), {}, [this] { withDoc([](Document *d) { d->addMask(false); }); });
    addAction(maskMenu, tr("Reveal &Selection"), {}, [this] { withDoc([](Document *d) { d->addMask(true); }); });
    maskMenu->addSeparator();
    addAction(maskMenu, tr("&Edit Mask / Layer"), QKeySequence("Ctrl+\\"), [this] {
        withDoc([](Document *d) { d->setEditingMask(!d->editingMask()); });
    });
    addAction(maskMenu, tr("Enable / &Disable"), {}, [this] {
        withDoc([](Document *d) { d->setMaskEnabled(!d->activeLayer().maskEnabled); });
    });
    addAction(maskMenu, tr("&Apply"), {}, [this] { withDoc([](Document *d) { d->applyMask(); }); });
    addAction(maskMenu, tr("De&lete"), {}, [this] { withDoc([](Document *d) { d->deleteMask(); }); });
    layer->addSeparator();
    addAction(layer, tr("&Raise Layer"), QKeySequence("Ctrl+]"), [this] { withDoc([](Document *d) { d->moveLayer(1); }); });
    addAction(layer, tr("L&ower Layer"), QKeySequence("Ctrl+["), [this] { withDoc([](Document *d) { d->moveLayer(-1); }); });
    layer->addSeparator();
    addAction(layer, tr("&Merge Down"), QKeySequence("Ctrl+E"), [this] { withDoc([](Document *d) { d->mergeDown(); }); });
    addAction(layer, tr("&Flatten Image"), {}, [this] { withDoc([](Document *d) { d->flatten(); }); });

    // Select
    QMenu *select = menuBar()->addMenu(tr("&Select"));
    addAction(select, tr("&All"), QKeySequence::SelectAll, [this] { withDoc([](Document *d) { d->selectAll(); }); });
    addAction(select, tr("&Deselect"), QKeySequence("Ctrl+D"), [this] { withDoc([](Document *d) { d->deselect(); }); });
    addAction(select, tr("&Inverse"), QKeySequence("Ctrl+Shift+I"), [this] { withDoc([](Document *d) { d->invertSelection(); }); });
    select->addSeparator();
    addAction(select, tr("&Color Range…"), {}, [this] { colorRange(); });
    addAction(select, tr("&Load Layer Transparency"), {}, [this] {
        withDoc([](Document *d) { d->selectLayerTransparency(); });
    });
    QMenu *modify = select->addMenu(tr("&Modify"));
    // Asks for a pixel amount, then applies `op` to the selection.
    auto modifyAction = [this, modify](const QString &text, const QString &label, int def, const QKeySequence &key,
                                       std::function<void(Document *, double)> op) {
        addAction(modify, text, key, [this, text, label, def, op] {
            withDoc([&](Document *d) {
                if (!d->hasSelection()) {
                    statusBar()->showMessage(tr("Make a selection first."), 3000);
                    return;
                }
                bool ok = false;
                const int v = QInputDialog::getInt(this, QString(text).remove(QLatin1Char('&')).remove(QStringLiteral("…")),
                                                   label, def, 1, 500, 1, &ok);
                if (ok) {
                    QApplication::setOverrideCursor(Qt::WaitCursor);
                    op(d, v);
                    QApplication::restoreOverrideCursor();
                }
            });
        });
    };
    modifyAction(tr("&Feather…"), tr("Feather radius (px):"), 5, QKeySequence("Shift+F6"),
                 [](Document *d, double v) { d->featherSelection(v); });
    modifyAction(tr("&Expand…"), tr("Expand by (px):"), 5, {}, [](Document *d, double v) { d->growSelection(v); });
    modifyAction(tr("&Contract…"), tr("Contract by (px):"), 5, {}, [](Document *d, double v) { d->shrinkSelection(v); });
    modifyAction(tr("&Border…"), tr("Border width (px):"), 10, {}, [](Document *d, double v) { d->borderSelection(v); });
    modifyAction(tr("&Smooth…"), tr("Smooth radius (px):"), 5, {}, [](Document *d, double v) { d->smoothSelection(v); });

    // Filter
    QMenu *filter = menuBar()->addMenu(tr("Fil&ter"));
    addAction(filter, tr("&Gaussian Blur…"), {}, [this] {
        runFilter(tr("Gaussian Blur"), {{tr("Radius"), 1, 250, 4, tr(" px")}},
                  [](const QImage &img, const QList<int> &v) { return Filters::gaussianBlur(img, v[0]); });
    });
    addAction(filter, tr("&Unsharp Mask…"), {}, [this] {
        runFilter(tr("Unsharp Mask"),
                  {{tr("Amount"), 1, 500, 100, QStringLiteral("%")},
                   {tr("Radius"), 1, 100, 2, tr(" px")},
                   {tr("Threshold"), 0, 255, 0, {}}},
                  [](const QImage &img, const QList<int> &v) { return Filters::unsharpMask(img, v[0], v[1], v[2]); });
    });
    addAction(filter, tr("Add &Noise…"), {}, [this] {
        runFilter(tr("Add Noise"), {{tr("Amount"), 1, 100, 15, QStringLiteral("%")}},
                  [](const QImage &img, const QList<int> &v) { return Filters::addNoise(img, v[0]); });
    });
    addAction(filter, tr("&Reduce Noise…"), {}, [this] {
        runFilter(tr("Reduce Noise"),
                  {{tr("Strength"), 0, 100, 40, QStringLiteral("%")},
                   {tr("Color noise"), 0, 100, 50, QStringLiteral("%")}},
                  [](const QImage &img, const QList<int> &v) { return Filters::reduceNoise(img, v[0], v[1]); });
    });
    addAction(filter, tr("&Pixelate…"), {}, [this] {
        runFilter(tr("Pixelate"), {{tr("Cell size"), 2, 200, 10, tr(" px")}},
                  [](const QImage &img, const QList<int> &v) { return Filters::pixelate(img, v[0]); });
    });

    // View
    QMenu *view = menuBar()->addMenu(tr("&View"));
    QAction *zoomIn = addAction(view, tr("Zoom &In"), QKeySequence::ZoomIn, [this] { if (canvas()) canvas()->zoomIn(); });
    zoomIn->setShortcuts({QKeySequence::ZoomIn, QKeySequence("Ctrl+=")});
    addAction(view, tr("Zoom &Out"), QKeySequence::ZoomOut, [this] { if (canvas()) canvas()->zoomOut(); });
    addAction(view, tr("&Fit on Screen"), QKeySequence("Ctrl+0"), [this] { if (canvas()) canvas()->fitToWindow(); });
    addAction(view, tr("&Actual Pixels"), QKeySequence("Ctrl+1"), [this] { if (canvas()) canvas()->actualPixels(); });
    view->addSeparator();
    // Rulers, guides and snapping: remembered between sessions, shared by all documents.
    QSettings settings;
    m_settings->showRulers = settings.value("view/rulers", false).toBool();
    m_settings->showGuides = settings.value("view/guides", true).toBool();
    m_settings->snap = settings.value("view/snap", true).toBool();
    auto toggle = [&](const QString &text, const QKeySequence &key, bool *value, const QString &settingsKey) {
        QAction *a = view->addAction(text);
        a->setShortcut(key);
        a->setCheckable(true);
        a->setChecked(*value);
        connect(a, &QAction::toggled, this, [this, value, settingsKey](bool on) {
            *value = on;
            QSettings().setValue(settingsKey, on);
            for (auto *c : findChildren<Canvas *>())
                c->update();
        });
        return a;
    };
    toggle(tr("&Rulers"), QKeySequence("Ctrl+R"), &m_settings->showRulers, "view/rulers");
    QAction *showGuides = m_showGuidesAction =
        toggle(tr("Show &Guides"), QKeySequence("Ctrl+;"), &m_settings->showGuides, "view/guides");
    toggle(tr("&Snap"), QKeySequence("Ctrl+Shift+;"), &m_settings->snap, "view/snap");
    addAction(view, tr("&New Guide…"), {}, [this, showGuides] {
        Document *d = doc();
        if (!d)
            return;
        QDialog dlg(this);
        dlg.setWindowTitle(tr("New Guide"));
        auto *form = new QFormLayout(&dlg);
        auto *orientation = new QComboBox;
        orientation->addItems({tr("Horizontal"), tr("Vertical")});
        auto *position = new QSpinBox;
        position->setRange(-100000, 100000);
        position->setSuffix(tr(" px"));
        auto center = [&] {
            position->setValue(orientation->currentIndex() == 0 ? d->size().height() / 2 : d->size().width() / 2);
        };
        connect(orientation, &QComboBox::currentIndexChanged, &dlg, center);
        center();
        form->addRow(tr("Orientation:"), orientation);
        form->addRow(tr("Position:"), position);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        form->addRow(buttons);
        if (dlg.exec() != QDialog::Accepted)
            return;
        showGuides->setChecked(true);  // so the new guide can be seen
        d->addGuide({orientation->currentIndex() == 0 ? Qt::Horizontal : Qt::Vertical, qreal(position->value())});
    });
    addAction(view, tr("&Clear Guides"), {}, [this] { withDoc([](Document *d) { d->clearGuides(); }); });
    view->addSeparator();
    QMenu *uiSize = view->addMenu(tr("&Interface Size"));
    auto *sizeGroup = new QActionGroup(this);
    const double current = QSettings().value("ui/scale", 1.0).toDouble();
    for (int percent : {100, 125, 150, 175, 200, 250}) {
        QAction *a = uiSize->addAction(tr("%1%").arg(percent));
        a->setCheckable(true);
        a->setChecked(qAbs(current * 100 - percent) < 1);
        sizeGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, percent] { setInterfaceScale(percent / 100.0); });
    }
    view->addMenu(m_viewMenu);

    // Help
    QMenu *help = menuBar()->addMenu(tr("&Help"));
    addAction(help, tr("&About PairPaint"), {}, [this] {
        QMessageBox box(QMessageBox::NoIcon, tr("About PairPaint"),
                        tr("<h3>PairPaint %1</h3><p>A cross-platform layered image editor built with Qt %2.</p>"
                           "<p>Created through pair programming between a human and an AI.</p>"
                           "<p>Copyright © 2026 PairPaint contributors.<br>"
                           "Free software, licensed under the GNU General Public License v3 or later.</p>"
                           "<p>PairPaint uses Qt and other free software, each under its own license.</p>")
                            .arg(QApplication::applicationVersion(), QString::fromLatin1(qVersion())),
                        QMessageBox::NoButton, this);
        box.setIconPixmap(windowIcon().pixmap(box.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &box)));
        const QString notices = thirdPartyNoticesPath();
        QPushButton *licenses = notices.isEmpty() ? nullptr : box.addButton(tr("&Licenses…"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Ok);
        box.exec();
        if (!licenses || box.clickedButton() != licenses)
            return;
        QFile file(notices);
        if (!file.open(QIODevice::ReadOnly))
            return;
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Third-Party Licenses"));
        auto *layout = new QVBoxLayout(&dlg);
        auto *text = new QPlainTextEdit(QString::fromUtf8(file.readAll()));
        text->setReadOnly(true);
        text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        text->setMinimumSize(text->fontMetrics().horizontalAdvance(QLatin1Char('x')) * 90,
                             text->fontMetrics().lineSpacing() * 30);
        layout->addWidget(text);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        layout->addWidget(buttons);
        dlg.exec();
    }, false);
    addAction(help, tr("About &Qt"), {}, [] { QApplication::aboutQt(); }, false);

    // Window-level shortcuts that are not in a menu.
    auto shortcut = [this](const QKeySequence &key, const std::function<void()> &fn) {
        auto *a = new QAction(this);
        a->setShortcut(key);
        connect(a, &QAction::triggered, this, [fn] { fn(); });
        QMainWindow::addAction(a);
    };
    shortcut(QKeySequence("X"), [this] { m_settings->swapColors(); });
    shortcut(QKeySequence("D"), [this] { m_settings->resetColors(); });
    shortcut(QKeySequence("]"), [this] { m_sizeSpin->setValue(m_sizeSpin->value() + std::max(1, m_sizeSpin->value() / 5)); });
    shortcut(QKeySequence("["), [this] { m_sizeSpin->setValue(m_sizeSpin->value() - std::max(1, m_sizeSpin->value() / 6)); });
}

void MainWindow::createToolBox()
{
    QToolBar *bar = new QToolBar(tr("Tools"), this);
    bar->setObjectName("toolsBar");
    bar->setOrientation(Qt::Vertical);
    bar->setMovable(false);
    addToolBar(Qt::LeftToolBarArea, bar);

    // Two columns of tool buttons, like most image editors.
    auto *box = new QWidget;
    auto *grid = new QGridLayout(box);
    grid->setContentsMargins(2, 2, 2, 2);
    grid->setSpacing(1);
    auto *group = new QActionGroup(this);
    group->setExclusive(true);
    for (int i = 0; i < Tool::Count; ++i) {
        const auto id = Tool::Id(i);
        auto *a = new QAction(toolIcon(id), Tool::name(id), this);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(Tool::shortcut(id)));
        a->setToolTip(Tool::shortcut(id).isEmpty() ? Tool::name(id)
                                                   : QStringLiteral("%1 (%2)").arg(Tool::name(id), Tool::shortcut(id)));
        a->setData(i);
        group->addAction(a);
        QMainWindow::addAction(a);  // keep the shortcut active
        connect(a, &QAction::triggered, this, [this, id] { m_tools->setCurrent(id); });
        m_toolActions << a;

        auto *b = new QToolButton;
        b->setDefaultAction(a);
        b->setIconSize(QSize(22, 22));
        b->setAutoRaise(true);
        grid->addWidget(b, i / 2, i % 2);
    }
    bar->addWidget(box);
    bar->addSeparator();
    bar->addWidget(new ColorSwatch(m_settings));
}

void MainWindow::createOptionsBar()
{
    QToolBar *bar = addToolBar(tr("Tool Options"));
    bar->setObjectName("optionsBar");
    bar->setMovable(false);

    m_toolNameLabel = new QLabel;
    m_toolNameLabel->setContentsMargins(6, 0, 10, 0);
    QFont bold = m_toolNameLabel->font();
    bold.setBold(true);
    m_toolNameLabel->setFont(bold);
    bar->addWidget(m_toolNameLabel);

    auto labelled = [&](const QString &label, QWidget *w) {
        auto *holder = new QWidget;
        auto *l = new QHBoxLayout(holder);
        l->setContentsMargins(6, 0, 6, 0);
        l->setSpacing(4);
        if (!label.isEmpty())
            l->addWidget(new QLabel(label));
        l->addWidget(w);
        return bar->addWidget(holder);
    };
    auto spin = [&](Option opt, const QString &label, int min, int max, int value, const QString &suffix,
                    const std::function<void(int)> &set) {
        auto *s = new QSpinBox;
        s->setRange(min, max);
        s->setValue(value);
        s->setSuffix(suffix);
        s->setKeyboardTracking(false);
        connect(s, &QSpinBox::valueChanged, this, [set](int v) { set(v); });
        m_optionActions[opt] = labelled(label, s);
        return s;
    };
    auto check = [&](Option opt, const QString &label, bool value, const std::function<void(bool)> &set) {
        auto *c = new QCheckBox(label);
        c->setChecked(value);
        connect(c, &QCheckBox::toggled, this, [set](bool v) { set(v); });
        m_optionActions[opt] = labelled(QString(), c);
    };

    ToolSettings *s = m_settings;
    m_sizeSpin = spin(OptSize, tr("Size:"), 1, 2000, s->size, tr(" px"), [this, s](int v) {
        s->size = v;
        if (canvas()) canvas()->update();
    });
    spin(OptHardness, tr("Hardness:"), 0, 100, s->hardness, QStringLiteral("%"), [s](int v) { s->hardness = v; });
    spin(OptOpacity, tr("Opacity:"), 1, 100, s->opacity, QStringLiteral("%"), [s](int v) { s->opacity = v; });
    m_opacityLabel = bar->widgetForAction(m_optionActions[OptOpacity])->findChild<QLabel *>();
    QSpinBox *smoothing = spin(OptSmoothing, tr("Smoothing:"), 0, 100, s->smoothing, QStringLiteral("%"),
                               [s](int v) { s->smoothing = v; });
    smoothing->setToolTip(tr("Steadies brush strokes: the brush follows the pointer on a string, so small "
                             "wobbles don't show. Higher values are smoother but trail further behind."));
    spin(OptTolerance, tr("Tolerance:"), 0, 255, s->tolerance, {}, [s](int v) { s->tolerance = v; });
    check(OptContiguous, tr("Contiguous"), s->contiguous, [s](bool v) { s->contiguous = v; });
    check(OptSampleMerged, tr("Sample all layers"), s->sampleMerged, [s](bool v) { s->sampleMerged = v; });
    check(OptFill, tr("Filled"), s->fillShape, [s](bool v) { s->fillShape = v; });
    check(OptAntialias, tr("Anti-alias"), s->antialias, [this, s](bool v) {
        s->antialias = v;
        m_tools->current()->settingsChanged();
    });
    m_antialiasBox = qobject_cast<QCheckBox *>(bar->widgetForAction(m_optionActions[OptAntialias])->findChild<QCheckBox *>());
    check(OptRadial, tr("Radial"), s->radial, [s](bool v) { s->radial = v; });

    auto *range = new QComboBox;
    range->addItems({tr("Shadows"), tr("Midtones"), tr("Highlights")});
    range->setCurrentIndex(s->toneRange);
    connect(range, &QComboBox::currentIndexChanged, this, [s](int v) { s->toneRange = v; });
    m_optionActions[OptRange] = labelled(tr("Range:"), range);

    auto *sponge = new QComboBox;
    sponge->addItems({tr("Desaturate"), tr("Saturate")});
    connect(sponge, &QComboBox::currentIndexChanged, this, [s](int v) { s->spongeSaturate = v == 1; });
    m_optionActions[OptSponge] = labelled(tr("Mode:"), sponge);

    auto *sampling = new QComboBox;
    sampling->addItems({tr("Continuous"), tr("Once")});
    sampling->setCurrentIndex(s->sampleOnce ? 1 : 0);
    sampling->setToolTip(tr("Continuous: erases the color under the + as it moves. "
                            "Once: erases only the color clicked first."));
    connect(sampling, &QComboBox::currentIndexChanged, this, [s](int v) { s->sampleOnce = v == 1; });
    m_optionActions[OptSampling] = labelled(tr("Sampling:"), sampling);
    check(OptProtect, tr("Protect foreground color"), s->protectForeground, [s](bool v) { s->protectForeground = v; });
    auto *replaceMode = new QComboBox;
    replaceMode->addItems({tr("Color"), tr("Hue"), tr("Saturation"), tr("Luminosity")});
    replaceMode->setCurrentIndex(s->replaceMode);
    replaceMode->setToolTip(tr("Color: takes the hue and saturation of the foreground color. Hue or Saturation: only "
                               "that. Luminosity: takes its brightness, keeping the colors."));
    connect(replaceMode, &QComboBox::currentIndexChanged, this, [s](int v) { s->replaceMode = v; });
    m_optionActions[OptReplaceMode] = labelled(tr("Mode:"), replaceMode);
    QSpinBox *pupil = spin(OptPupil, tr("Pupil size:"), 1, 100, s->pupilSize, QStringLiteral("%"), [s](int v) { s->pupilSize = v; });
    pupil->setToolTip(tr("Higher values also fix orange-red pixels around the pupil."));
    spin(OptDarken, tr("Darken amount:"), 0, 100, s->darkenAmount, QStringLiteral("%"), [s](int v) { s->darkenAmount = v; });
    bar->widgetForAction(m_optionActions[OptProtect])->setToolTip(
        tr("Never erases the foreground color: pick a color of the object with the Eyedropper to keep it safe."));

    auto *ratio = new QComboBox;
    const QList<QPair<QString, double>> ratios = {
        {tr("Free"), 0}, {tr("Original"), -1}, {tr("1:1 (square)"), 1}, {tr("4:5 (portrait)"), 0.8},
        {tr("3:2 (photo)"), 1.5}, {tr("16:9 (widescreen)"), 16.0 / 9}, {tr("9:16 (story)"), 9.0 / 16},
    };
    for (const auto &[label, value] : ratios)
        ratio->addItem(label, value);
    connect(ratio, &QComboBox::currentIndexChanged, this, [this, s, ratio](int i) {
        s->cropRatio = ratio->itemData(i).toDouble();
        m_tools->current()->settingsChanged();
    });
    m_optionActions[OptCropRatio] = labelled(tr("Ratio:"), ratio);

    auto *pressureHolder = new QWidget;
    auto *pl = new QHBoxLayout(pressureHolder);
    pl->setContentsMargins(6, 0, 6, 0);
    pl->addWidget(new QLabel(tr("Pen pressure:")));
    auto *pSize = new QCheckBox(tr("Size"));
    pSize->setChecked(s->pressureSize);
    connect(pSize, &QCheckBox::toggled, this, [s](bool v) { s->pressureSize = v; });
    auto *pOpacity = new QCheckBox(tr("Opacity"));
    pOpacity->setChecked(s->pressureOpacity);
    connect(pOpacity, &QCheckBox::toggled, this, [s](bool v) { s->pressureOpacity = v; });
    pl->addWidget(pSize);
    pl->addWidget(pOpacity);
    m_optionActions[OptPressure] = bar->addWidget(pressureHolder);

    auto *fontHolder = new QWidget;
    auto *fl = new QHBoxLayout(fontHolder);
    fl->setContentsMargins(6, 0, 6, 0);
    auto *fontBox = m_fontBox = new QFontComboBox;
    fontBox->setCurrentFont(s->font);
    auto *fontSize = m_fontSize = new QSpinBox;
    fontSize->setRange(4, 1000);
    fontSize->setValue(s->font.pixelSize());
    fontSize->setSuffix(tr(" px"));
    auto *boldBox = m_bold = new QCheckBox(tr("Bold"));
    auto *italicBox = m_italic = new QCheckBox(tr("Italic"));
    auto updateFont = [=, this] {
        QFont f = fontBox->currentFont();
        f.setPixelSize(fontSize->value());
        f.setBold(boldBox->isChecked());
        f.setItalic(italicBox->isChecked());
        s->font = f;
        m_tools->current()->settingsChanged();  // restyles text being typed
    };
    connect(fontBox, &QFontComboBox::currentFontChanged, this, updateFont);
    connect(fontSize, &QSpinBox::valueChanged, this, updateFont);
    connect(boldBox, &QCheckBox::toggled, this, updateFont);
    connect(italicBox, &QCheckBox::toggled, this, updateFont);
    updateFont();
    fl->addWidget(new QLabel(tr("Font:")));
    fl->addWidget(fontBox);
    fl->addWidget(fontSize);
    fl->addWidget(boldBox);
    fl->addWidget(italicBox);
    m_optionActions[OptFont] = bar->addWidget(fontHolder);

    bar->addSeparator();
    m_hintLabel = new QLabel;
    m_hintLabel->setContentsMargins(8, 0, 8, 0);
    m_hintLabel->setStyleSheet(QStringLiteral("color: palette(placeholder-text);"));
    bar->addWidget(m_hintLabel);
}

void MainWindow::createStatusBar()
{
    m_posLabel = new QLabel;
    m_sizeLabel = new QLabel;
    m_zoomLabel = new QLabel;
    for (QLabel *l : {m_posLabel, m_sizeLabel, m_zoomLabel})
        l->setMinimumWidth(110);
    statusBar()->addPermanentWidget(m_posLabel);
    statusBar()->addPermanentWidget(m_sizeLabel);
    statusBar()->addPermanentWidget(m_zoomLabel);
}

// ---------------------------------------------------------------------------
// Documents

void MainWindow::addDocument(Document *doc)
{
    auto *c = new Canvas(doc, m_tools);
    m_undoGroup->addStack(doc->undoStack());
    m_autosave->track(doc);
    connect(doc, &Document::titleChanged, this, [this, c] { updateTabTitle(c); });
    connect(doc, &Document::sizeChanged, this, &MainWindow::updateStatus);
    connect(c, &Canvas::zoomChanged, this, &MainWindow::updateStatus);
    connect(c, &Canvas::guidesShown, this, [this] { m_showGuidesAction->setChecked(true); });
    connect(c, &Canvas::cursorMoved, this, [this](const QPointF &p) {
        m_posLabel->setText(QStringLiteral("X: %1  Y: %2").arg(qFloor(p.x())).arg(qFloor(p.y())));
    });
    const int idx = m_tabs->addTab(c, doc->displayName());
    m_tabs->setCurrentIndex(idx);
    updateTabTitle(c);
    c->setFocus();
}

void MainWindow::onCurrentTabChanged()
{
    m_tools->current()->cancel();
    Document *d = doc();
    m_undoGroup->setActiveStack(d ? d->undoStack() : nullptr);
    m_layers->setDocument(d);
    for (QAction *a : std::as_const(m_docActions))
        a->setEnabled(d);
    updateWindowTitle();
    updateStatus();
    if (canvas())
        canvas()->activateTool();
}

void MainWindow::updateTabTitle(Canvas *c)
{
    const int idx = m_tabs->indexOf(c);
    if (idx < 0)
        return;
    Document *d = c->document();
    m_tabs->setTabText(idx, d->displayName() + (d->isModified() ? QStringLiteral(" *") : QString()));
    m_tabs->setTabToolTip(idx, d->filePath());
    if (c == canvas())
        updateWindowTitle();
}

void MainWindow::updateWindowTitle()
{
    Document *d = doc();
    if (!d) {
        setWindowModified(false);
        setWindowTitle(QStringLiteral("PairPaint"));
        return;
    }
    setWindowTitle(QStringLiteral("%1[*] — PairPaint").arg(d->displayName()));
    setWindowModified(d->isModified());
}

void MainWindow::updateStatus()
{
    Document *d = doc();
    if (!d) {
        m_posLabel->clear();
        m_sizeLabel->clear();
        m_zoomLabel->clear();
        return;
    }
    m_sizeLabel->setText(tr("%1 × %2 px").arg(d->size().width()).arg(d->size().height()));
    m_zoomLabel->setText(tr("Zoom: %1%").arg(canvas()->zoom() * 100, 0, 'f', canvas()->zoom() < 0.1 ? 1 : 0));
}

void MainWindow::onToolChanged(int id)
{
    for (QAction *a : std::as_const(m_toolActions))
        if (a->data().toInt() == id)
            a->setChecked(true);
    const QList<int> opts = optionsForTool(id);
    for (int i = 0; i < OptCount; ++i)
        if (m_optionActions[i])
            m_optionActions[i]->setVisible(opts.contains(i));
    // The opacity option means "exposure" for Dodge/Burn and "strength" for Smudge.
    m_opacityLabel->setText(id == Tool::Dodge || id == Tool::Burn                       ? tr("Exposure:")
                            : id == Tool::Smudge || id == Tool::Blur || id == Tool::Sharpen ? tr("Strength:")
                            : id == Tool::Sponge                                          ? tr("Flow:")
                                                                                          : tr("Opacity:"));
    m_toolNameLabel->setText(Tool::name(Tool::Id(id)));
    m_hintLabel->setText(Tool::hint(Tool::Id(id)));
    if (canvas())
        canvas()->activateTool();
}

// ---------------------------------------------------------------------------
// File handling

void MainWindow::newImage()
{
    QSize initial(1920, 1080);
    const QImage clip = QApplication::clipboard()->image();
    if (!clip.isNull())
        initial = clip.size();
    NewImageDialog dlg(m_settings->foreground(), m_settings->background(), initial, this);
    if (dlg.exec() == QDialog::Accepted)
        addDocument(new Document(dlg.imageSize(), dlg.background()));
}

void MainWindow::openDialog()
{
    QSettings s;
    const QString dir = s.value("lastDir", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Open"), dir, FileIO::openFilter());
    for (const QString &f : files)
        openFile(f);
}

void MainWindow::openFile(const QString &path)
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *c = qobject_cast<Canvas *>(m_tabs->widget(i));
        if (c && c->document()->filePath() == abs) {
            m_tabs->setCurrentIndex(i);
            return;
        }
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString error;
    QString warning;
    Document *d = FileIO::load(abs, &error, &warning);
    QApplication::restoreOverrideCursor();
    if (!d) {
        QMessageBox::critical(this, tr("Open"), tr("Could not open %1:\n%2").arg(QFileInfo(abs).fileName(), error));
        return;
    }
    d->setFilePath(abs);
    addDocument(d);
    addRecentFile(abs);
    QSettings().setValue("lastDir", QFileInfo(abs).absolutePath());
    if (!warning.isEmpty())
        QMessageBox::information(this, QFileInfo(abs).fileName(), warning);
    if (d->fileBitDepth() > 8 && QSettings().value("noteHighBitDepth", true).toBool()) {
        QMessageBox box(QMessageBox::Information, QFileInfo(abs).fileName(),
                        tr("This image has %1 bits per color channel. PairPaint edits with 8 bits per channel, "
                           "so the finest shades are rounded: fine for most edits, but saving over the original "
                           "would lose them. PairPaint asks before it does; Export or Save As keep the original as it is.")
                            .arg(d->fileBitDepth()),
                        QMessageBox::Ok, this);
        box.setCheckBox(new QCheckBox(tr("Don't show this again")));
        box.exec();
        if (box.checkBox()->isChecked())
            QSettings().setValue("noteHighBitDepth", false);
    }
}

// Saving over a file with more than 8 bits per channel makes it 8-bit: asks first.
bool MainWindow::confirmOverwriteBitDepth(Document *d, const QString &path)
{
    if (d->fileBitDepth() <= 8 || QFileInfo(path) != QFileInfo(d->filePath()))
        return true;
    QMessageBox box(QMessageBox::Warning, tr("Save"),
                    tr("%1 has %2 bits per color channel. Saving over it stores PairPaint's 8 bits per channel, "
                       "and the finest shades of the original are lost.\n\nTo keep the original, cancel and use "
                       "Export or Save As.")
                        .arg(QFileInfo(path).fileName())
                        .arg(d->fileBitDepth()),
                    QMessageBox::Cancel, this);
    QPushButton *overwrite = box.addButton(tr("Save as 8-bit"), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == overwrite;
}

void MainWindow::offerRecovery()
{
    const QList<Autosave::Recovered> copies = m_autosave->findOrphans();
    if (copies.isEmpty()) {
        m_autosave->discardOrphans();  // sessions that ended without unsaved work
        return;
    }
    QStringList lines;
    for (const Autosave::Recovered &r : copies)
        lines << QStringLiteral("• %1 (%2)").arg(r.name, QLocale().toString(r.saved, QLocale::ShortFormat));
    QMessageBox box(QMessageBox::Warning, tr("Recover Unsaved Work"),
                    tr("PairPaint closed unexpectedly. These images had unsaved changes:\n\n%1\n\n"
                       "Recover them? (Changes from the last few minutes before the crash may be missing.)")
                        .arg(lines.join(QLatin1Char('\n'))),
                    QMessageBox::NoButton, this);
    QPushButton *recover = box.addButton(tr("Recover"), QMessageBox::AcceptRole);
    QPushButton *discard = box.addButton(tr("Discard"), QMessageBox::DestructiveRole);
    box.addButton(tr("Decide Later"), QMessageBox::RejectRole);
    box.setDefaultButton(recover);
    box.exec();
    if (box.clickedButton() == discard) {
        if (QMessageBox::question(this, tr("Discard Unsaved Work"),
                                  tr("Discard the recovered changes? This can't be undone."))
            == QMessageBox::Yes)
            m_autosave->discardOrphans();
    } else if (box.clickedButton() == recover) {
        const QList<Autosave::Recovered> failed = restoreRecovered(copies);
        // The recovered images now have copies in this session (written right away); the old
        // copies of those go, and only the ones that couldn't be opened are kept.
        m_autosave->saveNow();
        m_autosave->waitForSaves();
        QList<Autosave::Recovered> restored;
        QStringList failedNames;
        for (const Autosave::Recovered &r : copies) {
            const bool ok = std::none_of(failed.begin(), failed.end(),
                                         [&](const Autosave::Recovered &f) { return f.copyPath == r.copyPath; });
            if (ok)
                restored << r;
            else
                failedNames << r.name;
        }
        m_autosave->discardRecovered(restored);
        if (!failed.isEmpty())
            QMessageBox::warning(this, tr("Recover Unsaved Work"),
                                 tr("These couldn't be recovered:\n%1\n\nThe copies are kept in %2.")
                                     .arg(failedNames.join(QLatin1Char('\n')),
                                          QDir::toNativeSeparators(QFileInfo(copies.first().copyPath).absolutePath())));
    }
}

QList<Autosave::Recovered> MainWindow::restoreRecovered(const QList<Autosave::Recovered> &copies)
{
    QList<Autosave::Recovered> failed;
    for (const Autosave::Recovered &r : copies) {
        QString error;
        Document *d = FileIO::load(r.copyPath, &error);
        if (!d) {
            failed << r;
            continue;
        }
        if (!r.originalPath.isEmpty())
            d->setFilePath(r.originalPath);  // Save writes back to the original file
        d->markModified();
        addDocument(d);
    }
    return failed;
}

bool MainWindow::saveDocument(int tab, bool saveAs)
{
    auto *c = qobject_cast<Canvas *>(m_tabs->widget(tab));
    if (!c)
        return false;
    m_tools->current()->cancel();
    Document *d = c->document();
    QString path = d->filePath();
    // A quick edit of a JPEG or PNG (crop, resize, adjust: still one plain layer) saves straight
    // back to it, since the file can hold everything.
    if (!saveAs && FileIO::isFlatImageFile(path) && !hasLayeredContent(d)) {
        if (!confirmOverwriteBitDepth(d, path))
            return false;
        QString error;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = exportTo(d, path, QSettings().value("exportQuality", 92).toInt(), &error);
        QApplication::restoreOverrideCursor();
        if (!ok) {
            QMessageBox::critical(this, tr("Save"), tr("Could not save %1:\n%2").arg(QFileInfo(path).fileName(), error));
            return false;
        }
        d->setFileBitDepth(8);
        statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 3000);
        return true;
    }
    // Otherwise Save keeps everything, so it writes only the layered formats: an image with
    // layers is saved as a project (or PSD), and flat copies are made with Export.
    if (saveAs || !FileIO::isLayeredFormat(path)) {
        QString selectedFilter;
        path = QFileDialog::getSaveFileName(this, tr("Save As"), suggestedSavePath(d), FileIO::saveFilter(),
                                            &selectedFilter);
        if (path.isEmpty())
            return false;
        if (!FileIO::isLayeredFormat(path)) {  // e.g. typed "photo.png": use the chosen layered format
            const QString ext = selectedFilter.contains(QStringLiteral("*.psd")) ? QStringLiteral("psd")
                                                                               : QStringLiteral("pairpaint");
            const QFileInfo fi(path);
            const QString name = FileIO::isFlatImageFile(path) ? fi.completeBaseName() : fi.fileName();
            path = fi.path() + QLatin1Char('/') + name + QLatin1Char('.') + ext;
        }
    }

    if (!confirmOverwriteBitDepth(d, path))
        return false;
    QString error, warning;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = FileIO::save(d, path, &error, &warning);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::critical(this, tr("Save"), tr("Could not save %1:\n%2").arg(QFileInfo(path).fileName(), error));
        return false;
    }
    if (!warning.isEmpty())
        QMessageBox::warning(this, tr("Save"), warning);
    d->setFilePath(path);
    d->setFileBitDepth(8);
    d->undoStack()->setClean();
    addRecentFile(path);
    QSettings().setValue("lastDir", QFileInfo(path).absolutePath());
    statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 3000);
    return true;
}

void MainWindow::exportDocument()
{
    Document *d = doc();
    if (!d)
        return;
    m_tools->current()->cancel();
    const QString suggested = suggestedExportPath(d);
    // Start with the file type of the suggestion selected (e.g. JPEG for a photo opened as JPEG).
    QString selectedFilter;
    const QString suffix = QStringLiteral("*.") + QFileInfo(suggested).suffix().toLower();
    for (const QString &f : FileIO::exportFilter().split(QStringLiteral(";;")))
        if (f.contains(suffix + QLatin1Char(' ')) || f.contains(suffix + QLatin1Char(')')))
            selectedFilter = f;
    QString path = QFileDialog::getSaveFileName(this, tr("Export As"), suggested, FileIO::exportFilter(), &selectedFilter);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".png");
    ExportDialog options(d->size(), FileIO::hasQuality(path), QSettings().value("exportQuality", 92).toInt(), this);
    if (options.exec() != QDialog::Accepted)
        return;
    const int quality = options.quality();
    if (quality > 0)
        QSettings().setValue("exportQuality", quality);
    QString error;
    if (!exportTo(d, path, quality, &error, options.exportSize()))
        QMessageBox::critical(this, tr("Export"), tr("Could not export:\n%1").arg(error));
    else
        statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()), 3000);
}

bool MainWindow::hasLayeredContent(const Document *d)
{
    bool layered = d->layerCount() > 1;
    for (int i = 0; i < d->layerCount(); ++i)
        layered |= !d->layer(i).mask.isNull() || d->layer(i).isAdjustment() || d->layer(i).isText();
    return layered;
}

QString MainWindow::suggestedSavePath(const Document *d) const
{
    const QString base = d->filePath().isEmpty()
        ? QDir(QSettings().value("lastDir", QDir::homePath()).toString()).filePath(d->displayName())
        : d->filePath();
    if (FileIO::isLayeredFormat(base))
        return base;
    const QFileInfo fi(base);  // e.g. photo.jpg or photo.heic becomes photo.pairpaint
    return fi.path() + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral(".pairpaint");
}

QString MainWindow::suggestedExportPath(const Document *d) const
{
    if (FileIO::isFlatImageFile(d->filePath()))
        return d->filePath();  // back to the image it came from (the dialog asks before replacing it)
    const QString base = d->filePath().isEmpty()
        ? QDir(QSettings().value("lastDir", QDir::homePath()).toString()).filePath(d->displayName())
        : d->filePath();
    const QFileInfo fi(base);  // e.g. photo.pairpaint or photo.heic becomes photo.png
    return fi.path() + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral(".png");
}

bool MainWindow::exportTo(Document *d, const QString &path, int quality, QString *error, QSize size)
{
    if (!FileIO::exportImage(d, path, error, quality, size))
        return false;
    const bool fullSize = !size.isValid() || size == d->size();
    // A scaled copy over the file it came from doesn't hold the full image: still unsaved.
    if (fullSize && !d->filePath().isEmpty() && QFileInfo(path) == QFileInfo(d->filePath()) && !hasLayeredContent(d))
        d->undoStack()->setClean();  // the file it came from now has the changes: nothing is unsaved
    return true;
}

bool MainWindow::maybeSave(int tab)
{
    auto *c = qobject_cast<Canvas *>(m_tabs->widget(tab));
    if (!c || !c->document()->isModified())
        return true;
    m_tabs->setCurrentIndex(tab);
    const auto answer = QMessageBox::warning(
        this, tr("Unsaved Changes"),
        tr("Save changes to \"%1\" before closing?").arg(c->document()->displayName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return saveDocument(tab, false);
    return answer == QMessageBox::Discard;
}

bool MainWindow::closeTab(int tab)
{
    if (tab < 0 || !maybeSave(tab))
        return false;
    m_tools->current()->cancel();
    QWidget *w = m_tabs->widget(tab);
    m_tabs->removeTab(tab);
    w->deleteLater();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    while (m_tabs->count() > 0) {
        if (!closeTab(m_tabs->count() - 1)) {
            e->ignore();
            return;
        }
    }
    QSettings s;
    s.setValue("window/geometry", saveGeometry());
    s.setValue("window/state", saveState());
    e->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls() || e->mimeData()->hasImage())
        e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    const QMimeData *mime = e->mimeData();
    if (mime->hasUrls()) {
        for (const QUrl &url : mime->urls())
            if (url.isLocalFile())
                openFile(url.toLocalFile());
    } else if (mime->hasImage()) {
        addDocument(new Document(qvariant_cast<QImage>(mime->imageData())));
    }
    e->acceptProposedAction();
}

void MainWindow::setInterfaceScale(double scale)
{
    QSettings().setValue("ui/scale", scale);
    const auto answer = QMessageBox::question(
        this, tr("Interface Size"),
        tr("The new interface size takes effect after restarting PairPaint.\n\nRestart now?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer != QMessageBox::Yes)
        return;
    // Close normally (offers to save open documents), then start a fresh instance
    // that reopens the saved files.
    QStringList files;
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto *c = qobject_cast<Canvas *>(m_tabs->widget(i)); c && !c->document()->filePath().isEmpty())
            files << c->document()->filePath();
    if (!close())
        return;
    QProcess::startDetached(QApplication::applicationFilePath(), files);
}

void MainWindow::addRecentFile(const QString &path)
{
    QSettings s;
    QStringList files = s.value("recentFiles").toStringList();
    files.removeAll(path);
    files.prepend(path);
    while (files.size() > kMaxRecent)
        files.removeLast();
    s.setValue("recentFiles", files);
}

void MainWindow::rebuildRecentMenu()
{
    m_recentMenu->clear();
    const QStringList files = QSettings().value("recentFiles").toStringList();
    for (const QString &f : files) {
        QAction *a = m_recentMenu->addAction(QFileInfo(f).fileName());
        a->setToolTip(f);
        connect(a, &QAction::triggered, this, [this, f] { openFile(f); });
    }
    if (files.isEmpty()) {
        m_recentMenu->addAction(tr("(none)"))->setEnabled(false);
    } else {
        m_recentMenu->addSeparator();
        connect(m_recentMenu->addAction(tr("Clear List")), &QAction::triggered, this,
                [] { QSettings().remove("recentFiles"); });
    }
}

// ---------------------------------------------------------------------------
// Edit / image commands

void MainWindow::copy(bool merged)
{
    if (Document *d = doc())
        QApplication::clipboard()->setImage(d->copySelected(merged));
}

void MainWindow::cut()
{
    withDoc([this](Document *d) {
        if (!hasPixels(d))
            return;
        copy(false);
        d->clearSelected();
    });
}

void MainWindow::paste()
{
    const QImage img = QApplication::clipboard()->image();
    if (img.isNull()) {
        statusBar()->showMessage(tr("The clipboard does not contain an image."), 3000);
        return;
    }
    if (Document *d = doc()) {
        m_tools->current()->cancel();
        d->pasteImage(img);
        m_tools->setCurrent(Tool::Move);
    } else {
        addDocument(new Document(img));
    }
}

void MainWindow::pasteAsNew()
{
    const QImage img = QApplication::clipboard()->image();
    if (img.isNull()) {
        statusBar()->showMessage(tr("The clipboard does not contain an image."), 3000);
        return;
    }
    addDocument(new Document(img));
}

void MainWindow::imageSize()
{
    withDoc([this](Document *d) {
        SizeDialog dlg(tr("Image Size"), d->size(), false, this);
        if (dlg.exec() == QDialog::Accepted) {
            QApplication::setOverrideCursor(Qt::WaitCursor);
            d->resizeImage(dlg.newSize());
            QApplication::restoreOverrideCursor();
        }
    });
}

void MainWindow::canvasSize()
{
    withDoc([this](Document *d) {
        SizeDialog dlg(tr("Canvas Size"), d->size(), true, this);
        if (dlg.exec() == QDialog::Accepted)
            d->resizeCanvas(dlg.newSize(), dlg.offset());
    });
}

void MainWindow::layerStyle()
{
    withDoc([this](Document *d) {
        if (d->activeLayer().isAdjustment() || d->activeLayer().isGroup()) {
            statusBar()->showMessage(tr("Layer styles can only be added to pixel and text layers."), 3000);
            return;
        }
        LayerStyleDialog dlg(d, d->activeIndex(), this);
        dlg.exec();
    });
}

void MainWindow::colorRange()
{
    withDoc([&](Document *d) {
        // Selects pixels close to the foreground color, previewing the selection live.
        struct State {
            DocState before;
            QImage original;
            QImage sample;
        };
        auto st = std::make_shared<State>();
        st->before = d->state();
        st->original = d->selection();
        st->sample = d->flattened();
        const QColor color = m_settings->foreground();
        PreviewTarget target;
        target.preview = [d, st, color](const QList<int> &v) {
            d->setSelection(Filters::colorRangeMask(st->sample, color, v.value(0)));
        };
        target.commit = [d, st] { d->commit(tr("Color Range"), st->before); };
        target.cancel = [d, st] { d->setSelection(st->original); };
        FilterDialog dlg(tr("Color Range (foreground color %1)").arg(color.name()),
                         new SliderEditor({{tr("Fuzziness"), 0, 255, 40, {}}}), target, this);
        dlg.exec();
    });
}

void MainWindow::decontaminateColors()
{
    withDoc([&](Document *d) {
        const Layer &l = d->activeLayer();
        if (l.kind != LayerKind::Normal || l.isAdjustment()) {
            statusBar()->showMessage(tr("Decontaminate Colors works on a layer with pixels, not a group or "
                                        "adjustment layer."), 4000);
            return;
        }
        const QImage coverage = Filters::layerCoverage(l.image, l.maskEnabled ? l.mask : QImage());
        if (!Filters::hasSoftEdges(coverage)) {
            QMessageBox::information(this, tr("Decontaminate Colors"),
                                     tr("This layer has no soft edges to clean up.\n\nCut the object out first: "
                                        "add a layer mask (Layer > Layer Mask > Reveal Selection) or erase "
                                        "its background."));
            return;
        }
        // It recolors the layer's pixels, guided by the mask; mask editing comes back afterwards.
        const bool editingMask = d->editingMask();
        d->setEditingMask(false);
        // The slider only sets how much of the full result shows, so that is worked out once.
        auto full = std::make_shared<QImage>();
        runFilter(tr("Decontaminate Colors"), {{tr("Amount"), 1, 100, 100, QStringLiteral("%")}},
                  [coverage, full](const QImage &img, const QList<int> &v) {
                      if (full->isNull())
                          *full = Filters::decontaminate(img, coverage, 100);
                      QImage out = img;
                      Blend::mix(out, *full, v[0] / 100.0, QImage(), img.rect());
                      return out;
                  });
        d->setEditingMask(editingMask);
    });
}

void MainWindow::runFilter(const QString &title, const QList<FilterParam> &params, const FilterFunc &fn)
{
    withDoc([&](Document *d) {
        if (!hasPixels(d))
            return;
        if (params.isEmpty()) {
            QApplication::setOverrideCursor(Qt::WaitCursor);
            d->applyToActive(title, [&](const QImage &img) { return fn(img, {}); });
            QApplication::restoreOverrideCursor();
            return;
        }
        FilterDialog dlg(title, new SliderEditor(params), filterTarget(d, title, fn), this);
        dlg.exec();
    });
}

ParamEditor *MainWindow::adjustmentEditor(Adjustment::Type type, const QList<int> &values, const QImage &histogramSource)
{
    if (type == Adjustment::Curves)
        return new CurvesEditor(values, Filters::histogram(histogramSource));
    return new SliderEditor(Adjustments::params(type), values);
}

void MainWindow::runAdjustment(Adjustment::Type type)
{
    withDoc([&](Document *d) {
        const QString title = Adjustments::name(type);
        const FilterFunc fn = [type](const QImage &img, const QList<int> &v) { return Adjustments::apply(img, type, v); };
        if (type == Adjustment::Invert) {
            runFilter(title, {}, fn);
            return;
        }
        if (!hasPixels(d))
            return;
        d->prepareForPixelEdit();
        FilterDialog dlg(title, adjustmentEditor(type, Adjustments::defaults(type), d->targetImage()),
                         filterTarget(d, title, fn), this);
        dlg.exec();
    });
}

void MainWindow::newAdjustmentLayer(Adjustment::Type type)
{
    withDoc([&](Document *d) {
        Adjustment adj;
        adj.type = type;
        adj.params = Adjustments::defaults(type);
        if (type == Adjustment::Invert) {
            d->addAdjustmentLayer(adj);
            return;
        }
        const DocState before = d->state();
        const QImage below = d->flattened();
        d->addAdjustmentLayer(adj, false);
        const QString title = tr("New %1 Layer").arg(Adjustments::name(type));
        FilterDialog dlg(title, adjustmentEditor(type, adj.params, below),
                         adjustmentLayerTarget(d, d->activeIndex(), title, &before), this);
        dlg.exec();
    });
}

void MainWindow::editLayer(int index)
{
    withDoc([&](Document *d) {
        if (index < 0 || index >= d->layerCount())
            return;
        const Layer &l = d->layer(index);
        if (l.isText()) {
            TextDialog::editLayer(d, index, this);
        } else if (l.isAdjustment() && l.adjustment.type != Adjustment::Invert) {
            const Adjustment::Type type = l.adjustment.type;
            const QString title = tr("Edit %1").arg(Adjustments::name(type));
            FilterDialog dlg(title, adjustmentEditor(type, Adjustments::mainParams(type, l.adjustment.params), d->flattened()),
                             adjustmentLayerTarget(d, index, title, nullptr), this);
            dlg.exec();
        } else {
            statusBar()->showMessage(tr("Only text and adjustment layers have content options."), 3000);
        }
    });
}
