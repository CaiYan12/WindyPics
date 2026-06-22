/**
 * WindyPics - ImageViewer.h
 * 图片查看器：QGraphicsView 自绘实现
 *
 * 职责：
 * - 全分辨率图片渲染（自动降采样）
 * - 鼠标滚轮缩放、拖拽平移
 * - 旋转 90°/翻转 水平/垂直
 * - 上一张/下一张导航（循环浏览）
 * - 全屏模式（F11 切换，ESC 退出）
 * - 平滑过渡动画（QPropertyAnimation 淡入淡出）
 * - 适应窗口 / 原始大小 (1:1) 切换
 */

#pragma once

#include <QWidget>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QPropertyAnimation>
#include <QList>
#include <QToolBar>
#include <QAction>
#include <QLabel>
#include <QVBoxLayout>
#include <QTimer>

#include <memory>

/**
 * ImageViewer - 图片查看器核心
 *
 * 使用 QGraphicsView + QGraphicsScene 渲染图片，
 * 支持平滑缩放、拖拽、旋转、翻转
 */
class ImageViewer : public QWidget
{
    Q_OBJECT

public:
    explicit ImageViewer(QWidget *parent = nullptr);
    ~ImageViewer() override = default;

    // ── 图片加载 ────────────────────────────────────────
    void loadImage(const QString &filePath);
    QString currentImagePath() const { return m_currentPath; }

    // ── 图像操作 ────────────────────────────────────────
    void zoomIn();
    void zoomOut();
    void zoomToFit();
    void zoomToOriginal();
    void rotateClockwise();
    void rotateCounterClockwise();
    void flipHorizontal();
    void flipVertical();
    void resetTransform();

    // ── 导航 ────────────────────────────────────────────
    void setImageList(const QStringList &paths);
    void navigateNext();
    void navigatePrev();
    bool hasNext() const;
    bool hasPrev() const;

    // ── 全屏 ────────────────────────────────────────────
    void toggleFullScreen();
    void setFullScreen(bool full) { m_isFullScreen = full; }
    bool isFullScreen() const { return m_isFullScreen; }

    // ── 外观 ────────────────────────────────────────────
    void setBackgroundColor(const QColor &color);
    void saveCurrentImage();
    void saveCurrentImageAs();
    void refreshIcons();      // 主题切换后重设内部工具栏图标

    // ── 动画清理 ────────────────────────────────────────
    void cleanupAnimations();

signals:
    /// 图片切换
    void imageChanged(const QString &filePath, int index, int total);

    /// 变换状态改变
    void transformChanged(qreal rotation, bool hFlipped, bool vFlipped);

    /// 请求进入/退出全屏
    void requestFullScreen(bool enter);

    /// 双击文件夹标签 → 请求打开目录
    void folderOpenRequested(const QString &path);

    /// 状态消息
    void statusMessage(const QString &msg);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onAnimationFinished();
    void onAutoHideToolbar();

private:
    void setupUi();
    void setupToolbar();
    void connectActions();
    void updateToolbarState();
    void applyCurrentTransform(bool animate = true);
    void startFadeTransition(const QPixmap &newPixmap);
    bool confirmDiscardChanges();

    // ── UI 组件 ─────────────────────────────────────────
    QVBoxLayout      *m_layout;
    QToolBar         *m_toolbar;
    QGraphicsView    *m_view;
    QGraphicsScene   *m_scene;
    QGraphicsPixmapItem *m_pixmapItem;
    QLabel           *m_infoLabel;
    QLabel           *m_folderLabel;      // 底部文件夹路径（双击打开）

    // ── 动作 ────────────────────────────────────────────
    QAction *m_prevAction;
    QAction *m_nextAction;
    QAction *m_zoomInAction;
    QAction *m_zoomOutAction;
    QAction *m_fitAction;
    QAction *m_origAction;
    QAction *m_rotCwAction;
    QAction *m_rotCcwAction;
    QAction *m_flipHAction;
    QAction *m_flipVAction;
    QAction *m_resetAction;
    QAction *m_fullScreenAction;
    QAction *m_saveAction;
    QAction *m_saveAsAction;

    // ── 状态 ────────────────────────────────────────────
    QString        m_currentPath;
    QStringList    m_imageList;
    int            m_currentIndex = -1;
    qreal          m_zoomLevel = 1.0;
    qreal          m_rotation = 0.0;
    bool           m_hFlipped = false;
    bool           m_vFlipped = false;
    bool           m_isFullScreen = false;
    bool           m_hasUnsavedChanges = false;
    QImage         m_originalImage;
    QImage         m_transformedImage;

    // ── 动画 ────────────────────────────────────────────
    QPropertyAnimation *m_fadeAnimation = nullptr;
    QGraphicsPixmapItem *m_fadeOutItem = nullptr;
    QList<QPropertyAnimation *> m_activeAnimations;

    // ── 全屏工具栏自动隐藏 ──────────────────────────────
    QTimer         *m_autoHideTimer;
    bool            m_toolbarVisible = true;

    // ── 占位图 ──────────────────────────────────────────
    QPixmap         m_placeholderPixmap;
};
