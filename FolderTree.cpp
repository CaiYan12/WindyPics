/**
 * WindyPics - FolderTree.cpp
 * 文件夹树面板实现
 */

#include "FolderTree.h"
#include "Utils/ImageUtils.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QDir>
#include <QDirIterator>
#include <QStyle>
#include <QApplication>
#include <QDebug>

// ═════════════════════════════════════════════════════════
//  FolderFilterProxyModel
// ═════════════════════════════════════════════════════════

FolderFilterProxyModel::FolderFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

bool FolderFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    QFileSystemModel *fsModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (!fsModel)
        return true;

    QModelIndex index = fsModel->index(sourceRow, 0, sourceParent);
    QFileInfo info = fsModel->fileInfo(index);

    // 只显示目录
    return info.isDir();
}

// ═════════════════════════════════════════════════════════
//  ImageCountFileSystemModel
// ═════════════════════════════════════════════════════════

ImageCountFileSystemModel::ImageCountFileSystemModel(QObject *parent)
    : QFileSystemModel(parent)
{
    // 只显示目录
    setFilter(QDir::AllDirs | QDir::NoDotAndDotDot);
    setNameFilterDisables(false);
}

QVariant ImageCountFileSystemModel::data(const QModelIndex &index, int role) const
{
    // 自定义 ToolTip 显示图片数量
    if (role == Qt::ToolTipRole) {
        QString dirPath = filePath(index);
        int count = imageCount(dirPath);
        if (count > 0) {
            return QString("%1\n包含 %2 张图片")
                .arg(fileName(index))
                .arg(count);
        }
    }

    return QFileSystemModel::data(index, role);
}

void ImageCountFileSystemModel::updateImageCount(const QString &dirPath, int count)
{
    m_imageCounts[dirPath] = count;
}

int ImageCountFileSystemModel::imageCount(const QString &dirPath) const
{
    return m_imageCounts.value(dirPath, 0);
}

// ═════════════════════════════════════════════════════════
//  FolderTree
// ═════════════════════════════════════════════════════════

FolderTree::FolderTree(QWidget *parent)
    : QWidget(parent)
    , m_layout(nullptr)
    , m_pathEdit(nullptr)
    , m_browseBtn(nullptr)
    , m_refreshBtn(nullptr)
    , m_treeView(nullptr)
    , m_model(nullptr)
    , m_proxyModel(nullptr)
{
    setupUi();
}

void FolderTree::setupUi()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(6, 6, 6, 6);
    m_layout->setSpacing(4);

    // ── 路径栏 ──────────────────────────────────────────
    auto *pathLayout = new QHBoxLayout();
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setPlaceholderText("输入文件夹路径...");
    m_pathEdit->setReadOnly(true);
    m_pathEdit->setCursorPosition(0);

    m_browseBtn = new QPushButton(this);
    m_browseBtn->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    m_browseBtn->setToolTip("选择文件夹");
    m_browseBtn->setFixedSize(28, 28);

    m_refreshBtn = new QPushButton(this);
    m_refreshBtn->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_refreshBtn->setToolTip("刷新");
    m_refreshBtn->setFixedSize(28, 28);

    pathLayout->addWidget(m_pathEdit);
    pathLayout->addWidget(m_browseBtn);
    pathLayout->addWidget(m_refreshBtn);
    m_layout->addLayout(pathLayout);

    // ── 目录树 ──────────────────────────────────────────
    m_treeView = new QTreeView(this);
    m_treeView->setHeaderHidden(true);
    m_treeView->setAnimated(true);
    m_treeView->setIndentation(16);
    m_treeView->setExpandsOnDoubleClick(true);
    m_treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_treeView->setContextMenuPolicy(Qt::CustomContextMenu);

    // 文件系统模型
    m_model = new ImageCountFileSystemModel(this);
    m_model->setRootPath(QDir::rootPath());

    // 代理模型（只显示目录）
    m_proxyModel = new FolderFilterProxyModel(this);
    m_proxyModel->setSourceModel(m_model);

    m_treeView->setModel(m_proxyModel);

    // 隐藏大小、类型等列，只显示名称
    m_treeView->hideColumn(1);
    m_treeView->hideColumn(2);
    m_treeView->hideColumn(3);

    m_layout->addWidget(m_treeView);

    // ── 信号连接 ────────────────────────────────────────
    connect(m_treeView, &QTreeView::clicked,
            this, &FolderTree::onTreeClicked);
    connect(m_browseBtn, &QPushButton::clicked,
            this, &FolderTree::onBrowseClicked);
    connect(m_refreshBtn, &QPushButton::clicked,
            this, &FolderTree::onRefreshClicked);

    // 默认展开用户图片目录
    QString picturesPath = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!picturesPath.isEmpty()) {
        setRootPath(picturesPath);
    }
}

void FolderTree::setRootPath(const QString &path)
{
    if (path.isEmpty()) return;

    QModelIndex sourceIndex = m_model->index(path);
    if (sourceIndex.isValid()) {
        QModelIndex proxyIndex = m_proxyModel->mapFromSource(sourceIndex);
        m_treeView->setCurrentIndex(proxyIndex);
        m_treeView->scrollTo(proxyIndex);
        m_treeView->expand(proxyIndex);
        m_pathEdit->setText(path);
    }
}

QString FolderTree::currentPath() const
{
    QModelIndex proxyIndex = m_treeView->currentIndex();
    if (!proxyIndex.isValid())
        return QString();

    QModelIndex sourceIndex = m_proxyModel->mapToSource(proxyIndex);
    return m_model->filePath(sourceIndex);
}

// ─────────────────────────────────────────────────────────
//  槽函数
// ─────────────────────────────────────────────────────────

void FolderTree::onTreeClicked(const QModelIndex &index)
{
    if (!index.isValid()) return;

    QModelIndex sourceIndex = m_proxyModel->mapToSource(index);
    QString path = m_model->filePath(sourceIndex);

    m_pathEdit->setText(path);
    emit folderSelected(path);
}

void FolderTree::onBrowseClicked()
{
    QString dir = QFileDialog::getExistingDirectory(
        this,
        "选择图片文件夹",
        currentPath().isEmpty() ? QDir::homePath() : currentPath(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (!dir.isEmpty()) {
        setRootPath(dir);
        emit folderSelected(dir);
    }
}

void FolderTree::onRefreshClicked()
{
    QString path = currentPath();
    if (!path.isEmpty()) {
        emit requestScanFolder(path);
    }
}
