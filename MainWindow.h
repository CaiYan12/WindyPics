/**
 * WindyPics - MainWindow.h
 * 主窗口：QMainWindow + QDockWidget + QSplitter 布局
 *
 * 职责：
 * - 组合所有子面板（目录树、缩略图网格、图片查看器、EXIF 面板）
 * - 管理浏览模式 / 查看模式的切换
 * - 顶部工具栏（导航、缩放、排序、主题、幻灯片）
 * - 底部状态栏（路径、数量、进度）
 * - 键盘快捷键（Ctrl+O, F11, Delete, Ctrl+A, Ctrl+Z 等）
 * - 文件操作（复制、移动、删除、重命名）
 * - 布局状态保存/恢复
 */

#pragma once

#include <QMainWindow>
#include <QSplitter>
#include <QDockWidget>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QAction>
#include <QLabel>
#include <QProgressBar>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>

#include "FolderTree.h"
#include "ThumbnailGrid.h"
#include "ImageViewer.h"
#include "ExifPanel.h"
#include "SlideshowManager.h"
#include "ThemeManager.h"
#include "LogManager.h"
#include "LogPanel.h"
#include "SettingsDialog.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(bool debugMode = false, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    // ── 文件夹操作 ──────────────────────────────────────
    void onFolderSelected(const QString &path);
    void onOpenFolder();
    void onFolderLoaded(const QString &path, int count);

    // ── 图片查看 ────────────────────────────────────────
    void onImageActivated(const QString &filePath);
    void onBackToBrowse();
    void onImageChanged(const QString &path, int index, int total);
    void onRequestFullScreen(bool enter);

    // ── 幻灯片 ──────────────────────────────────────────
    void onSlideshowToggle();
    void onSlideshowSwitch(const QString &filePath, SlideshowManager::Transition effect);

    // ── 文件操作 ────────────────────────────────────────
    void onDeleteSelected();
    void onCopySelected();
    void onMoveSelected();
    void onRenameSelected();

    // ── 视图控制 ────────────────────────────────────────
    void onToggleFolderTree();
    void onToggleExifPanel();
    void onThemeToggle();

    // ── 状态栏 ──────────────────────────────────────────
    void onStatusMessage(const QString &msg);

    // ── 选择管理 ────────────────────────────────────────
    void onSelectionChanged(const QStringList &selected);

    // ── 设置 ────────────────────────────────────────────
    void openSettingsDialog();
    void loadSettings();
    void saveSettings();
    void applySettings();

private:
    // ── 初始化 ──────────────────────────────────────────
    void setupUi();
    void setupMenuBar();
    void setupToolBars();
    void setupShortcuts();
    void setupStatusBar();
    void connectSignals();

    // ── 模式切换 ────────────────────────────────────────
    void switchToBrowseMode();
    void switchToViewerMode();
    void refreshAllIcons();   // 主题切换后重设所有图标

    // ── 文件操作实现 ────────────────────────────────────
    bool moveToTrash(const QString &filePath);
    void performFileOperation(const QStringList &files, const QString &destDir,
                              bool copyNotMove);

    // ── 布局保存恢复 ────────────────────────────────────
    void saveWindowState();
    void restoreWindowState();

    // ── 中央区域 ────────────────────────────────────────
    QStackedWidget     *m_centralStack;
    ThumbnailGrid      *m_thumbnailGrid;
    ImageViewer        *m_imageViewer;
    QWidget            *m_placeholderWidget;   // 初始占位

    // ── 面板 ────────────────────────────────────────────
    FolderTree         *m_folderTree;
    QDockWidget        *m_folderDock;
    ExifPanel          *m_exifPanel;
    QDockWidget        *m_exifDock;
    LogPanel           *m_logPanel;
    QDockWidget        *m_logDock;

    // ── 幻灯片 ──────────────────────────────────────────
    SlideshowManager   *m_slideshow;

    // ── 工具栏 ──────────────────────────────────────────
    QToolBar           *m_mainToolBar;
    QToolBar           *m_slideshowToolBar;

    // ── 查看模式专用项（含分隔符），可在模式切换时批量显隐 ──
    QList<QAction *>    m_viewerOnlyActions;

    // ── 动作 ────────────────────────────────────────────
    QAction *m_openAction;
    QAction *m_backAction;
    QAction *m_prevAction;
    QAction *m_nextAction;
    QAction *m_zoomInAction;
    QAction *m_zoomOutAction;
    QAction *m_fitAction;
    QAction *m_origAction;
    QAction *m_rotCwAction;
    QAction *m_rotCcwAction;
    QAction *m_deleteAction;
    QAction *m_slideshowAction;
    QAction *m_themeAction;
    QAction *m_fullScreenAction;
    QAction *m_folderToggleAction;
    QAction *m_exifToggleAction;

    // ── EXIF 面板箭头按钮 ────────────────────────────────
    QPushButton *m_exifToggleBtn;

    // ── 幻灯片工具栏控件 ────────────────────────────────
    QAction     *m_ssPlayAction;
    QAction     *m_ssStopAction;
    QLabel      *m_ssIntervalLabel;
    SpinEdit    *m_ssIntervalSpin;
    QCheckBox   *m_ssShuffleCheck;

    // ── 状态栏 ──────────────────────────────────────────
    QLabel       *m_statusLabel;
    QLabel       *m_selectionLabel;
    QProgressBar *m_progressBar;

    // ── 当前状态 ────────────────────────────────────────
    bool m_isViewerMode = false;
    bool m_isFullScreen = false;
    bool m_debugMode = false;
};
