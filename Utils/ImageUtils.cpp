/**
 * WindyPics - ImageUtils.cpp
 * 图像工具实现
 */

#include "ImageUtils.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPixmapCache>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QtMath>

#include <memory>
#include <cmath>

namespace ImageUtils {

// ─────────────────────────────────────────────────────────
//  formatFileSize
// ─────────────────────────────────────────────────────────

QString formatFileSize(qint64 bytes)
{
    if (bytes < 1024)
        return QString::number(bytes) + " B";
    if (bytes < 1024 * 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + " KB";
    if (bytes < 1024LL * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + " MB";
    return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2) + " GB";
}

// ─────────────────────────────────────────────────────────
//  generateThumbnail
// ─────────────────────────────────────────────────────────

QPixmap generateThumbnail(const QString &filePath, QSize targetSize, int quality)
{
    if (targetSize.isEmpty())
        return QPixmap();

    // 先从内存缓存查找
    QString pixmapKey = "thumb:" + cacheKey(filePath, targetSize);
    QPixmap cached;
    if (QPixmapCache::find(pixmapKey, &cached))
        return cached;

    // 再从磁盘缓存加载
    cached = loadFromDiskCache(filePath, targetSize);
    if (!cached.isNull()) {
        QPixmapCache::insert(pixmapKey, cached);
        return cached;
    }

    // 使用 QImageReader 高效读取并缩放
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    reader.setQuality(quality);

    // 计算缩放比例。targetSize 为逻辑像素，乘以 devicePixelRatio
    // 确保在 HiDPI 显示器上缩略图不会模糊
    qreal dpr = qApp->devicePixelRatio();
    QSize hiDpiTarget(qMax(targetSize.width(), 256),
                      qMax(targetSize.height(), 256));
    if (dpr > 1.0) {
        hiDpiTarget *= dpr;
    }

    QSize origSize = reader.size();
    if (origSize.isValid()) {
        QSize scaledSize = origSize.scaled(hiDpiTarget, Qt::KeepAspectRatio);
        reader.setScaledSize(scaledSize);
    }

    QImage img = reader.read();
    if (img.isNull()) {
        qWarning() << "ImageUtils: Failed to generate thumbnail for" << filePath
                    << "error:" << reader.errorString();
        return QPixmap();
    }

    // 转换为 QPixmap 并缓存
    QPixmap pixmap = QPixmap::fromImage(img);
    QPixmapCache::insert(pixmapKey, pixmap);

    // 写入磁盘缓存
    saveToDiskCache(filePath, targetSize, pixmap);

    return pixmap;
}

// ─────────────────────────────────────────────────────────
//  loadImageForViewer
// ─────────────────────────────────────────────────────────

QImage loadImageForViewer(const QString &filePath, QSize maxSize)
{
    QImageReader reader(filePath);
    reader.setAutoTransform(true);

    QSize origSize = reader.size();
    if (origSize.isValid() && (!origSize.isEmpty())) {
        // 对于超大图片（> 4000x3000），自动降采样
        if (origSize.width() > maxSize.width() || origSize.height() > maxSize.height()) {
            QSize scaled = origSize.scaled(maxSize, Qt::KeepAspectRatio);
            reader.setScaledSize(scaled);
        }
    }

    QImage img = reader.read();
    if (img.isNull()) {
        qWarning() << "ImageUtils: Failed to load image for viewer:" << filePath
                    << "error:" << reader.errorString();
        return QImage();
    }

    // 确保格式为 ARGB32（与屏幕兼容）
    if (img.format() != QImage::Format_ARGB32_Premultiplied
        && img.format() != QImage::Format_ARGB32) {
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    return img;
}

// ─────────────────────────────────────────────────────────
//  图像变换
// ─────────────────────────────────────────────────────────

QImage rotateImage(const QImage &src, int degrees)
{
    if (src.isNull())
        return src;

    QTransform transform;
    transform.rotate(degrees);
    return src.transformed(transform, Qt::SmoothTransformation);
}

QImage flipImage(const QImage &src, bool horizontal, bool vertical)
{
    if (src.isNull())
        return src;

    return src.mirrored(horizontal, vertical);
}

// ─────────────────────────────────────────────────────────
//  缓存管理
// ─────────────────────────────────────────────────────────

QString cacheKey(const QString &filePath, const QSize &size)
{
    QString key = filePath + QString("_%1x%2").arg(size.width()).arg(size.height());
    QByteArray hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5);
    return QString::fromLatin1(hash.toHex());
}

QPixmap loadFromDiskCache(const QString &filePath, const QSize &size)
{
    QString key = cacheKey(filePath, size);
    QString cacheFile = thumbnailCachePath() + "/" + key + ".png";

    QFileInfo fi(cacheFile);
    if (!fi.exists())
        return QPixmap();

    // 检查源文件是否比缓存更新
    QFileInfo src(filePath);
    if (src.lastModified() > fi.lastModified())
        return QPixmap();  // 缓存过期

    return QPixmap(cacheFile, "PNG");
}

void saveToDiskCache(const QString &filePath, const QSize &size, const QPixmap &pixmap)
{
    if (pixmap.isNull())
        return;

    QString cacheDir = thumbnailCachePath();
    QDir().mkpath(cacheDir);

    QString key = cacheKey(filePath, size);
    QString cacheFile = cacheDir + "/" + key + ".png";

    pixmap.save(cacheFile, "PNG");
}

void cleanDiskCache(int maxSizeMB)
{
    QString cacheDir = thumbnailCachePath();
    QDir dir(cacheDir);
    if (!dir.exists())
        return;

    QFileInfoList files = dir.entryInfoList(QDir::Files, QDir::Time | QDir::Reversed); // 最旧的在前

    qint64 totalSize = 0;
    for (const auto &fi : files)
        totalSize += fi.size();

    qint64 maxBytes = static_cast<qint64>(maxSizeMB) * 1024 * 1024;

    for (const auto &fi : files) {
        if (totalSize <= maxBytes)
            break;

        qint64 fileSize = fi.size();
        if (QFile::remove(fi.absoluteFilePath())) {
            totalSize -= fileSize;
        }
    }
}

} // namespace ImageUtils
