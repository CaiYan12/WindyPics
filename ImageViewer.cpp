/**
 * WindyPics - ImageViewer.cpp
 * 图片查看器实现
 */

#include "ImageViewer.h"
#include "Utils/ImageUtils.h"
#include "LogManager.h"
#include "ThemeManager.h"

#include <QWheelEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QGraphicsEffect>
#include <QApplication>
#include <QScreen>
#include <QFileInfo>
#include <QStyle>
#include <QDebug>
#include <QPainter>
#include <QtMath>

// ═════════════════════════════════════════════════════════
//  构造与 UI 初始化
// ═════════════════════════════════════════════════════════

ImageViewer::ImageViewer(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
    setupToolbar();
    connectActions();

    // 生成占位图
    m_placeholderPixmap = QPixmap(400, 300);
    m_placeholderPixmap.fill(QColor(40, 40, 55));
    QPainter pp(&m_placeholderPixmap);
    pp.setPen(QColor(120, 120, 140));
    pp.setFont(QFont("Segoe UI", 14));
    pp.drawText(m_placeholderPixmap.rect(), Qt::AlignCenter, "WindyPics");
    pp.end();

    // 自动隐藏定时器（全屏模式）
    m_autoHideTimer = new QTimer(this);
    m_autoHideTimer->setInterval(2000);
    m_autoHideTimer->setSingleShot(true);
    connect(m_autoHideTimer, &QTimer::timeout, this, &ImageViewer::onAutoHideToolbar);

    // 默认显示占位图
    m_pixmapItem->setPixmap(m_placeholderPixmap);
    zoomToFit();

    // 安装事件过滤器捕获鼠标移动（全屏工具栏显示）
    m_view->viewport()->installEventFilter(this);
}

void ImageViewer::setupUi()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    // QGraphicsView 配置
    m_scene = new QGraphicsScene(this);
    m_view = new QGraphicsView(m_scene, this);
    m_view->setRenderHint(QPainter::Antialiasing, true);
    m_view->setRenderHint(QPainter::SmoothPixmapTransform, true);
    m_view->setDragMode(QGraphicsView::ScrollHandDrag);
    m_view->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    m_view->setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    m_view->setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    m_view->setOptimizationFlags(QGraphicsView::DontSavePainterState
                                 | QGraphicsView::DontAdjustForAntialiasing);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_view->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setBackgroundBrush(QColor(18, 18, 24));
    m_view->setFocusPolicy(Qt::StrongFocus);

    // Pixmap 项
    m_pixmapItem = new QGraphicsPixmapItem();
    m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
    m_scene->addItem(m_pixmapItem);

    m_layout->addWidget(m_view);

    // 底部文件夹路径栏（右侧对齐，双击打开目录）
    m_folderLabel = new QLabel(this);
    m_folderLabel->setStyleSheet(
        "QLabel {"
        "  background: transparent;"
        "  color: #888;"
        "  padding: 2px 10px;"
        "  font-size: 12px;"
        "}");
    m_folderLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_folderLabel->setCursor(Qt::PointingHandCursor);
    m_folderLabel->setToolTip("双击打开所在文件夹");
    m_folderLabel->hide();
    m_layout->addWidget(m_folderLabel);

    // 安装事件过滤器以处理文件夹标签双击
    m_folderLabel->installEventFilter(this);

    // 信息标签（底部浮动）
    m_infoLabel = new QLabel(this);
    m_infoLabel->setStyleSheet(
        "QLabel {"
        "  background: rgba(0,0,0,0.6);"
        "  color: #ccc;"
        "  padding: 4px 12px;"
        "  border-radius: 4px;"
        "  font-size: 12px;"
        "}");
    m_infoLabel->hide();

    // 淡入淡出项
    m_fadeOutItem = nullptr;
}

void ImageViewer::setupToolbar()
{
    m_toolbar = new QToolBar("查看器工具栏", this);
    m_toolbar->setMovable(false);
    m_toolbar->setIconSize(QSize(20, 20));

    // 导航动作
    m_prevAction = m_toolbar->addAction(
        ThemeManager::themedIcon("prev"), "上一张");

    m_nextAction = m_toolbar->addAction(
        ThemeManager::themedIcon("next"), "下一张");

    m_toolbar->addSeparator();

    // 缩放动作
    m_zoomInAction = m_toolbar->addAction(
        ThemeManager::themedIcon("zoom_in"), "放大");

    m_zoomOutAction = m_toolbar->addAction(
        ThemeManager::themedIcon("zoom_out"), "缩小");

    m_fitAction = m_toolbar->addAction(
        ThemeManager::themedIcon("fit"), "适应窗口");

    m_origAction = m_toolbar->addAction("1:1");

    m_toolbar->addSeparator();

    // 旋转/翻转
    m_rotCwAction = m_toolbar->addAction(ThemeManager::themedIcon("rotate_cw"), "顺时针");
    m_rotCcwAction = m_toolbar->addAction(ThemeManager::themedIcon("rotate_ccw"), "逆时针");
    m_flipHAction = m_toolbar->addAction(ThemeManager::themedIcon("flip_h"), "水平翻转");
    m_flipVAction = m_toolbar->addAction(ThemeManager::themedIcon("flip_v"), "垂直翻转");

    m_toolbar->addSeparator();

    m_resetAction = m_toolbar->addAction(
        ThemeManager::themedIcon("reset"), "重置");

    m_toolbar->addSeparator();

    m_fullScreenAction = m_toolbar->addAction(
        ThemeManager::themedIcon("fullscreen"), "全屏");

    m_saveAction = m_toolbar->addAction(
        ThemeManager::themedIcon("save"), "保存");

    m_saveAsAction = m_toolbar->addAction(ThemeManager::themedIcon("save_as"), "另存为...");

    // 默认隐藏内部工具栏（浏览模式下由 MainWindow 工具栏提供所有控制）
    // 仅在进入全屏时通过 MouseMove 自动显示
    m_layout->insertWidget(0, m_toolbar);
    m_toolbar->hide();
    m_toolbarVisible = false;
}

void ImageViewer::connectActions()
{
    connect(m_prevAction, &QAction::triggered, this, &ImageViewer::navigatePrev);
    connect(m_nextAction, &QAction::triggered, this, &ImageViewer::navigateNext);
    connect(m_zoomInAction, &QAction::triggered, this, &ImageViewer::zoomIn);
    connect(m_zoomOutAction, &QAction::triggered, this, &ImageViewer::zoomOut);
    connect(m_fitAction, &QAction::triggered, this, &ImageViewer::zoomToFit);
    connect(m_origAction, &QAction::triggered, this, &ImageViewer::zoomToOriginal);
    connect(m_rotCwAction, &QAction::triggered, this, &ImageViewer::rotateClockwise);
    connect(m_rotCcwAction, &QAction::triggered, this, &ImageViewer::rotateCounterClockwise);
    connect(m_flipHAction, &QAction::triggered, this, &ImageViewer::flipHorizontal);
    connect(m_flipVAction, &QAction::triggered, this, &ImageViewer::flipVertical);
    connect(m_resetAction, &QAction::triggered, this, &ImageViewer::resetTransform);
    connect(m_fullScreenAction, &QAction::triggered, this, &ImageViewer::toggleFullScreen);
    connect(m_saveAction, &QAction::triggered, this, &ImageViewer::saveCurrentImage);
    connect(m_saveAsAction, &QAction::triggered, this, &ImageViewer::saveCurrentImageAs);
}

// ═════════════════════════════════════════════════════════
//  图片加载
// ═════════════════════════════════════════════════════════

void ImageViewer::loadImage(const QString &filePath)
{
    if (filePath.isEmpty())
        return;

    // 检查是否有未保存的更改
    if (m_hasUnsavedChanges && m_currentPath != filePath) {
        if (!confirmDiscardChanges())
            return;
    }

    // 使用 QImageReader 加载，自动降采样
    QSize maxSize = m_view->viewport()->size() * 2;  // 2x 以备放大

    m_originalImage = ImageUtils::loadImageForViewer(filePath, maxSize);

    if (m_originalImage.isNull()) {
        LogManager::instance().error("ImageViewer", "Failed to load: " + filePath);
        emit statusMessage("无法加载图片: " + filePath);
        return;
    }

    LogManager::instance().debug("ImageViewer",
        QString("Loaded '%1' (%2x%3)")
            .arg(QFileInfo(filePath).fileName())
            .arg(m_originalImage.width())
            .arg(m_originalImage.height()));

    m_currentPath = filePath;
    m_currentIndex = m_imageList.indexOf(filePath);

    // 重置变换状态
    m_rotation = 0.0;
    m_hFlipped = false;
    m_vFlipped = false;
    m_hasUnsavedChanges = false;

    // 应用变换并显示
    applyCurrentTransform();

    // 强制场景包围盒仅含当前图片（忽略淡出旧图），确保 zoomToFit 正确居中
    m_scene->setSceneRect(m_pixmapItem->boundingRect());
    zoomToFit();

    // 更新信息
    QFileInfo fi(filePath);
    emit imageChanged(filePath, m_currentIndex + 1, m_imageList.size());
    emit statusMessage(QString("%1  |  %2 x %3  |  %4")
        .arg(fi.fileName())
        .arg(m_originalImage.width())
        .arg(m_originalImage.height())
        .arg(ImageUtils::formatFileSize(fi.size())));

    // 更新底部文件夹路径
    m_folderLabel->setText(fi.absolutePath());
    m_folderLabel->show();
}

void ImageViewer::setImageList(const QStringList &paths)
{
    m_imageList = paths;
    m_currentIndex = paths.indexOf(m_currentPath);
}

void ImageViewer::applyCurrentTransform(bool animate)
{
    if (m_originalImage.isNull()) {
        m_pixmapItem->setPixmap(m_placeholderPixmap);
        return;
    }

    m_transformedImage = m_originalImage;

    // 应用翻转
    if (m_hFlipped || m_vFlipped) {
        m_transformedImage = m_transformedImage.mirrored(m_hFlipped, m_vFlipped);
    }

    // 应用旋转
    if (m_rotation != 0.0) {
        QTransform rot;
        rot.rotate(m_rotation);
        m_transformedImage = m_transformedImage.transformed(rot, Qt::SmoothTransformation);
    }

    QPixmap pixmap = QPixmap::fromImage(m_transformedImage);
    if (animate) {
        startFadeTransition(pixmap);
    } else {
        // 旋转/翻转时直接替换，不淡入淡出
        cleanupAnimations();
        m_pixmapItem->setPixmap(pixmap);
        m_pixmapItem->setOpacity(1.0);
    }

    updateToolbarState();
    emit transformChanged(m_rotation, m_hFlipped, m_vFlipped);
}

// ═════════════════════════════════════════════════════════
//  淡入淡出动画
// ═════════════════════════════════════════════════════════

void ImageViewer::startFadeTransition(const QPixmap &newPixmap)
{
    // 先安全停止并清理所有旧动画
    cleanupAnimations();

    // 清理旧淡出项
    if (m_fadeOutItem) {
        m_scene->removeItem(m_fadeOutItem);
        delete m_fadeOutItem;
        m_fadeOutItem = nullptr;
    }

    QPixmap oldPixmap = m_pixmapItem->pixmap();
    if (!oldPixmap.isNull() && oldPixmap.cacheKey() != newPixmap.cacheKey()) {
        // 设置新图（此时 boundingRect 已更新为新图尺寸）
        m_pixmapItem->setPixmap(newPixmap);
        m_pixmapItem->setOpacity(0.0);

        // 将旧图项放在新图包围盒正中央，保证淡出淡入期间两张图共享同一居中位置
        m_fadeOutItem = new QGraphicsPixmapItem(oldPixmap);
        m_fadeOutItem->setTransformationMode(Qt::SmoothTransformation);
        m_fadeOutItem->setOpacity(1.0);
        QRectF newRect = m_pixmapItem->boundingRect();
        QRectF oldRect = m_fadeOutItem->boundingRect();
        m_fadeOutItem->setPos(
            (newRect.width()  - oldRect.width())  / 2.0,
            (newRect.height() - oldRect.height()) / 2.0
        );
        m_scene->addItem(m_fadeOutItem);

        // 淡出旧图动画
        auto *fadeOutEffect = new QGraphicsOpacityEffect();
        fadeOutEffect->setOpacity(1.0);
        m_fadeOutItem->setGraphicsEffect(fadeOutEffect);

        m_fadeAnimation = new QPropertyAnimation(fadeOutEffect, "opacity", this);
        m_fadeAnimation->setDuration(250);
        m_fadeAnimation->setStartValue(1.0);
        m_fadeAnimation->setEndValue(0.0);
        m_fadeAnimation->setEasingCurve(QEasingCurve::InOutQuad);
        // 不使用 DeleteWhenStopped，手工管理生命周期

        // 淡入新图动画
        auto *fadeInEffect = new QGraphicsOpacityEffect();
        fadeInEffect->setOpacity(0.0);
        m_pixmapItem->setGraphicsEffect(fadeInEffect);

        auto *fadeInAnim = new QPropertyAnimation(fadeInEffect, "opacity", this);
        fadeInAnim->setDuration(250);
        fadeInAnim->setStartValue(0.0);
        fadeInAnim->setEndValue(1.0);
        fadeInAnim->setEasingCurve(QEasingCurve::InOutQuad);

        // 动画完成后的清理
        connect(fadeInAnim, &QPropertyAnimation::finished, this, [this]() {
            // 移除主图的 opacity effect
            m_pixmapItem->setGraphicsEffect(nullptr);
            m_pixmapItem->setOpacity(1.0);

            // 清理淡出项
            if (m_fadeOutItem) {
                m_scene->removeItem(m_fadeOutItem);
                delete m_fadeOutItem;
                m_fadeOutItem = nullptr;
            }
        });

        // 记录所有活跃动画以便清理
        m_activeAnimations.append(m_fadeAnimation);
        m_activeAnimations.append(fadeInAnim);

        m_fadeAnimation->start();
        fadeInAnim->start();
    } else {
        m_pixmapItem->setPixmap(newPixmap);
    }
}

void ImageViewer::cleanupAnimations()
{
    for (auto *anim : m_activeAnimations) {
        if (anim && anim->state() == QAbstractAnimation::Running) {
            anim->stop();
        }
        delete anim;
    }
    m_activeAnimations.clear();
    m_fadeAnimation = nullptr;

    // 清理可能残留的 graphics effects
    if (m_pixmapItem) {
        m_pixmapItem->setGraphicsEffect(nullptr);
        m_pixmapItem->setOpacity(1.0);
    }
    if (m_fadeOutItem) {
        m_scene->removeItem(m_fadeOutItem);
        delete m_fadeOutItem;
        m_fadeOutItem = nullptr;
    }
}

void ImageViewer::onAnimationFinished()
{
    // 清理
    if (m_fadeOutItem) {
        m_scene->removeItem(m_fadeOutItem);
        delete m_fadeOutItem;
        m_fadeOutItem = nullptr;
    }
}

// ═════════════════════════════════════════════════════════
//  缩放
// ═════════════════════════════════════════════════════════

void ImageViewer::zoomIn()
{
    qreal factor = 1.15;
    m_zoomLevel *= factor;
    m_view->scale(factor, factor);
    updateToolbarState();
}

void ImageViewer::zoomOut()
{
    qreal factor = 1.0 / 1.15;
    m_zoomLevel *= factor;
    m_view->scale(factor, factor);
    updateToolbarState();
}

void ImageViewer::setBackgroundColor(const QColor &color)
{
    m_view->setBackgroundBrush(color);
}

void ImageViewer::zoomToFit()
{
    // 基于当前 pixmap 实际尺寸更新场景包围盒，确保旋转/翻转后居中
    m_scene->setSceneRect(m_pixmapItem->boundingRect());
    m_view->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    m_zoomLevel = m_view->transform().m11();
    updateToolbarState();
}

void ImageViewer::zoomToOriginal()
{
    m_view->resetTransform();
    m_zoomLevel = 1.0;
    updateToolbarState();
}

// ═════════════════════════════════════════════════════════
//  旋转 / 翻转
// ═════════════════════════════════════════════════════════

void ImageViewer::rotateClockwise()
{
    m_rotation = std::fmod(m_rotation + 90.0, 360.0);
    if (m_rotation < 0) m_rotation += 360.0;
    m_hasUnsavedChanges = true;
    applyCurrentTransform(false);  // 旋转不淡入淡出
    zoomToFit();
}

void ImageViewer::rotateCounterClockwise()
{
    m_rotation = std::fmod(m_rotation - 90.0, 360.0);
    if (m_rotation < 0) m_rotation += 360.0;
    m_hasUnsavedChanges = true;
    applyCurrentTransform(false);  // 旋转不淡入淡出
    zoomToFit();
}

void ImageViewer::flipHorizontal()
{
    m_hFlipped = !m_hFlipped;
    m_hasUnsavedChanges = true;
    applyCurrentTransform(false);  // 翻转不淡入淡出
}

void ImageViewer::flipVertical()
{
    m_vFlipped = !m_vFlipped;
    m_hasUnsavedChanges = true;
    applyCurrentTransform(false);  // 翻转不淡入淡出
}

void ImageViewer::resetTransform()
{
    // 停止并清理所有动画，防止残留回调
    cleanupAnimations();

    m_rotation = 0.0;
    m_hFlipped = false;
    m_vFlipped = false;
    m_hasUnsavedChanges = false;
    m_transformedImage = m_originalImage;
    QPixmap pixmap = QPixmap::fromImage(m_originalImage);
    m_pixmapItem->setPixmap(pixmap);
    zoomToFit();
    emit statusMessage("已重置图片变换");
}

// ═════════════════════════════════════════════════════════
//  导航
// ═════════════════════════════════════════════════════════

bool ImageViewer::hasNext() const
{
    return m_currentIndex >= 0 && m_currentIndex < m_imageList.size() - 1;
}

bool ImageViewer::hasPrev() const
{
    return m_currentIndex > 0;
}

void ImageViewer::navigateNext()
{
    if (m_imageList.isEmpty()) return;

    if (m_hasUnsavedChanges && !confirmDiscardChanges())
        return;

    int next = (m_currentIndex + 1) % m_imageList.size();  // 循环
    if (next >= 0 && next < m_imageList.size()) {
        loadImage(m_imageList[next]);
    }
}

void ImageViewer::navigatePrev()
{
    if (m_imageList.isEmpty()) return;

    if (m_hasUnsavedChanges && !confirmDiscardChanges())
        return;

    int prev = m_currentIndex - 1;
    if (prev < 0) prev = m_imageList.size() - 1;  // 循环
    if (prev >= 0 && prev < m_imageList.size()) {
        loadImage(m_imageList[prev]);
    }
}

// ═════════════════════════════════════════════════════════
//  全屏
// ═════════════════════════════════════════════════════════

void ImageViewer::toggleFullScreen()
{
    emit requestFullScreen(!m_isFullScreen);
}

void ImageViewer::onAutoHideToolbar()
{
    if (m_isFullScreen && m_toolbarVisible) {
        m_toolbar->hide();
        m_toolbarVisible = false;
    }
}

bool ImageViewer::eventFilter(QObject *obj, QEvent *event)
{
    // 全屏工具栏自动显示
    if (obj == m_view->viewport() && m_isFullScreen) {
        if (event->type() == QEvent::MouseMove) {
            if (!m_toolbarVisible) {
                m_toolbar->show();
                m_toolbarVisible = true;
            }
            m_autoHideTimer->start();
        }
    }

    // 双击图片查看区域 → 切换全屏
    if (obj == m_view->viewport() && event->type() == QEvent::MouseButtonDblClick) {
        toggleFullScreen();
        return true;
    }

    // 文件夹标签双击 → 发送信号打开目录
    if (obj == m_folderLabel && event->type() == QEvent::MouseButtonDblClick) {
        if (!m_currentPath.isEmpty()) {
            QFileInfo fi(m_currentPath);
            emit folderOpenRequested(fi.absolutePath());
        }
        return true;
    }

    return QWidget::eventFilter(obj, event);
}

// ═════════════════════════════════════════════════════════
//  保存
// ═════════════════════════════════════════════════════════

void ImageViewer::saveCurrentImage()
{
    if (m_currentPath.isEmpty()) return;

    if (m_hasUnsavedChanges) {
        if (m_transformedImage.save(m_currentPath)) {
            m_originalImage = m_transformedImage;
            m_hasUnsavedChanges = false;
            emit statusMessage("已保存: " + QFileInfo(m_currentPath).fileName());
        } else {
            QMessageBox::warning(this, "保存失败",
                "无法保存图片到:\n" + m_currentPath);
        }
    }
}

void ImageViewer::saveCurrentImageAs()
{
    if (m_currentPath.isEmpty()) return;

    QString savePath = QFileDialog::getSaveFileName(
        this, "另存为...",
        QFileInfo(m_currentPath).absolutePath() + "/" +
        QFileInfo(m_currentPath).completeBaseName() + "_modified.png",
        "Images (*.png *.jpg *.jpeg *.bmp *.webp *.tiff)");

    if (savePath.isEmpty()) return;

    QImage toSave = m_hasUnsavedChanges ? m_transformedImage : m_originalImage;
    if (toSave.save(savePath)) {
        emit statusMessage("已另存为: " + QFileInfo(savePath).fileName());
    } else {
        QMessageBox::warning(this, "保存失败",
            "无法保存图片到:\n" + savePath);
    }
}

bool ImageViewer::confirmDiscardChanges()
{
    if (!m_hasUnsavedChanges) return true;

    QMessageBox::StandardButton btn = QMessageBox::question(
        this, "未保存的更改",
        "当前图片有未保存的更改，是否放弃？",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    return btn == QMessageBox::Yes;
}

void ImageViewer::updateToolbarState()
{
    m_prevAction->setEnabled(hasPrev() || m_imageList.size() > 1);
    m_nextAction->setEnabled(hasNext() || m_imageList.size() > 1);
}

void ImageViewer::refreshIcons()
{
    m_prevAction->setIcon(ThemeManager::themedIcon("prev"));
    m_nextAction->setIcon(ThemeManager::themedIcon("next"));
    m_zoomInAction->setIcon(ThemeManager::themedIcon("zoom_in"));
    m_zoomOutAction->setIcon(ThemeManager::themedIcon("zoom_out"));
    m_fitAction->setIcon(ThemeManager::themedIcon("fit"));
    m_rotCwAction->setIcon(ThemeManager::themedIcon("rotate_cw"));
    m_rotCcwAction->setIcon(ThemeManager::themedIcon("rotate_ccw"));
    m_flipHAction->setIcon(ThemeManager::themedIcon("flip_h"));
    m_flipVAction->setIcon(ThemeManager::themedIcon("flip_v"));
    m_resetAction->setIcon(ThemeManager::themedIcon("reset"));
    m_fullScreenAction->setIcon(ThemeManager::themedIcon("fullscreen"));
    m_saveAction->setIcon(ThemeManager::themedIcon("save"));
    m_saveAsAction->setIcon(ThemeManager::themedIcon("save_as"));
}

// ═════════════════════════════════════════════════════════
//  事件处理
// ═════════════════════════════════════════════════════════

void ImageViewer::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        // Ctrl + 滚轮：缩放
        if (event->angleDelta().y() > 0) {
            zoomIn();
        } else {
            zoomOut();
        }
        event->accept();
        return;
    }

    // 普通滚轮：滚动内容。上滚 = 上移；下滚 = 下移；Shift+滚轮 = 左右滚动
    QScrollBar *vBar = m_view->verticalScrollBar();
    QScrollBar *hBar = m_view->horizontalScrollBar();
    int delta = event->angleDelta().y();

    if (event->modifiers() & Qt::ShiftModifier) {
        // Shift + 滚轮：水平滚动
        hBar->setValue(hBar->value() - delta);
    } else {
        // 普通滚轮：垂直滚动
        vBar->setValue(vBar->value() - delta);
    }
    event->accept();
}

void ImageViewer::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_A:
        navigatePrev();
        break;
    case Qt::Key_Right:
    case Qt::Key_D:
        navigateNext();
        break;
    case Qt::Key_F11:
        toggleFullScreen();
        break;
    case Qt::Key_Escape:
        if (m_isFullScreen) {
            toggleFullScreen();
        }
        break;
    case Qt::Key_F:
        zoomToFit();
        break;
    case Qt::Key_0:
        zoomToOriginal();
        break;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        zoomIn();
        break;
    case Qt::Key_Minus:
        zoomOut();
        break;
    case Qt::Key_R:
        if (event->modifiers() & Qt::ControlModifier) {
            resetTransform();
        } else {
            rotateClockwise();
        }
        break;
    case Qt::Key_L:
        if (event->modifiers() & Qt::ControlModifier) {
            rotateCounterClockwise();
        }
        break;
    default:
        QWidget::keyPressEvent(event);
        break;
    }
}

void ImageViewer::keyReleaseEvent(QKeyEvent *event)
{
    QWidget::keyReleaseEvent(event);
}

void ImageViewer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    // 适应窗口时重新适配
    if (m_zoomLevel < 0.01) {  // 在 fit 状态下
        zoomToFit();
    }
}
