/**
 * WindyPics - Worker.h
 * 后台任务封装：工作线程管理 + 信号通知
 *
 * 职责：
 * - 封装后台 Worker 对象，可移动到 QThread
 * - 提供文件夹扫描、批量缩略图生成等后台任务
 * - 通过信号槽将结果安全传回主线程
 */

#pragma once

#include <QObject>
#include <QThread>
#include <QStringList>
#include <QFileInfoList>
#include <QPixmap>
#include <QSize>

#include <memory>
#include <atomic>
#include <functional>

// ─────────────────────────────────────────────────────────
//  文件夹扫描器
// ─────────────────────────────────────────────────────────

/**
 * FolderScanner - 在后台线程中递归扫描目录，收集所有图片文件
 */
class FolderScanner : public QObject
{
    Q_OBJECT

public:
    explicit FolderScanner(QObject *parent = nullptr);

    /// 设置要扫描的根目录
    void setRootPath(const QString &path);

    /// 启动扫描
    void startScan();

    /// 请求中止扫描
    void cancelScan();

signals:
    /// 扫描完成，返回所有找到的图片文件路径
    void scanFinished(const QStringList &imagePaths);

    /// 扫描进度（当前文件数）
    void scanProgress(int fileCount);

private:
    void scanDirectory(const QString &dirPath, QStringList &results);

    QString m_rootPath;
    std::atomic<bool> m_cancelled{false};
};


// ─────────────────────────────────────────────────────────
//  异步缩略图生成器
// ─────────────────────────────────────────────────────────

/**
 * ThumbnailGenerator - 在后台线程中批量生成缩略图
 *
 * 使用节流机制，避免瞬间发送过多信号阻塞主线程事件循环
 */
class ThumbnailGenerator : public QObject
{
    Q_OBJECT

public:
    explicit ThumbnailGenerator(QObject *parent = nullptr);

    /// 批量生成缩略图
    void generateBatch(const QStringList &paths, QSize thumbSize);

    /// 取消当前批次
    void cancelGeneration();

signals:
    /// 单张缩略图生成完成（索引, pixmap）
    void thumbnailReady(int index, QPixmap pixmap);

    /// 整批生成完成
    void batchFinished();

private:
    std::atomic<bool> m_cancelled{false};
};


// ─────────────────────────────────────────────────────────
//  工作线程管理
// ─────────────────────────────────────────────────────────

/**
 * AsyncTaskRunner - 管理 QThread 生命周期并运行指定任务
 *
 * 使用方式：
 *   auto runner = new AsyncTaskRunner();
 *   auto scanner = new FolderScanner();
 *   scanner->moveToThread(runner->thread());
 *   runner->setWorker(scanner);
 *   connect(scanner, &FolderScanner::scanFinished, this, &MyWidget::onScanDone);
 *   QMetaObject::invokeMethod(scanner, "startScan", Qt::QueuedConnection);
 */
class AsyncTaskRunner : public QObject
{
    Q_OBJECT

public:
    explicit AsyncTaskRunner(QObject *parent = nullptr);
    ~AsyncTaskRunner() override;

    /// 设置要在线程中运行的 Worker
    void setWorker(QObject *worker);

    /// 启动工作线程
    void start();

    /// 安全停止工作线程并等待退出
    void stop();

    /// 获取底层线程指针（用于 moveToThread）
    QThread *thread() const { return m_thread.get(); }

private:
    std::unique_ptr<QThread> m_thread;
    QObject *m_worker = nullptr;
};
