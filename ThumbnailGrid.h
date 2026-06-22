/**
 * WindyPics - ThumbnailGrid.h
 * 缩略图网格视图：QListView + 自定义 Model + 异步加载
 *
 * 职责：
 * - 以自适应网格布局显示缩略图
 * - 异步生成缩略图，不阻塞 UI
 * - 支持 Ctrl+滚轮调整网格大小
 * - 支持排序（名称/日期/大小）
 * - 支持多选、全选、反选
 * - 提供上下文菜单
 */

#pragma once

#include <QWidget>
#include <QListView>
#include <QAbstractListModel>
#include <QStyledItemDelegate>
#include <QStringList>
#include <QPixmap>
#include <QSlider>
#include <QLabel>
#include <QComboBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QThread>
#include <QTimer>
#include <QMutex>
#include <QHash>
#include <QCache>
#include <QFileInfo>
#include <QProgressBar>
#include "SettingsDialog.h"  // for ComboEdit

// 自定义数据角色
static constexpr int ThumbnailItemTypeRole = Qt::UserRole + 1;

#include <memory>
#include <atomic>

// ─────────────────────────────────────────────────────────
//  缩略图数据模型
// ─────────────────────────────────────────────────────────

enum class ThumbnailSortOrder {
    ByName,
    ByDate,
    BySize
};

enum class ThumbnailItemType {
    Image,
    Folder
};

/**
 * ThumbnailListModel - 图片文件列表数据模型
 *
 * 存储图片文件路径列表，按规格排序
 */
class ThumbnailListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit ThumbnailListModel(QObject *parent = nullptr);

    // ── QAbstractListModel 接口 ─────────────────────────
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    // ── 数据管理 ────────────────────────────────────────
    void setImagePaths(const QStringList &paths);
    void setEntries(const QStringList &imagePaths, const QStringList &folderPaths);
    void setHasParentDir(bool has);
    QStringList imagePaths() const { return m_paths; }
    QStringList folderPaths() const { return m_folderPaths; }
    QString filePathAt(int row) const;
    int indexOf(const QString &filePath) const;
    ThumbnailItemType itemType(int row) const;
    bool isFolder(int row) const;

    /// 静默存储缩略图（不发 dataChanged 以避免 QListView 索引混乱）
    void setThumbnailNoSignal(const QString &filePath, const QPixmap &pixmap);
    /// 完全重置模型通知视图重建所有内部索引
    void signalFullReset();
    void clearThumbnails();

    /// 排序
    void setSortOrder(ThumbnailSortOrder order);

    /// 获取文件信息
    QString fileName(int row) const;
    qint64  fileSize(int row) const;
    QDateTime fileDate(int row) const;

signals:
    void imagePathsChanged(const QStringList &paths);

private:
    void sortInternal();

    QStringList m_paths;
    QStringList m_folderPaths;        // subdirectory entries
    bool m_hasParentDir = false;      // 第一项是否为上级目录
    QHash<QString, QPixmap> m_thumbnails;  // key = file path
    QHash<int, QFileInfo> m_fileInfos;
    ThumbnailSortOrder m_sortOrder = ThumbnailSortOrder::ByName;
    QMutex m_mutex;
};


// ─────────────────────────────────────────────────────────
//  缩略图代理（自定义绘制）
// ─────────────────────────────────────────────────────────

/**
 * ThumbnailDelegate - 自绘缩略图项
 *
 * 功能：
 * - 圆角缩略图绘制
 * - 选中时主题色光晕
 * - 文件名下方显示
 * - 悬停高亮
 */
class ThumbnailDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit ThumbnailDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    /// 设置缩略图单元格大小
    void setCellSize(int size) { m_cellSize = size; }
    int cellSize() const { return m_cellSize; }

private:
    int m_cellSize = 160;
};


// ─────────────────────────────────────────────────────────
//  缩略图网格面板
// ─────────────────────────────────────────────────────────

/**
 * ThumbnailGrid - 缩略图网格主控件
 *
 * 组合 QListView + 自定义 Model + 排序控件 + 大小滑块
 * 管理后台缩略图生成线程
 */
class ThumbnailGrid : public QWidget
{
    Q_OBJECT

public:
    explicit ThumbnailGrid(QWidget *parent = nullptr);
    ~ThumbnailGrid() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

public:
    /// 加载指定目录下的所有图片
    void loadFolder(const QString &folderPath);

    /// 获取当前选中的图片路径列表
    QStringList selectedImages() const;

    /// 全选 / 反选
    void selectAll();
    void invertSelection();

    /// 设置缩略图大小
    void setThumbnailSize(int size);

    /// 获取当前所有图片路径
    QStringList allImagePaths() const { return m_model->imagePaths(); }

    /// 获取当前文件夹路径
    QString currentFolder() const { return m_currentFolder; }

signals:
    /// 双击/回车：进入图片查看模式
    void imageActivated(const QString &filePath);

    /// 双击文件夹：导航进入子文件夹
    void folderActivated(const QString &folderPath);

    /// 双击空白区域：切换全屏
    void emptyAreaDoubleClicked();

    /// 选中状态改变
    void selectionChanged(const QStringList &selected);

    /// 状态栏信息
    void statusMessage(const QString &msg);

    /// 文件夹扫描完成
    void folderLoaded(const QString &folderPath, int imageCount);

private slots:
    void onItemActivated(const QModelIndex &index);
    void onSelectionChanged();
    void onSortChanged(int index);
    void onSliderChanged(int value);
    void onThrottledLoad();
    void onThumbnailReady(const QString &path, const QPixmap &thumb);
    void onContextMenu(const QPoint &pos);

private:
    void setupUi();
    void startAsyncLoad(const QStringList &paths);
    void stopAsyncLoad();

    // ── UI 组件 ─────────────────────────────────────────
    QVBoxLayout     *m_layout;
    QHBoxLayout     *m_toolbar;
    QLabel          *m_folderLabel;
    QLabel          *m_countLabel;
    QSlider         *m_sizeSlider;
    ComboEdit       *m_sortCombo;
    QListView       *m_listView;
    QProgressBar    *m_progressBar;
    ThumbnailListModel *m_model;
    ThumbnailDelegate   *m_delegate;

    // ── 后台加载 ────────────────────────────────────────
    QTimer          *m_throttleTimer;
    QStringList      m_pendingPaths;
    QString          m_currentFolder;
    std::atomic<bool> m_loading{false};
    int              m_loadIndex = 0;
    int              m_loadGeneration = 0;  // 防陈旧回调

    // ── 后台线程 ────────────────────────────────────────
    QThread         *m_workerThread = nullptr;
};
