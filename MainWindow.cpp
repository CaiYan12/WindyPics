/**
 * WindyPics - MainWindow.cpp
 * 主窗口实现 —— 应用程序核心粘合层
 */

#include "MainWindow.h"
#include "ThemeManager.h"
#include "LogManager.h"
#include "Utils/ImageUtils.h"

#include <QApplication>
#include <QMenuBar>
#include <QMenu>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QInputDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QLabel>
#include <QSpinBox>
#include <QCheckBox>
#include <QStyle>
#include <QDesktopServices>
#include <QClipboard>
#include <QDebug>
#include <QShortcut>
#include <QProgressBar>
#include <QTimer>
#include <QPixmapCache>

// ═════════════════════════════════════════════════════════
//  构造与析构
// ═════════════════════════════════════════════════════════

MainWindow::MainWindow(bool debugMode, QWidget *parent)
    : QMainWindow(parent)
    , m_debugMode(debugMode)
{
    LogManager::instance().info("MainWindow", "Creating main window...");

    setupUi();
    setupMenuBar();
    setupToolBars();
    setupShortcuts();
    setupStatusBar();
    connectSignals();

    LogManager::instance().info("MainWindow", "Main window created");

    // 加载用户设置
    loadSettings();

    // 恢复窗口状态
    restoreWindowState();

    // 初始模式：显示占位
    switchToBrowseMode();
    m_centralStack->setCurrentWidget(m_placeholderWidget);

    // 启动时的目录加载由 loadSettings() 统一处理，
    // 避免与 loadSettings 中的回退/恢复逻辑产生双重加载。
}

MainWindow::~MainWindow()
{
    saveWindowState();
}

// ═════════════════════════════════════════════════════════
//  UI 初始化
// ═════════════════════════════════════════════════════════

void MainWindow::setupUi()
{
    // 窗口属性
    setWindowTitle("WindyPics");
    setMinimumSize(900, 600);
    setAcceptDrops(true);

    // ── 中央区域 QStackedWidget ─────────────────────────
    m_centralStack = new QStackedWidget(this);

    // 占位页
    m_placeholderWidget = new QWidget(this);
    auto *placeholderLayout = new QVBoxLayout(m_placeholderWidget);
    auto *logoLabel = new QLabel("WindyPics", this);
    logoLabel->setAlignment(Qt::AlignCenter);
    logoLabel->setStyleSheet("font-size: 36px; font-weight: bold; color: #4FA0E8;");
    auto *hintLabel = new QLabel("选择左侧文件夹开始浏览图片\n或拖放文件夹到此处", this);
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setStyleSheet("font-size: 14px; color: #888;");
    placeholderLayout->addStretch();
    placeholderLayout->addWidget(logoLabel);
    placeholderLayout->addWidget(hintLabel);
    placeholderLayout->addStretch();

    // 浏览模式：缩略图网格
    m_thumbnailGrid = new ThumbnailGrid(this);

    // 查看模式：图片查看器
    m_imageViewer = new ImageViewer(this);

    m_centralStack->addWidget(m_placeholderWidget);   // index 0
    m_centralStack->addWidget(m_thumbnailGrid);         // index 1
    m_centralStack->addWidget(m_imageViewer);            // index 2

    setCentralWidget(m_centralStack);

    // ── 左侧 Dock：文件夹树 ─────────────────────────────
    m_folderTree = new FolderTree(this);
    m_folderDock = new QDockWidget("文件夹", this);
    m_folderDock->setWidget(m_folderTree);
    m_folderDock->setFeatures(QDockWidget::DockWidgetMovable
                              | QDockWidget::DockWidgetClosable);
    m_folderDock->setMinimumWidth(200);
    m_folderDock->setMaximumWidth(450);
    addDockWidget(Qt::LeftDockWidgetArea, m_folderDock);

    // ── 右侧 Dock：EXIF 面板（默认隐藏）──────────────────
    m_exifPanel = new ExifPanel(this);
    m_exifDock = new QDockWidget("EXIF 信息", this);
    m_exifDock->setWidget(m_exifPanel);
    m_exifDock->setFeatures(QDockWidget::DockWidgetMovable
                            | QDockWidget::DockWidgetClosable);
    m_exifDock->setMinimumWidth(220);
    addDockWidget(Qt::RightDockWidgetArea, m_exifDock);
    m_exifDock->hide();  // 默认隐藏

    // ── EXIF 打开按钮（EXIF 隐藏时在窗口右侧，展开后隐藏）───
    m_exifToggleBtn = new QPushButton(this);
    m_exifToggleBtn->setObjectName("exifToggleBtn");
    m_exifToggleBtn->setIcon(ThemeManager::themedIcon("chevron_left"));
    m_exifToggleBtn->setIconSize(QSize(10, 14));
    m_exifToggleBtn->setFixedSize(18, 52);
    m_exifToggleBtn->setCursor(Qt::PointingHandCursor);
    m_exifToggleBtn->setToolTip("显示 EXIF 面板");
    connect(m_exifToggleBtn, &QPushButton::clicked,
            this, &MainWindow::onToggleExifPanel);

    // ── EXIF 关闭按钮（面板右上角 ×）────────────────────
    auto *closeBtn = new QPushButton();
    closeBtn->setObjectName("exifCloseBtn");
    closeBtn->setIcon(ThemeManager::themedIcon("close"));
    closeBtn->setIconSize(QSize(14, 14));
    closeBtn->setFixedSize(24, 24);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setToolTip("关闭 EXIF 面板");
    connect(closeBtn, &QPushButton::clicked, this, [this]() {
        m_exifDock->hide();
    });

    // ── EXIF 面板包装：顶栏 × + ExifPanel ──────────────
    auto *closeBar = new QWidget();
    auto *closeBarLayout = new QHBoxLayout(closeBar);
    closeBarLayout->setContentsMargins(0, 2, 2, 0);
    closeBarLayout->addStretch();
    closeBarLayout->addWidget(closeBtn);

    auto *exifWrapper = new QWidget();
    exifWrapper->setObjectName("exifWrapper");
    auto *exifWrapLayout = new QVBoxLayout(exifWrapper);
    exifWrapLayout->setContentsMargins(0, 0, 0, 0);
    exifWrapLayout->setSpacing(0);
    exifWrapLayout->addWidget(closeBar);
    exifWrapLayout->addWidget(m_exifPanel);
    m_exifDock->setWidget(exifWrapper);

    // Dock 显隐：切换按钮可见性 + 同步菜单勾选
    connect(m_exifDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        m_exifToggleBtn->setVisible(!visible);
        m_exifToggleAction->setChecked(visible);
    });

    // ── 幻灯片管理器 ────────────────────────────────────
    m_slideshow = new SlideshowManager(this);
    connect(m_slideshow, &SlideshowManager::switchToImage,
            this, &MainWindow::onSlideshowSwitch);
    connect(m_slideshow, &SlideshowManager::stateChanged, this, [this](SlideshowManager::State state) {
        bool active = (state != SlideshowManager::State::Stopped);
        m_slideshowToolBar->setVisible(active);
        m_slideshowAction->setChecked(active);
        if (!active) {
            onStatusMessage("幻灯片已停止");
        }
    });

    // ── 底部 Dock：日志面板（仅 debug 模式显示）────────────
    m_logPanel = new LogPanel(this);
    m_logDock = new QDockWidget("日志 (Log)", this);
    m_logDock->setWidget(m_logPanel);
    m_logDock->setFeatures(QDockWidget::DockWidgetMovable
                           | QDockWidget::DockWidgetClosable);
    m_logDock->setMinimumHeight(120);
    addDockWidget(Qt::BottomDockWidgetArea, m_logDock);
    m_logDock->setVisible(m_debugMode);

    // 连接 LogManager 信号到面板
    connect(&LogManager::instance(), &LogManager::entryAdded,
            m_logPanel, &LogPanel::appendEntry);
}

void MainWindow::setupMenuBar()
{
    // ── 文件菜单 ────────────────────────────────────────
    QMenu *fileMenu = menuBar()->addMenu("文件(&F)");

    m_openAction = fileMenu->addAction(
        ThemeManager::themedIcon("folder"), "打开文件夹(&O)...");
    m_openAction->setShortcut(QKeySequence("Ctrl+O"));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::onOpenFolder);

    QAction *parentDirAction = fileMenu->addAction("返回上级目录(&U)");
    parentDirAction->setShortcut(QKeySequence("Ctrl+Up"));
    connect(parentDirAction, &QAction::triggered, this, [this]() {
        QString current = m_thumbnailGrid->currentFolder();
        QDir dir(current);
        if (dir.cdUp()) {
            onFolderSelected(dir.absolutePath());
        }
    });

    fileMenu->addSeparator();

    QAction *settingsAction = fileMenu->addAction("设置(&S)...");
    settingsAction->setShortcut(QKeySequence("Ctrl+,"));
    connect(settingsAction, &QAction::triggered, this, [this]() { openSettingsDialog(); });

    fileMenu->addSeparator();

    QAction *backAction = fileMenu->addAction(
        ThemeManager::themedIcon("back"), "返回浏览(&B)");
    backAction->setShortcut(QKeySequence("Ctrl+B"));
    connect(backAction, &QAction::triggered, this, &MainWindow::onBackToBrowse);

    fileMenu->addSeparator();

    QAction *exitAction = fileMenu->addAction("退出(&X)");
    exitAction->setShortcut(QKeySequence("Alt+F4"));
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    // ── 编辑菜单 ────────────────────────────────────────
    QMenu *editMenu = menuBar()->addMenu("编辑(&E)");

    QAction *selectAllAction = editMenu->addAction("全选(&A)");
    selectAllAction->setShortcut(QKeySequence("Ctrl+A"));
    connect(selectAllAction, &QAction::triggered, m_thumbnailGrid, &ThumbnailGrid::selectAll);

    QAction *invertAction = editMenu->addAction("反选(&I)");
    invertAction->setShortcut(QKeySequence("Ctrl+I"));
    connect(invertAction, &QAction::triggered, m_thumbnailGrid, &ThumbnailGrid::invertSelection);

    editMenu->addSeparator();

    m_deleteAction = editMenu->addAction(
        ThemeManager::themedIcon("delete"), "删除(&D)");
    m_deleteAction->setShortcut(QKeySequence::Delete);
    connect(m_deleteAction, &QAction::triggered, this, &MainWindow::onDeleteSelected);

    QAction *copyAction = editMenu->addAction("复制(&C)...");
    copyAction->setShortcut(QKeySequence("Ctrl+C"));
    connect(copyAction, &QAction::triggered, this, &MainWindow::onCopySelected);

    QAction *moveAction = editMenu->addAction("移动(&M)...");
    moveAction->setShortcut(QKeySequence("Ctrl+Shift+M"));
    connect(moveAction, &QAction::triggered, this, &MainWindow::onMoveSelected);

    QAction *renameAction = editMenu->addAction("重命名(&R)...");
    renameAction->setShortcut(QKeySequence("F2"));
    connect(renameAction, &QAction::triggered, this, &MainWindow::onRenameSelected);

    // ── 视图菜单 ────────────────────────────────────────
    QMenu *viewMenu = menuBar()->addMenu("视图(&V)");

    m_folderToggleAction = viewMenu->addAction("文件夹面板(&T)");
    m_folderToggleAction->setCheckable(true);
    m_folderToggleAction->setChecked(true);
    connect(m_folderToggleAction, &QAction::toggled, this, &MainWindow::onToggleFolderTree);

    m_exifToggleAction = viewMenu->addAction("EXIF 面板(&E)");
    m_exifToggleAction->setCheckable(true);
    m_exifToggleAction->setChecked(false);  // 默认隐藏
    connect(m_exifToggleAction, &QAction::triggered, this, &MainWindow::onToggleExifPanel);

    viewMenu->addSeparator();

    m_themeAction = viewMenu->addAction("切换主题(&H)");
    m_themeAction->setShortcut(QKeySequence("Ctrl+T"));
    connect(m_themeAction, &QAction::triggered, this, &MainWindow::onThemeToggle);

    // ── 幻灯片菜单 ──────────────────────────────────────
    QMenu *slideshowMenu = menuBar()->addMenu("幻灯片(&S)");

    m_slideshowAction = slideshowMenu->addAction("开始播放(&P)");
    m_slideshowAction->setShortcut(QKeySequence("F5"));
    m_slideshowAction->setCheckable(true);
    connect(m_slideshowAction, &QAction::triggered, this, &MainWindow::onSlideshowToggle);

    // ── 帮助菜单 ────────────────────────────────────────
    QMenu *helpMenu = menuBar()->addMenu("帮助(&H)");

    QAction *aboutAction = helpMenu->addAction("关于 WindyPics(&A)...");
    connect(aboutAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(this, "关于 WindyPics",
            "<h2>WindyPics</h2>"
            "<p>版本 1.0.0</p>"
            "<p>一款现代化的相册图片查看器</p>"
            "<p>基于 Qt 6.8.3 | C++17</p>"
            "<p>功能：文件夹浏览、缩略图网格、全屏查看、<br>"
            "幻灯片播放、EXIF 信息、文件管理</p>");
    });
}

void MainWindow::setupToolBars()
{
    // ── 主工具栏 ────────────────────────────────────────
    m_mainToolBar = addToolBar("主工具栏");
    m_mainToolBar->setMovable(false);
    m_mainToolBar->setIconSize(QSize(22, 22));

    // 打开文件夹（始终可见）
    m_mainToolBar->addAction(
        ThemeManager::themedIcon("folder"), "打开文件夹")->setToolTip("打开文件夹 (Ctrl+O)");
    connect(m_mainToolBar->actions().last(), &QAction::triggered,
            this, &MainWindow::onOpenFolder);

    // 返回上级目录（始终可见）
    m_mainToolBar->addAction(
        ThemeManager::themedIcon("parent_dir"), "上级目录")->setToolTip("返回上级目录 (Ctrl+Up)");
    connect(m_mainToolBar->actions().last(), &QAction::triggered, this, [this]() {
        QString current = m_thumbnailGrid->currentFolder();
        QDir dir(current);
        if (dir.cdUp()) {
            onFolderSelected(dir.absolutePath());
        }
    });

    m_mainToolBar->addSeparator();

    // 返回浏览（查看模式专用）
    m_backAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("back"), "返回浏览");
    connect(m_backAction, &QAction::triggered, this, &MainWindow::onBackToBrowse);
    m_viewerOnlyActions.append(m_backAction);
    m_viewerOnlyActions.append(m_mainToolBar->addSeparator());

    // 上一张/下一张（查看模式专用）
    m_prevAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("prev"), "上一张");
    m_viewerOnlyActions.append(m_prevAction);
    m_nextAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("next"), "下一张");
    m_viewerOnlyActions.append(m_nextAction);
    m_viewerOnlyActions.append(m_mainToolBar->addSeparator());

    // 缩放（查看模式专用）
    m_zoomInAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("zoom_in"), "放大");
    m_viewerOnlyActions.append(m_zoomInAction);
    m_zoomOutAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("zoom_out"), "缩小");
    m_viewerOnlyActions.append(m_zoomOutAction);
    m_fitAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("fit"), "适应窗口");
    m_viewerOnlyActions.append(m_fitAction);
    m_origAction = m_mainToolBar->addAction("1:1");
    m_viewerOnlyActions.append(m_origAction);
    m_viewerOnlyActions.append(m_mainToolBar->addSeparator());

    // 旋转（查看模式专用）
    m_rotCwAction = m_mainToolBar->addAction(ThemeManager::themedIcon("rotate_cw"), "顺时针");
    m_viewerOnlyActions.append(m_rotCwAction);
    m_rotCcwAction = m_mainToolBar->addAction(ThemeManager::themedIcon("rotate_ccw"), "逆时针");
    m_viewerOnlyActions.append(m_rotCcwAction);
    m_viewerOnlyActions.append(m_mainToolBar->addSeparator());

    // 删除（始终可见）
    m_deleteAction->setIcon(ThemeManager::themedIcon("delete"));
    m_mainToolBar->addAction(m_deleteAction);

    m_mainToolBar->addSeparator();

    // 幻灯片（始终可见）
    m_slideshowAction->setIcon(ThemeManager::themedIcon("play"));
    m_mainToolBar->addAction(m_slideshowAction);

    m_mainToolBar->addSeparator();

    // 主题（始终可见）
    m_themeAction->setIcon(ThemeManager::themedIcon("theme"));
    m_mainToolBar->addAction(m_themeAction);

    // 全屏（查看模式专用）
    m_fullScreenAction = m_mainToolBar->addAction(
        ThemeManager::themedIcon("fullscreen"), "全屏 (F11)");
    m_viewerOnlyActions.append(m_fullScreenAction);

    // 默认隐藏所有查看模式项
    for (auto *act : m_viewerOnlyActions) {
        act->setVisible(false);
    }

    // ── 幻灯片控制工具栏 ────────────────────────────────
    m_slideshowToolBar = addToolBar("幻灯片控制");
    m_slideshowToolBar->setMovable(false);
    m_slideshowToolBar->setVisible(false);  // 默认隐藏

    m_ssPlayAction = m_slideshowToolBar->addAction(
        ThemeManager::themedIcon("play"), "播放/暂停");
    m_ssStopAction = m_slideshowToolBar->addAction(
        ThemeManager::themedIcon("stop"), "停止");

    m_slideshowToolBar->addSeparator();

    m_ssIntervalLabel = new QLabel("间隔: ", this);
    m_slideshowToolBar->addWidget(m_ssIntervalLabel);

    m_ssIntervalSpin = new SpinEdit(this);
    m_ssIntervalSpin->setRange(1, 30);
    m_ssIntervalSpin->setValue(5);
    m_ssIntervalSpin->setSuffix(" 秒");
    m_ssIntervalSpin->setFixedWidth(90);
    m_slideshowToolBar->addWidget(m_ssIntervalSpin);

    m_slideshowToolBar->addSeparator();

    m_ssShuffleCheck = new QCheckBox("随机", this);
    m_slideshowToolBar->addWidget(m_ssShuffleCheck);

    // 幻灯片控制信号
    connect(m_ssPlayAction, &QAction::triggered, m_slideshow, &SlideshowManager::togglePlayPause);
    connect(m_ssStopAction, &QAction::triggered, m_slideshow, &SlideshowManager::stop);
    connect(m_ssIntervalSpin, &SpinEdit::valueChanged,
            this, [this](int val) { m_slideshow->setInterval(val); });
    connect(m_ssShuffleCheck, &QCheckBox::toggled,
            this, [this](bool checked) { m_slideshow->setShuffle(checked); });
}

void MainWindow::setupShortcuts()
{
    // 全局快捷键

    // Ctrl+O: 打开文件夹
    // Ctrl+T: 切换主题
    // F11: 全局全屏切换（浏览/查看模式均可）
    new QShortcut(QKeySequence("F11"), this, [this]() {
        onRequestFullScreen(!m_isFullScreen);
    });

    // Delete: 删除
    new QShortcut(QKeySequence("Delete"), this, [this]() {
        if (!m_isViewerMode) {
            onDeleteSelected();
        }
    });

    // Ctrl+A: 全选
    new QShortcut(QKeySequence("Ctrl+A"), this, [this]() {
        if (!m_isViewerMode) {
            m_thumbnailGrid->selectAll();
        }
    });

    // Escape: 退出全屏，或退出查看模式
    new QShortcut(QKeySequence("Escape"), this, [this]() {
        if (m_isFullScreen) {
            onRequestFullScreen(false);
        } else if (m_isViewerMode) {
            onBackToBrowse();
        }
    });

    // Backspace: 返回浏览
    new QShortcut(QKeySequence("Backspace"), this, [this]() {
        if (m_isViewerMode) {
            onBackToBrowse();
        }
    });

    // F5: 幻灯片
    new QShortcut(QKeySequence("F5"), this, [this]() {
        onSlideshowToggle();
    });
}

void MainWindow::setupStatusBar()
{
    m_statusLabel = new QLabel("就绪", this);
    m_selectionLabel = new QLabel("", this);
    m_progressBar = new QProgressBar(this);
    m_progressBar->setMaximumWidth(150);
    m_progressBar->setMaximumHeight(16);
    m_progressBar->setRange(0, 0);  // 不确定进度
    m_progressBar->setVisible(false);

    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addWidget(m_selectionLabel);
    statusBar()->addPermanentWidget(m_progressBar);
}

void MainWindow::connectSignals()
{
    // ── 文件夹树 → 缩略图网格 ──────────────────────────
    connect(m_folderTree, &FolderTree::folderSelected,
            this, &MainWindow::onFolderSelected);

    // ── 缩略图网格 → 图片查看器 ────────────────────────
    connect(m_thumbnailGrid, &ThumbnailGrid::imageActivated,
            this, &MainWindow::onImageActivated);
    connect(m_thumbnailGrid, &ThumbnailGrid::folderActivated,
            this, &MainWindow::onFolderSelected);
    connect(m_thumbnailGrid, &ThumbnailGrid::emptyAreaDoubleClicked,
            this, [this]() { onRequestFullScreen(!m_isFullScreen); });
    connect(m_thumbnailGrid, &ThumbnailGrid::folderLoaded,
            this, &MainWindow::onFolderLoaded);
    connect(m_thumbnailGrid, &ThumbnailGrid::statusMessage,
            this, &MainWindow::onStatusMessage);
    connect(m_thumbnailGrid, &ThumbnailGrid::selectionChanged,
            this, &MainWindow::onSelectionChanged);

    // ── 图片查看器信号 ──────────────────────────────────
    connect(m_imageViewer, &ImageViewer::imageChanged,
            this, &MainWindow::onImageChanged);
    connect(m_imageViewer, &ImageViewer::requestFullScreen,
            this, &MainWindow::onRequestFullScreen);
    connect(m_imageViewer, &ImageViewer::statusMessage,
            this, &MainWindow::onStatusMessage);
    connect(m_imageViewer, &ImageViewer::folderOpenRequested,
            this, [this](const QString &path) {
        onBackToBrowse();
        QTimer::singleShot(100, this, [this, path]() {
            onFolderSelected(path);
        });
    });

    // ── 主题 ────────────────────────────────────────────
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged,
            this, [this](AppTheme) {
                refreshAllIcons();
                onStatusMessage("主题已切换");
            });

    // ── 查看器工具栏动作连接到 ImageViewer ──────────────
    connect(m_prevAction, &QAction::triggered, m_imageViewer, &ImageViewer::navigatePrev);
    connect(m_nextAction, &QAction::triggered, m_imageViewer, &ImageViewer::navigateNext);
    connect(m_zoomInAction, &QAction::triggered, m_imageViewer, &ImageViewer::zoomIn);
    connect(m_zoomOutAction, &QAction::triggered, m_imageViewer, &ImageViewer::zoomOut);
    connect(m_fitAction, &QAction::triggered, m_imageViewer, &ImageViewer::zoomToFit);
    connect(m_origAction, &QAction::triggered, m_imageViewer, &ImageViewer::zoomToOriginal);
    connect(m_rotCwAction, &QAction::triggered, m_imageViewer, &ImageViewer::rotateClockwise);
    connect(m_rotCcwAction, &QAction::triggered, m_imageViewer, &ImageViewer::rotateCounterClockwise);
    connect(m_fullScreenAction, &QAction::triggered, m_imageViewer, &ImageViewer::toggleFullScreen);
}

// ═════════════════════════════════════════════════════════
//  模式切换
// ═════════════════════════════════════════════════════════

void MainWindow::switchToBrowseMode()
{
    m_isViewerMode = false;
    m_centralStack->setCurrentWidget(m_thumbnailGrid);

    // 隐藏所有查看模式专用项（含分隔符）
    for (auto *act : m_viewerOnlyActions) {
        act->setVisible(false);
    }

    // 更新状态栏
    m_progressBar->setVisible(false);
}

void MainWindow::switchToViewerMode()
{
    m_isViewerMode = true;
    m_centralStack->setCurrentWidget(m_imageViewer);

    // 显示所有查看模式专用项（含分隔符）
    for (auto *act : m_viewerOnlyActions) {
        act->setVisible(true);
    }
}

// ═════════════════════════════════════════════════════════
//  文件夹操作
// ═════════════════════════════════════════════════════════

void MainWindow::onFolderSelected(const QString &path)
{
    if (m_isViewerMode) {
        onBackToBrowse();
    }

    // 同步文件夹树选中项
    m_folderTree->setRootPath(path);

    m_progressBar->setVisible(true);
    m_thumbnailGrid->loadFolder(path);

    // 更新窗口标题
    QString folderName = QDir(path).dirName();
    setWindowTitle(QString("%1 - WindyPics").arg(folderName));
}

void MainWindow::onOpenFolder()
{
    QString dir = QFileDialog::getExistingDirectory(
        this, "选择图片文件夹",
        m_thumbnailGrid->currentFolder().isEmpty()
            ? QDir::homePath() : m_thumbnailGrid->currentFolder());

    if (!dir.isEmpty()) {
        m_folderTree->setRootPath(dir);
        onFolderSelected(dir);
    }
}

void MainWindow::onFolderLoaded(const QString &path, int count)
{
    m_progressBar->setVisible(false);
    m_centralStack->setCurrentWidget(m_thumbnailGrid);

    // 更新幻灯片图片列表
    m_slideshow->setImageList(m_thumbnailGrid->allImagePaths());

    QString folderName = QDir(path).dirName();
    onStatusMessage(QString("%1 - 已加载 %2 张图片").arg(folderName).arg(count));
}

// ═════════════════════════════════════════════════════════
//  图片查看
// ═════════════════════════════════════════════════════════

void MainWindow::onImageActivated(const QString &filePath)
{
    LogManager::instance().info("MainWindow", "Viewing image: " + QFileInfo(filePath).fileName());

    // 切换到查看模式
    switchToViewerMode();

    // 设置图片列表并加载当前图片
    m_imageViewer->setImageList(m_thumbnailGrid->allImagePaths());
    m_imageViewer->loadImage(filePath);

    // 更新 EXIF 面板
    m_exifPanel->loadExifData(filePath);

    // 更新窗口标题: 目录/文件名 - WindyPics
    QFileInfo fi(filePath);
    QString title = QString("%1/%2 - WindyPics")
        .arg(fi.absoluteDir().dirName())
        .arg(fi.fileName());
    setWindowTitle(title);
}

void MainWindow::onBackToBrowse()
{
    // 停止所有图片过渡动画，防止访问已隐藏的 GraphicsView 组件
    m_imageViewer->cleanupAnimations();

    // 停止幻灯片播放（如果正在播放）
    if (m_slideshow->state() != SlideshowManager::State::Stopped) {
        m_slideshow->stop();
    }

    m_isViewerMode = false;
    switchToBrowseMode();

    // 恢复标题
    QString folderName = QDir(m_thumbnailGrid->currentFolder()).dirName();
    if (!folderName.isEmpty()) {
        setWindowTitle(QString("%1 - WindyPics").arg(folderName));
    } else {
        setWindowTitle("WindyPics");
    }

    onStatusMessage("就绪");
}

void MainWindow::onImageChanged(const QString &path, int index, int total)
{
    QFileInfo fi(path);
    setWindowTitle(QString("WindyPics - %1 (%2/%3)")
        .arg(fi.fileName())
        .arg(index)
        .arg(total));

    // 更新 EXIF
    m_exifPanel->loadExifData(path);
}

void MainWindow::onRequestFullScreen(bool enter)
{
    m_isFullScreen = enter;
    m_imageViewer->setFullScreen(enter);  // 同步查看器全屏状态，保证双击正确切换

    if (enter) {
        // 隐藏菜单栏、工具栏、状态栏和 Docks
        menuBar()->hide();
        m_mainToolBar->hide();
        statusBar()->hide();
        m_folderDock->hide();
        m_exifDock->hide();
        showFullScreen();
    } else {
        menuBar()->show();
        m_mainToolBar->show();
        statusBar()->show();
        if (m_folderToggleAction->isChecked())
            m_folderDock->show();
        if (m_exifToggleAction->isChecked())
            m_exifDock->show();
        showNormal();
    }
}

// ═════════════════════════════════════════════════════════
//  幻灯片
// ═════════════════════════════════════════════════════════

void MainWindow::onSlideshowToggle()
{
    if (m_slideshow->state() == SlideshowManager::State::Stopped) {
        LogManager::instance().info("Slideshow", "Starting slideshow");
        // 开始播放
        if (!m_isViewerMode) {
            // 先切换到查看模式
            QStringList allImages = m_thumbnailGrid->allImagePaths();
            if (allImages.isEmpty()) {
                onStatusMessage("没有图片可以播放");
                return;
            }
            switchToViewerMode();
            m_imageViewer->setImageList(allImages);
        }

        m_slideshow->setImageList(m_thumbnailGrid->allImagePaths());
        m_slideshow->play();
        onStatusMessage("幻灯片开始播放");
    } else {
        // 停止播放
        m_slideshow->stop();
    }
}

void MainWindow::onSlideshowSwitch(const QString &filePath,
                                    SlideshowManager::Transition effect)
{
    Q_UNUSED(effect)
    m_imageViewer->loadImage(filePath);
    m_exifPanel->loadExifData(filePath);
}

// ═════════════════════════════════════════════════════════
//  文件操作
// ═════════════════════════════════════════════════════════

void MainWindow::onDeleteSelected()
{
    QStringList targets;

    if (m_isViewerMode) {
        targets << m_imageViewer->currentImagePath();
    } else {
        targets = m_thumbnailGrid->selectedImages();
    }

    if (targets.isEmpty()) {
        onStatusMessage("未选择任何文件");
        return;
    }

    // 确认对话框
    QMessageBox::StandardButton btn = QMessageBox::warning(
        this, "确认删除",
        QString("确定要将 %1 个文件移动到回收站吗？\n此操作不可撤销。")
            .arg(targets.size()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (btn != QMessageBox::Yes)
        return;

    int successCount = 0;
    for (const QString &path : targets) {
        if (moveToTrash(path)) {
            ++successCount;
        }
    }

    onStatusMessage(QString("已将 %1 个文件移动到回收站").arg(successCount));

    // 刷新当前文件夹
    if (!m_thumbnailGrid->currentFolder().isEmpty()) {
        m_thumbnailGrid->loadFolder(m_thumbnailGrid->currentFolder());
    }
}

bool MainWindow::moveToTrash(const QString &filePath)
{
    QFile file(filePath);
    if (!file.exists()) return false;

    // Qt 6 支持 moveToTrash
    if (file.moveToTrash()) {
        return true;
    }

    qWarning() << "Move to trash failed:" << filePath << file.errorString();
    return false;
}

void MainWindow::onCopySelected()
{
    QStringList targets = m_isViewerMode
        ? QStringList{m_imageViewer->currentImagePath()}
        : m_thumbnailGrid->selectedImages();

    if (targets.isEmpty()) {
        onStatusMessage("未选择任何文件");
        return;
    }

    QString destDir = QFileDialog::getExistingDirectory(
        this, "选择目标文件夹");
    if (destDir.isEmpty()) return;

    performFileOperation(targets, destDir, true);  // copy
}

void MainWindow::onMoveSelected()
{
    QStringList targets = m_isViewerMode
        ? QStringList{m_imageViewer->currentImagePath()}
        : m_thumbnailGrid->selectedImages();

    if (targets.isEmpty()) {
        onStatusMessage("未选择任何文件");
        return;
    }

    QString destDir = QFileDialog::getExistingDirectory(
        this, "选择目标文件夹");
    if (destDir.isEmpty()) return;

    performFileOperation(targets, destDir, false);  // move
}

void MainWindow::onRenameSelected()
{
    QString target;
    if (m_isViewerMode) {
        target = m_imageViewer->currentImagePath();
    } else {
        QStringList selected = m_thumbnailGrid->selectedImages();
        if (selected.size() == 1) {
            target = selected.first();
        }
    }

    if (target.isEmpty()) {
        onStatusMessage("请选择单个文件进行重命名");
        return;
    }

    QFileInfo fi(target);
    bool ok;
    QString newName = QInputDialog::getText(
        this, "重命名",
        "输入新文件名:",
        QLineEdit::Normal,
        fi.completeBaseName(),
        &ok);

    if (!ok || newName.isEmpty() || newName == fi.completeBaseName())
        return;

    QString newPath = fi.absolutePath() + "/" + newName + "." + fi.suffix();
    if (QFile::rename(target, newPath)) {
        onStatusMessage("已重命名: " + newName + "." + fi.suffix());

        // 刷新
        if (!m_thumbnailGrid->currentFolder().isEmpty()) {
            m_thumbnailGrid->loadFolder(m_thumbnailGrid->currentFolder());
        }
    } else {
        QMessageBox::warning(this, "重命名失败", "无法重命名文件:\n" + target);
    }
}

void MainWindow::performFileOperation(const QStringList &files,
                                       const QString &destDir,
                                       bool copyNotMove)
{
    int success = 0;
    for (const QString &src : files) {
        QFileInfo fi(src);
        QString dest = destDir + "/" + fi.fileName();

        // 如果目标已存在，添加后缀
        int counter = 1;
        QString baseName = fi.completeBaseName();
        QString suffix = fi.suffix();
        while (QFileInfo::exists(dest)) {
            dest = destDir + "/" + baseName + "_" + QString::number(counter) + "." + suffix;
            ++counter;
        }

        bool ok = copyNotMove ? QFile::copy(src, dest) : QFile::rename(src, dest);
        if (ok) {
            ++success;
        } else {
            qWarning() << "File operation failed:" << src << "->" << dest;
        }
    }

    QString op = copyNotMove ? "复制" : "移动";
    onStatusMessage(QString("已%1 %2/%3 个文件").arg(op).arg(success).arg(files.size()));

    // 刷新
    if (!m_thumbnailGrid->currentFolder().isEmpty()) {
        m_thumbnailGrid->loadFolder(m_thumbnailGrid->currentFolder());
    }
}

// ═════════════════════════════════════════════════════════
//  视图控制
// ═════════════════════════════════════════════════════════

void MainWindow::onToggleFolderTree()
{
    m_folderDock->setVisible(m_folderToggleAction->isChecked());
}

void MainWindow::onToggleExifPanel()
{
    bool newVisible = !m_exifDock->isVisible();
    m_exifDock->setVisible(newVisible);
    m_exifToggleAction->setChecked(newVisible);
}

void MainWindow::onThemeToggle()
{
    ThemeManager::instance().toggleTheme();
}

// ═════════════════════════════════════════════════════════
//  状态栏
// ═════════════════════════════════════════════════════════

void MainWindow::onStatusMessage(const QString &msg)
{
    m_statusLabel->setText(msg);
}

void MainWindow::onSelectionChanged(const QStringList &selected)
{
    if (selected.isEmpty()) {
        m_selectionLabel->setText("");
    } else {
        m_selectionLabel->setText(QString("已选 %1 张").arg(selected.size()));
    }
}

// ═════════════════════════════════════════════════════════
//  事件处理
// ═════════════════════════════════════════════════════════

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveWindowState();

    // 保存最后浏览的文件夹路径
    QSettings s;
    QString currentFolder = m_thumbnailGrid->currentFolder();
    if (!currentFolder.isEmpty()) {
        s.setValue("General/lastFolder", currentFolder);
    }
    s.sync();

    // 清理磁盘缓存
    ImageUtils::cleanDiskCache(200);

    LogManager::instance().info("MainWindow", "Application closing");
    event->accept();
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // 全局快捷键处理
    switch (event->key()) {
    case Qt::Key_Delete:
        if (!m_isViewerMode) {
            onDeleteSelected();
        }
        break;
    default:
        QMainWindow::keyPressEvent(event);
        break;
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_exifToggleBtn && !m_exifDock->isVisible()) {
        int btnW = m_exifToggleBtn->width();
        int btnH = m_exifToggleBtn->height();
        m_exifToggleBtn->move(width() - btnW, (height() - btnH) / 2);
        m_exifToggleBtn->raise();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl &url : urls) {
        QString path = url.toLocalFile();
        QFileInfo fi(path);
        if (fi.isDir()) {
            m_folderTree->setRootPath(path);
            onFolderSelected(path);
            return;
        } else if (fi.isFile() && ImageUtils::isImageFile(path)) {
            // 如果是单个图片文件，打开其所在目录
            QDir parentDir = fi.absoluteDir();
            m_folderTree->setRootPath(parentDir.absolutePath());
            onFolderSelected(parentDir.absolutePath());
            // 延迟定位到该图片
            QTimer::singleShot(500, this, [this, path]() {
                onImageActivated(path);
            });
            return;
        }
    }
}

// ═════════════════════════════════════════════════════════
//  窗口状态保存/恢复
// ═════════════════════════════════════════════════════════

void MainWindow::saveWindowState()
{
    QSettings settings("WindyPics", "WindyPics");
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("window/state", saveState());
    settings.setValue("theme", static_cast<int>(ThemeManager::currentTheme()));
}

void MainWindow::restoreWindowState()
{
    QSettings settings("WindyPics", "WindyPics");
    QByteArray geometry = settings.value("window/geometry").toByteArray();
    QByteArray state = settings.value("window/state").toByteArray();

    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    if (!state.isEmpty()) {
        restoreState(state);
    }

    int themeVal = settings.value("theme", static_cast<int>(AppTheme::System)).toInt();
    ThemeManager::instance().setTheme(static_cast<AppTheme>(themeVal));
}

// ═════════════════════════════════════════════════════════
//  设置系统
// ═════════════════════════════════════════════════════════

void MainWindow::openSettingsDialog()
{
    auto *dialog = new SettingsDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(dialog, &SettingsDialog::settingsApplied, this, [this]() {
        applySettings();
    });

    dialog->open();
}

void MainWindow::loadSettings()
{
    QSettings s;

    // ── 启动行为 ────────────────────────────────────────
    if (s.value("General/startupFullscreen", false).toBool()) {
        QTimer::singleShot(200, this, [this]() { onRequestFullScreen(true); });
    }

    // 启动时打开指定目录
    if (s.value("General/startupFixedDir", false).toBool()) {
        QString defaultDir = s.value("General/defaultDir", "").toString();
        if (!defaultDir.isEmpty() && QDir(defaultDir).exists()) {
            QTimer::singleShot(150, this, [this, defaultDir]() {
                onFolderSelected(defaultDir);
            });
        }
    }

    // 恢复上次浏览的文件夹（仅在未启用"打开指定目录"时生效）
    if (!s.value("General/startupFixedDir", false).toBool()
        && s.value("General/startupRestoreLastDir", true).toBool()) {
        QString lastFolder = s.value("General/lastFolder", "").toString();
        if (!lastFolder.isEmpty() && QDir(lastFolder).exists()) {
            QTimer::singleShot(200, this, [this, lastFolder]() {
                onFolderSelected(lastFolder);
            });
            return;  // 已处理：不需要回退到 Pictures
        }
    }

    // 回退：首次启动或上述条件均不满足时，加载系统图片目录
    if (!s.value("General/startupFixedDir", false).toBool()) {
        QString picturesPath = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        if (!picturesPath.isEmpty() && QDir(picturesPath).exists()) {
            QTimer::singleShot(250, this, [this, picturesPath]() {
                onFolderSelected(picturesPath);
            });
        }
    }

    // ── 主题 ────────────────────────────────────────────
    QString theme = s.value("Appearance/theme", "dark").toString();
    if (theme == "light") {
        ThemeManager::instance().setTheme(AppTheme::Light);
    } else {
        ThemeManager::instance().setTheme(AppTheme::Dark);
    }

    // ── 缩略图 ──────────────────────────────────────────
    int thumbSize = s.value("Appearance/thumbnailSize", 128).toInt();
    m_thumbnailGrid->setThumbnailSize(thumbSize);

    // ── 幻灯片默认值 ────────────────────────────────────
    m_slideshow->setInterval(s.value("Slideshow/interval", 5).toInt());
    m_slideshow->setShuffle(s.value("Slideshow/random", false).toBool());

    // ── 查看器背景色 ────────────────────────────────────
    QColor bgColor(s.value("General/viewerBgColor", "#1e1e24").toString());
    m_imageViewer->setBackgroundColor(bgColor);

    // ── 缓存 ────────────────────────────────────────────
    QPixmapCache::setCacheLimit(s.value("Cache/memoryCacheLimit", 500).toInt());

    LogManager::instance().info("MainWindow", "Settings loaded");
}

void MainWindow::saveSettings()
{
    // 由 SettingsDialog 调用，此方法保留供后续扩展
}

void MainWindow::applySettings()
{
    QSettings s;

    QString theme = s.value("Appearance/theme", "dark").toString();
    ThemeManager::instance().setTheme(
        theme == "light" ? AppTheme::Light : AppTheme::Dark);

    m_thumbnailGrid->setThumbnailSize(
        s.value("Appearance/thumbnailSize", 128).toInt());

    m_slideshow->setInterval(s.value("Slideshow/interval", 5).toInt());
    m_slideshow->setShuffle(s.value("Slideshow/random", false).toBool());

    QPixmapCache::setCacheLimit(s.value("Cache/memoryCacheLimit", 500).toInt());

    QColor bgColor(s.value("General/viewerBgColor", "#1e1e24").toString());
    m_imageViewer->setBackgroundColor(bgColor);

    LogManager::instance().info("MainWindow", "Settings applied (live update)");
}

void MainWindow::refreshAllIcons()
{
    // ── 菜单动作 ────────────────────────────────────────
    m_openAction->setIcon(ThemeManager::themedIcon("folder"));
    m_deleteAction->setIcon(ThemeManager::themedIcon("delete"));
    m_slideshowAction->setIcon(ThemeManager::themedIcon("play"));
    m_themeAction->setIcon(ThemeManager::themedIcon("theme"));

    // ── 主工具栏 ────────────────────────────────────────
    // 前两个内联创建的 toolbar action（无成员变量）：通过文本定位
    for (QAction *act : m_mainToolBar->actions()) {
        if (!act) continue;
        QString text = act->text();
        if (text == "打开文件夹") {
            act->setIcon(ThemeManager::themedIcon("folder"));
        } else if (text == "上级目录") {
            act->setIcon(ThemeManager::themedIcon("parent_dir"));
        }
    }

    // 有成员变量的工具栏动作
    m_backAction->setIcon(ThemeManager::themedIcon("back"));
    m_prevAction->setIcon(ThemeManager::themedIcon("prev"));
    m_nextAction->setIcon(ThemeManager::themedIcon("next"));
    m_zoomInAction->setIcon(ThemeManager::themedIcon("zoom_in"));
    m_zoomOutAction->setIcon(ThemeManager::themedIcon("zoom_out"));
    m_fitAction->setIcon(ThemeManager::themedIcon("fit"));
    m_rotCwAction->setIcon(ThemeManager::themedIcon("rotate_cw"));
    m_rotCcwAction->setIcon(ThemeManager::themedIcon("rotate_ccw"));
    m_fullScreenAction->setIcon(ThemeManager::themedIcon("fullscreen"));

    if (m_slideshow->state() == SlideshowManager::State::Playing) {
        m_slideshowAction->setIcon(ThemeManager::themedIcon("pause"));
    }

    // ── 幻灯片工具栏 ────────────────────────────────────
    m_ssPlayAction->setIcon(ThemeManager::themedIcon("play"));
    m_ssStopAction->setIcon(ThemeManager::themedIcon("stop"));

    // ── EXIF 面板按钮 ────────────────────────────────────
    m_exifToggleBtn->setIcon(ThemeManager::themedIcon("chevron_left"));

    // ── 查看器内部工具栏 ────────────────────────────────
    m_imageViewer->refreshIcons();
}
