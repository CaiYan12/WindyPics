/**
 * WindyPics - ThumbnailGrid.cpp
 * 缩略图网格视图实现
 */

#include "ThumbnailGrid.h"
#include "Utils/ImageUtils.h"
#include "LogManager.h"
#include "ThemeManager.h"

#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QMenu>
#include <QAction>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QApplication>
#include <QMimeData>
#include <QUrl>
#include <QStyle>
#include <QDebug>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QQueue>

// ═════════════════════════════════════════════════════════
//  ThumbnailListModel
// ═════════════════════════════════════════════════════════

ThumbnailListModel::ThumbnailListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ThumbnailListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_folderPaths.size() + m_paths.size();
}

QVariant ThumbnailListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount())
        return QVariant();

    int row = index.row();

    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole: {
        // folders first
        if (row < m_folderPaths.size()) {
            if (m_hasParentDir && row == 0)
                return QString("..");
            return QDir(m_folderPaths[row]).dirName();
        }
        int imgIdx = row - m_folderPaths.size();
        if (imgIdx >= 0 && imgIdx < m_paths.size()) {
            QFileInfo info(m_paths[imgIdx]);
            return QString("%1\n%2")
                .arg(info.fileName())
                .arg(ImageUtils::formatFileSize(info.size()));
        }
        return QVariant();
    }
    case Qt::DecorationRole: {
        if (row < m_folderPaths.size()) {
            if (m_hasParentDir && row == 0)
                return ThemeManager::themedIcon("parent_dir");
            return ThemeManager::themedIcon("folder");
        }
        int imgIdx = row - m_folderPaths.size();
        if (imgIdx >= 0 && imgIdx < m_paths.size()) {
            QString path = m_paths[imgIdx];
            if (m_thumbnails.contains(path))
                return m_thumbnails[path];
            return QApplication::style()->standardIcon(QStyle::SP_FileIcon);
        }
        return QVariant();
    }
    case Qt::UserRole:
        if (row < m_folderPaths.size())
            return m_folderPaths[row];
        else {
            int imgIdx = row - m_folderPaths.size();
            if (imgIdx >= 0 && imgIdx < m_paths.size())
                return m_paths[imgIdx];
        }
        return QVariant();
    case ThumbnailItemTypeRole:
        if (row < m_folderPaths.size())
            return static_cast<int>(ThumbnailItemType::Folder);
        return static_cast<int>(ThumbnailItemType::Image);
    default:
        break;
    }

    return QVariant();
}

Qt::ItemFlags ThumbnailListModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags defaultFlags = QAbstractListModel::flags(index);
    if (index.isValid())
        return defaultFlags | Qt::ItemIsDragEnabled;
    return defaultFlags;
}

void ThumbnailListModel::setImagePaths(const QStringList &paths)
{
    QMutexLocker locker(&m_mutex);
    beginResetModel();
    m_paths = paths;
    m_folderPaths.clear();
    m_thumbnails.clear();
    m_fileInfos.clear();

    for (int i = 0; i < m_paths.size(); ++i) {
        m_fileInfos[i] = QFileInfo(m_paths[i]);
    }

    sortInternal();
    endResetModel();

    emit imagePathsChanged(m_paths);
}

void ThumbnailListModel::setEntries(const QStringList &imagePaths, const QStringList &folderPaths)
{
    QMutexLocker locker(&m_mutex);
    beginResetModel();
    m_paths = imagePaths;
    m_folderPaths = folderPaths;
    m_thumbnails.clear();
    m_fileInfos.clear();

    for (int i = 0; i < m_paths.size(); ++i) {
        m_fileInfos[i] = QFileInfo(m_paths[i]);
    }

    sortInternal();
    endResetModel();

    emit imagePathsChanged(m_paths);
}

void ThumbnailListModel::setHasParentDir(bool has)
{
    m_hasParentDir = has;
}

QString ThumbnailListModel::filePathAt(int row) const
{
    if (row < 0 || row >= rowCount())
        return QString();
    if (row < m_folderPaths.size())
        return m_folderPaths[row];
    int imgIdx = row - m_folderPaths.size();
    if (imgIdx >= 0 && imgIdx < m_paths.size())
        return m_paths[imgIdx];
    return QString();
}

ThumbnailItemType ThumbnailListModel::itemType(int row) const
{
    if (row < m_folderPaths.size())
        return ThumbnailItemType::Folder;
    return ThumbnailItemType::Image;
}

bool ThumbnailListModel::isFolder(int row) const
{
    return row < m_folderPaths.size();
}

int ThumbnailListModel::indexOf(const QString &filePath) const
{
    return m_paths.indexOf(filePath);
}

void ThumbnailListModel::setThumbnailNoSignal(const QString &filePath, const QPixmap &pixmap)
{
    QMutexLocker locker(&m_mutex);
    m_thumbnails[filePath] = pixmap;
    // 不发射任何信号——由 signalFullReset() 统一通知视图
}

void ThumbnailListModel::signalFullReset()
{
    beginResetModel();
    endResetModel();
}

void ThumbnailGrid::onThumbnailReady(const QString &path, const QPixmap &thumb)
{
    if (!thumb.isNull()) {
        m_model->setThumbnailNoSignal(path, thumb);
    }
    // 更新进度条
    int current = m_progressBar->value() + 1;
    m_progressBar->setValue(current);
}

void ThumbnailListModel::clearThumbnails()
{
    QMutexLocker locker(&m_mutex);
    m_thumbnails.clear();
}

void ThumbnailListModel::setSortOrder(ThumbnailSortOrder order)
{
    if (m_sortOrder == order) return;
    m_sortOrder = order;
    beginResetModel();
    sortInternal();
    endResetModel();
}

QString ThumbnailListModel::fileName(int row) const
{
    return m_fileInfos.value(row).fileName();
}

qint64 ThumbnailListModel::fileSize(int row) const
{
    return m_fileInfos.value(row).size();
}

QDateTime ThumbnailListModel::fileDate(int row) const
{
    return m_fileInfos.value(row).lastModified();
}

void ThumbnailListModel::sortInternal()
{
    switch (m_sortOrder) {
    case ThumbnailSortOrder::ByName:
        std::sort(m_paths.begin(), m_paths.end(),
                  [](const QString &a, const QString &b) {
                      return QFileInfo(a).fileName().compare(
                          QFileInfo(b).fileName(), Qt::CaseInsensitive) < 0;
                  });
        break;

    case ThumbnailSortOrder::ByDate:
        std::sort(m_paths.begin(), m_paths.end(),
                  [](const QString &a, const QString &b) {
                      return QFileInfo(a).lastModified() > QFileInfo(b).lastModified();
                  });
        break;

    case ThumbnailSortOrder::BySize:
        std::sort(m_paths.begin(), m_paths.end(),
                  [](const QString &a, const QString &b) {
                      return QFileInfo(a).size() > QFileInfo(b).size();
                  });
        break;
    }
}


// ═════════════════════════════════════════════════════════
//  ThumbnailDelegate
// ═════════════════════════════════════════════════════════

ThumbnailDelegate::ThumbnailDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void ThumbnailDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    bool isSelected = option.state & QStyle::State_Selected;
    bool isHovering = option.state & QStyle::State_MouseOver;

    QRect rect = option.rect.adjusted(4, 4, -4, -4);
    int imgSize = m_cellSize - 40;  // 留出文件名空间
    QRect imgRect(rect.x() + (rect.width() - imgSize) / 2,
                  rect.y() + 4, imgSize, imgSize);

    // ── 选中光晕 ────────────────────────────────────────
    if (isSelected) {
        painter->save();
        QColor glowColor("#4FA0E8");
        glowColor.setAlpha(60);
        painter->setPen(Qt::NoPen);
        painter->setBrush(glowColor);
        QRect glowRect = imgRect.adjusted(-3, -3, 3, 3);
        painter->drawRoundedRect(glowRect, 8, 8);
        painter->restore();
    }

    // ── 悬停高亮 ────────────────────────────────────────
    if (isHovering && !isSelected) {
        painter->save();
        QColor hoverColor("#FFFFFF");
        hoverColor.setAlpha(20);
        painter->setPen(Qt::NoPen);
        painter->setBrush(hoverColor);
        painter->drawRoundedRect(imgRect.adjusted(-1, -1, 1, 1), 6, 6);
        painter->restore();
    }

    // ── 绘制缩略图 ──────────────────────────────────────
    QVariant decoration = index.data(Qt::DecorationRole);
    QRect drawRect = imgRect;

    // 检查是否为文件夹
    bool isFolderItem = (index.data(ThumbnailItemTypeRole).toInt()
                         == static_cast<int>(ThumbnailItemType::Folder));

    if (isFolderItem && decoration.canConvert<QIcon>()) {
        QIcon icon = decoration.value<QIcon>();
        if (!icon.isNull()) {
            int iconSize = qMin(imgRect.width(), imgRect.height()) - 16;
            QRect iconRect(imgRect.x() + (imgRect.width() - iconSize) / 2,
                          imgRect.y() + (imgRect.height() - iconSize) / 2 - 4,
                          iconSize, iconSize);
            icon.paint(painter, iconRect);

            // 文件名文本已在下方统一绘制
            QString name = index.data(Qt::DisplayRole).toString();
            QRect textRect(rect.x(), imgRect.bottom() + 2, rect.width(), 18);
            painter->setPen(isSelected ? QColor("#4FA0E8")
                : option.palette.color(QPalette::Text));
            painter->setFont(QFont("Segoe UI", 10));
            painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop, name);

            if (isHovering && !isSelected) {
                painter->setPen(QPen(QColor(79, 160, 232, 80), 1));
                painter->setBrush(Qt::NoBrush);
                painter->drawRoundedRect(QRectF(iconRect).adjusted(-4, -4, 4, 4), 8, 8);
            }
            painter->restore();
            return;
        }
    }

    QPixmap pixmap = decoration.value<QPixmap>();

    if (!pixmap.isNull()) {
        // 居中适配
        QPixmap scaled = pixmap.scaled(imgRect.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        drawRect = QRect(
            imgRect.x() + (imgRect.width() - scaled.width()) / 2,
            imgRect.y() + (imgRect.height() - scaled.height()) / 2,
            scaled.width(), scaled.height());

        // 圆角裁剪
        QPainterPath path;
        path.addRoundedRect(QRectF(drawRect), 6, 6);
        painter->setClipPath(path);
        painter->drawPixmap(drawRect, scaled);
        painter->setClipping(false);

        // 边框
        painter->setPen(QPen(QColor(255, 255, 255, 30), 1));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(QRectF(drawRect).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    } else {
        // 占位：尝试绘制装饰角色中的图标（SP_FileIcon），否则用半透明方块
        if (decoration.canConvert<QIcon>()) {
            QIcon icon = decoration.value<QIcon>();
            if (!icon.isNull()) {
                icon.paint(painter, drawRect.adjusted(imgSize / 4, imgSize / 4,
                                                      -imgSize / 4, -imgSize / 4));
            }
        } else {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 255, 255, 15));
            painter->drawRoundedRect(QRectF(drawRect), 6, 6);
        }
    }

    // ── 文件名 ──────────────────────────────────────────
    QString fileName = QFileInfo(index.data(Qt::UserRole).toString()).fileName();
    if (fileName.length() > 20)
        fileName = fileName.left(18) + "...";

    QRect textRect(rect.x(), imgRect.bottom() + 6, rect.width(), 24);
    painter->setPen(isSelected ? QColor("#4FA0E8")
        : option.palette.color(QPalette::Text));
    QFont font = painter->font();
    font.setPixelSize(11);
    painter->setFont(font);
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, fileName);

    painter->restore();
}

QSize ThumbnailDelegate::sizeHint(const QStyleOptionViewItem &option,
                                   const QModelIndex &index) const
{
    Q_UNUSED(option)
    Q_UNUSED(index)
    return QSize(m_cellSize, m_cellSize);
}


// ═════════════════════════════════════════════════════════
//  ThumbnailGrid
// ═════════════════════════════════════════════════════════

ThumbnailGrid::ThumbnailGrid(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    // 节流定时器：每 50ms 处理一批缩略图
    m_throttleTimer = new QTimer(this);
    m_throttleTimer->setInterval(16);  // ~60fps
    m_throttleTimer->setSingleShot(false);
    connect(m_throttleTimer, &QTimer::timeout,
            this, &ThumbnailGrid::onThrottledLoad);
}

ThumbnailGrid::~ThumbnailGrid()
{
    stopAsyncLoad();
}

void ThumbnailGrid::setupUi()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(4, 4, 4, 4);
    m_layout->setSpacing(4);

    // ── 工具栏 ──────────────────────────────────────────
    m_toolbar = new QHBoxLayout();

    m_folderLabel = new QLabel("未打开文件夹", this);
    m_folderLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_folderLabel->setStyleSheet("font-weight: bold; font-size: 13px; padding: 4px;");

    m_countLabel = new QLabel("0 张图片", this);
    m_countLabel->setStyleSheet("color: #888; padding: 4px;");

    m_sortCombo = new ComboEdit(this);
    m_sortCombo->addItem("按名称");
    m_sortCombo->addItem("按日期");
    m_sortCombo->addItem("按大小");
    m_sortCombo->setFixedWidth(100);

    auto *sizeLabel = new QLabel("大小:", this);
    m_sizeSlider = new QSlider(Qt::Horizontal, this);
    m_sizeSlider->setRange(80, 300);
    m_sizeSlider->setValue(160);
    m_sizeSlider->setFixedWidth(120);
    m_sizeSlider->setToolTip("缩略图大小 (Ctrl+滚轮也可调整)");

    m_toolbar->addWidget(m_folderLabel);
    m_toolbar->addStretch();
    m_toolbar->addWidget(m_countLabel);
    m_toolbar->addWidget(sizeLabel);
    m_toolbar->addWidget(m_sizeSlider);
    m_toolbar->addWidget(m_sortCombo);

    m_layout->addLayout(m_toolbar);

    // ── 进度条（加载缩略图时可见，极窄）──────────────────
    m_progressBar = new QProgressBar(this);
    m_progressBar->setMaximumHeight(3);
    m_progressBar->setTextVisible(false);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->hide();
    m_layout->addWidget(m_progressBar);

    // ── 缩略图列表视图 ──────────────────────────────────
    m_listView = new QListView(this);
    m_listView->setViewMode(QListView::IconMode);
    m_listView->setIconSize(QSize(120, 120));
    m_listView->setGridSize(QSize(160, 160));
    m_listView->setResizeMode(QListView::Adjust);
    m_listView->setMovement(QListView::Static);
    m_listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_listView->setWrapping(true);
    m_listView->setSpacing(4);
    m_listView->setUniformItemSizes(true);
    m_listView->setDragEnabled(true);
    m_listView->setAcceptDrops(true);
    m_listView->setDropIndicatorShown(true);
    m_listView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_listView->setFrameShape(QFrame::NoFrame);
    m_listView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    m_model = new ThumbnailListModel(this);
    m_delegate = new ThumbnailDelegate(this);

    m_listView->setModel(m_model);
    m_listView->setItemDelegate(m_delegate);

    m_layout->addWidget(m_listView);

    // ── 信号连接 ────────────────────────────────────────
    connect(m_listView, &QListView::activated,
            this, &ThumbnailGrid::onItemActivated);
    connect(m_listView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &ThumbnailGrid::onSelectionChanged);
    connect(m_sortCombo, &ComboEdit::currentIndexChanged,
            this, &ThumbnailGrid::onSortChanged);
    connect(m_sizeSlider, &QSlider::valueChanged,
            this, &ThumbnailGrid::onSliderChanged);
    connect(m_listView, &QListView::customContextMenuRequested,
            this, &ThumbnailGrid::onContextMenu);

    // 监听 viewport 双击空白区 → 切换全屏
    m_listView->viewport()->installEventFilter(this);
}

// ─────────────────────────────────────────────────────────
//  文件夹加载
// ─────────────────────────────────────────────────────────

void ThumbnailGrid::loadFolder(const QString &folderPath)
{
    m_currentFolder = folderPath;
    m_loadIndex = 0;

    QDir dir(folderPath);
    if (!dir.exists()) return;

    // 收集图片文件
    QStringList nameFilters = ImageUtils::supportedFormats();
    QStringList imageFiles;
    QStringList subFolders;

    QDirIterator it(folderPath, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::NoIteratorFlags);
    while (it.hasNext()) {
        it.next();
        QFileInfo info = it.fileInfo();
        if (info.isDir()) {
            subFolders.append(info.absoluteFilePath());
        } else {
            // 检查是否为支持的图片格式
            QString suffix = info.suffix().toLower();
            if (nameFilters.contains("*." + suffix))
                imageFiles.append(info.absoluteFilePath());
        }
    }

    // 子文件夹按名称排序
    subFolders.sort(Qt::CaseInsensitive);

    // 如果不是根目录，在前面插入上级目录项
    bool hasParent = false;
    QDir parentDir(folderPath);
    if (parentDir.cdUp()) {
        subFolders.prepend(parentDir.absolutePath());
        hasParent = true;
    }

    m_model->setHasParentDir(hasParent);
    m_model->setEntries(imageFiles, subFolders);

    LogManager::instance().debug("ThumbnailGrid",
        QString("Model: %1 images, %2 folders, %3 total rows")
            .arg(imageFiles.size()).arg(subFolders.size())
            .arg(m_model->rowCount()));

    QString folderName = QDir(folderPath).dirName();
    m_folderLabel->setText(folderName);
    m_countLabel->setText(QString("%1 张图片 + %2 个文件夹")
        .arg(imageFiles.size()).arg(subFolders.size()));

    LogManager::instance().info("ThumbnailGrid",
        QString("Loaded '%1' - %2 images, %3 folders")
            .arg(folderPath).arg(imageFiles.size()).arg(subFolders.size()));

    emit statusMessage(QString("已加载 %1 张图片, %2 个文件夹")
        .arg(imageFiles.size()).arg(subFolders.size()));
    emit folderLoaded(folderPath, imageFiles.size());

    // 异步加载缩略图（不阻塞 UI）
    stopAsyncLoad();
    m_model->clearThumbnails();
    if (!imageFiles.isEmpty()) {
        startAsyncLoad(imageFiles);
    }
}

void ThumbnailGrid::startAsyncLoad(const QStringList &paths)
{
    m_loading.store(true);
    m_pendingPaths = paths;
    m_loadIndex = 0;
    m_loadGeneration++;  // 此批次的下标，防止陈旧回调

    // 显示进度条
    m_progressBar->setRange(0, paths.size());
    m_progressBar->setValue(0);
    m_progressBar->show();

    if (!m_throttleTimer->isActive()) {
        m_throttleTimer->start();
    }
}

void ThumbnailGrid::stopAsyncLoad()
{
    m_loading.store(false);
    if (m_throttleTimer->isActive()) {
        m_throttleTimer->stop();
    }
    m_pendingPaths.clear();
    m_progressBar->hide();
}

void ThumbnailGrid::onThrottledLoad()
{
    if (!m_loading.load() || m_pendingPaths.isEmpty())
        return;

    int processed = 0;
    int batchSize = m_pendingPaths.size();
    m_loadIndex = qMin(m_loadIndex, batchSize - 1);

    while (m_loadIndex < batchSize && processed < 4) {
        QString path = m_pendingPaths[m_loadIndex];
        QSize thumbSize(m_delegate->cellSize() - 40, m_delegate->cellSize() - 40);

        // 异步生成缩略图，不阻塞 UI
        (void)QtConcurrent::run([this, path, thumbSize]() {
            QPixmap thumb = ImageUtils::generateThumbnail(path, thumbSize);
            QMetaObject::invokeMethod(this, [this, path, thumb]() {
                onThumbnailReady(path, thumb);
            }, Qt::QueuedConnection);
        });

        ++m_loadIndex;
        ++processed;
    }

    if (m_loadIndex >= batchSize) {
        m_throttleTimer->stop();
        m_loading.store(false);

        // 所有缩略图任务已分发，延迟完全重置 model
        int gen = m_loadGeneration;  // 捕获当前批次下标
        QTimer::singleShot(100, this, [this, gen]() {
            if (gen != m_loadGeneration)
                return;  // 批次已过期，跳过重置
            m_model->signalFullReset();
            m_listView->viewport()->update();
            m_progressBar->hide();
            LogManager::instance().debug("ThumbnailGrid",
                QString("All %1 thumbnails dispatched").arg(m_pendingPaths.size()));
            emit statusMessage(QString("%1 张缩略图加载完成").arg(m_pendingPaths.size()));
        });
    }
}

// ─────────────────────────────────────────────────────────
//  选择管理
// ─────────────────────────────────────────────────────────

QStringList ThumbnailGrid::selectedImages() const
{
    QStringList paths;
    QModelIndexList indexes = m_listView->selectionModel()->selectedIndexes();
    for (const QModelIndex &idx : indexes) {
        paths.append(m_model->filePathAt(idx.row()));
    }
    return paths;
}

void ThumbnailGrid::selectAll()
{
    m_listView->selectAll();
}

void ThumbnailGrid::invertSelection()
{
    QItemSelectionModel *selModel = m_listView->selectionModel();
    QItemSelection toggled;
    int total = m_model->rowCount();

    for (int i = 0; i < total; ++i) {
        QModelIndex idx = m_model->index(i, 0);
        if (!selModel->isSelected(idx)) {
            toggled.select(idx, idx);
        }
    }

    selModel->select(toggled, QItemSelectionModel::ClearAndSelect);
}

void ThumbnailGrid::setThumbnailSize(int size)
{
    m_sizeSlider->setValue(size);
}

// ─────────────────────────────────────────────────────────
//  槽函数
// ─────────────────────────────────────────────────────────

void ThumbnailGrid::onItemActivated(const QModelIndex &index)
{
    if (!index.isValid()) return;

    if (m_model->isFolder(index.row())) {
        QString path = m_model->filePathAt(index.row());
        if (!path.isEmpty())
            emit folderActivated(path);
    } else {
        QString path = m_model->filePathAt(index.row());
        if (!path.isEmpty())
            emit imageActivated(path);
    }
}

void ThumbnailGrid::onSelectionChanged()
{
    QStringList selected = selectedImages();
    emit selectionChanged(selected);

    if (!selected.isEmpty()) {
        emit statusMessage(QString("已选中 %1 张图片").arg(selected.size()));
    }
}

void ThumbnailGrid::onSortChanged(int index)
{
    ThumbnailSortOrder order = static_cast<ThumbnailSortOrder>(index);
    m_model->setSortOrder(order);

    // 重新加载缩略图
    QStringList paths = m_model->imagePaths();
    stopAsyncLoad();
    m_model->clearThumbnails();
    if (!paths.isEmpty()) {
        startAsyncLoad(paths);
    }
}

void ThumbnailGrid::onSliderChanged(int value)
{
    m_delegate->setCellSize(value);
    m_listView->setGridSize(QSize(value, value));
    m_listView->setIconSize(QSize(value - 50, value - 50));

    // 重新生成缩略图（因为尺寸变了）
    QStringList paths = m_model->imagePaths();
    stopAsyncLoad();
    m_model->clearThumbnails();
    if (!paths.isEmpty()) {
        startAsyncLoad(paths);
    }
}

void ThumbnailGrid::onContextMenu(const QPoint &pos)
{
    QModelIndex index = m_listView->indexAt(pos);

    QMenu menu(this);
    menu.setStyleSheet(m_listView->styleSheet());

    QAction *openAction = menu.addAction(
        style()->standardIcon(QStyle::SP_DialogOpenButton), "打开查看");

    menu.addSeparator();

    QAction *selectAllAction = menu.addAction("全选");
    QAction *invertAction = menu.addAction("反选");

    QAction *action = menu.exec(m_listView->viewport()->mapToGlobal(pos));

    if (action == openAction && index.isValid()) {
        emit imageActivated(m_model->filePathAt(index.row()));
    } else if (action == selectAllAction) {
        selectAll();
    } else if (action == invertAction) {
        invertSelection();
    }
}

bool ThumbnailGrid::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_listView->viewport() && event->type() == QEvent::MouseButtonDblClick) {
        auto *me = static_cast<QMouseEvent *>(event);
        QModelIndex idx = m_listView->indexAt(me->pos());
        if (!idx.isValid()) {
            emit emptyAreaDoubleClicked();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
