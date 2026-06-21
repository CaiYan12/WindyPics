/**
 * WindyPics - Worker.cpp
 * 后台任务封装实现
 */

#include "Worker.h"
#include "Utils/ImageUtils.h"

#include <QDir>
#include <QDirIterator>
#include <QApplication>
#include <QDebug>
#include <QtConcurrent/QtConcurrent>

// ═════════════════════════════════════════════════════════
//  FolderScanner
// ═════════════════════════════════════════════════════════

FolderScanner::FolderScanner(QObject *parent)
    : QObject(parent)
{
}

void FolderScanner::setRootPath(const QString &path)
{
    m_rootPath = path;
}

void FolderScanner::startScan()
{
    if (m_rootPath.isEmpty())
        return;

    m_cancelled.store(false);

    QStringList allImages;
    scanDirectory(m_rootPath, allImages);

    if (!m_cancelled.load()) {
        emit scanFinished(allImages);
    }
}

void FolderScanner::cancelScan()
{
    m_cancelled.store(true);
}

void FolderScanner::scanDirectory(const QString &dirPath, QStringList &results)
{
    QDir dir(dirPath);
    if (!dir.exists())
        return;

    // 获取所有条目（文件 + 目录）
    QFileInfoList entries = dir.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
        QDir::Name | QDir::DirsFirst);

    int count = 0;
    for (const QFileInfo &info : entries) {
        if (m_cancelled.load())
            return;

        if (info.isDir()) {
            // 递归扫描子目录
            scanDirectory(info.absoluteFilePath(), results);
        } else if (info.isFile()) {
            if (ImageUtils::isImageFile(info.filePath())) {
                results.append(info.absoluteFilePath());
                ++count;

                // 每 100 张图片报告一次进度（避免信号风暴）
                if (count % 100 == 0) {
                    emit scanProgress(results.size());
                    // 定时让出 CPU，保持响应
                    QApplication::processEvents();
                }
            }
        }
    }

    if (count > 0) {
        emit scanProgress(results.size());
    }
}

// ═════════════════════════════════════════════════════════
//  ThumbnailGenerator
// ═════════════════════════════════════════════════════════

ThumbnailGenerator::ThumbnailGenerator(QObject *parent)
    : QObject(parent)
{
}

void ThumbnailGenerator::generateBatch(const QStringList &paths, QSize thumbSize)
{
    m_cancelled.store(false);

    int batchSize = paths.size();
    for (int i = 0; i < batchSize; ++i) {
        if (m_cancelled.load())
            break;

        QPixmap thumb = ImageUtils::generateThumbnail(paths[i], thumbSize);
        emit thumbnailReady(i, thumb);

        // 节流：每处理 50 张让事件循环喘口气
        if (i % 50 == 49) {
            QApplication::processEvents();
        }
    }

    emit batchFinished();
}

void ThumbnailGenerator::cancelGeneration()
{
    m_cancelled.store(true);
}

// ═════════════════════════════════════════════════════════
//  AsyncTaskRunner
// ═════════════════════════════════════════════════════════

AsyncTaskRunner::AsyncTaskRunner(QObject *parent)
    : QObject(parent)
    , m_thread(std::make_unique<QThread>())
{
}

AsyncTaskRunner::~AsyncTaskRunner()
{
    stop();
}

void AsyncTaskRunner::setWorker(QObject *worker)
{
    m_worker = worker;
    worker->moveToThread(m_thread.get());

    // 线程退出时自动清理 Worker
    connect(m_thread.get(), &QThread::finished, worker, &QObject::deleteLater);
}

void AsyncTaskRunner::start()
{
    if (!m_thread->isRunning()) {
        m_thread->start();
    }
}

void AsyncTaskRunner::stop()
{
    if (m_thread->isRunning()) {
        m_thread->quit();
        m_thread->wait(5000);  // 最多等待 5 秒

        if (m_thread->isRunning()) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
}
