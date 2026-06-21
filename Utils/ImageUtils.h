/**
 * WindyPics - ImageUtils.h
 * 图像工具：缩略图生成、缓存管理、EXIF 预读、图片格式过滤
 *
 * 职责：
 * - 生成高性能缩略图（按比例缩放、保持宽高比）
 * - 管理磁盘缓存路径
 * - 支持的所有图片格式列表
 */

#pragma once

#include <QImage>
#include <QPixmap>
#include <QString>
#include <QStringList>
#include <QSize>
#include <QFileInfo>
#include <QStandardPaths>

namespace ImageUtils {

// ── 支持的图片格式 ──────────────────────────────────────
inline const QStringList supportedFormats() {
    return {
        "*.jpg", "*.jpeg", "*.jpe", "*.jfif",
        "*.png",
        "*.bmp", "*.dib",
        "*.gif",
        "*.webp",
        "*.tiff", "*.tif",
        "*.ico",
        "*.svg", "*.svgz",
        "*.heic", "*.heif",
        "*.avif"
    };
}

/// 获取缩略图磁盘缓存目录
inline QString thumbnailCachePath() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbnails";
}

/// 判断文件是否为支持的图片格式
inline bool isImageFile(const QString &filePath) {
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    static const QStringList formats = {
        "jpg", "jpeg", "jpe", "jfif",
        "png", "bmp", "dib", "gif",
        "webp", "tiff", "tif", "ico",
        "svg", "svgz", "heic", "heif", "avif"
    };
    return formats.contains(suffix);
}

/// 获取可读的文件大小字符串
QString formatFileSize(qint64 bytes);

/// 生成缩略图：按目标尺寸缩放，保持宽高比，返回裁剪/填充后的 QPixmap
/// @param filePath   原始图片路径
/// @param targetSize 目标缩略图尺寸
/// @param quality    缩略图质量（0-100），影响 JPEG 压缩
/// @return 缩放后的 QPixmap，失败时返回空
QPixmap generateThumbnail(const QString &filePath, QSize targetSize, int quality = 80);

/// 为查看器加载大图：自动降采样到屏幕可见尺寸
/// @param filePath   原始图片路径
/// @param maxSize    最大加载尺寸
/// @return 解码后的 QImage
QImage loadImageForViewer(const QString &filePath, QSize maxSize);

/// 旋转 QImage
QImage rotateImage(const QImage &src, int degrees);

/// 翻转 QImage
QImage flipImage(const QImage &src, bool horizontal, bool vertical);

/// 生成磁盘缓存键（基于文件路径和尺寸）
QString cacheKey(const QString &filePath, const QSize &size);

/// 从磁盘缓存加载缩略图
QPixmap loadFromDiskCache(const QString &filePath, const QSize &size);

/// 将缩略图写入磁盘缓存
void saveToDiskCache(const QString &filePath, const QSize &size, const QPixmap &pixmap);

/// 清理磁盘缓存（限制在 maxSizeMB 以内）
void cleanDiskCache(int maxSizeMB = 200);

} // namespace ImageUtils
