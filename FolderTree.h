/**
 * WindyPics - FolderTree.h
 * 文件夹树面板：QTreeView + 自定义 QFileSystemModel
 *
 * 职责：
 * - 显示本地文件系统的目录结构
 * - 支持展开/折叠，显示每个文件夹内的图片数量
 * - 点击目录触发主窗口加载该目录下的图片
 */

#pragma once

#include <QWidget>
#include <QTreeView>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QString>

#include <memory>

/**
 * FolderFilterProxyModel - 过滤文件系统模型，只显示目录
 */
class FolderFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit FolderFilterProxyModel(QObject *parent = nullptr);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
};

/**
 * ImageCountModel - 扩展 QFileSystemModel，额外缓存每个目录的图片数量
 */
class ImageCountFileSystemModel : public QFileSystemModel
{
    Q_OBJECT

public:
    explicit ImageCountFileSystemModel(QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    /// 更新指定目录的图片计数
    void updateImageCount(const QString &dirPath, int count);

    /// 获取指定目录的图片计数
    int imageCount(const QString &dirPath) const;

private:
    mutable QHash<QString, int> m_imageCounts;
};

/**
 * FolderTree - 文件夹导航面板
 *
 * 使用 QTreeView 显示目录结构，点击目录发射 signal 通知主窗口
 */
class FolderTree : public QWidget
{
    Q_OBJECT

public:
    explicit FolderTree(QWidget *parent = nullptr);
    ~FolderTree() override = default;

    /// 设置根路径并展开
    void setRootPath(const QString &path);

    /// 获取当前选中路径
    QString currentPath() const;

signals:
    /// 用户选择了新目录
    void folderSelected(const QString &path);

    /// 请求刷新某目录的图片计数
    void requestScanFolder(const QString &path);

private slots:
    void onTreeClicked(const QModelIndex &index);
    void onBrowseClicked();
    void onRefreshClicked();

private:
    void setupUi();

    QVBoxLayout           *m_layout;
    QLineEdit             *m_pathEdit;
    QPushButton           *m_browseBtn;
    QPushButton           *m_refreshBtn;
    QTreeView             *m_treeView;
    ImageCountFileSystemModel *m_model;
    FolderFilterProxyModel     *m_proxyModel;
};
