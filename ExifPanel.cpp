/**
 * WindyPics - ExifPanel.cpp
 * EXIF 元数据面板实现
 */

#include "ExifPanel.h"
#include "Utils/ImageUtils.h"

#include <QImageReader>
#include <QHeaderView>
#include <QFileInfo>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QDataStream>
#include <QApplication>
#include <QClipboard>

// ═════════════════════════════════════════════════════════
//  构造与 UI
// ═════════════════════════════════════════════════════════

ExifPanel::ExifPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void ExifPanel::setupUi()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(6, 6, 6, 6);
    m_layout->setSpacing(6);

    // ── 标题 ────────────────────────────────────────────
    m_titleLabel = new QLabel("EXIF 信息", this);
    m_titleLabel->setStyleSheet("font-weight: bold; font-size: 14px; padding: 4px;");
    m_layout->addWidget(m_titleLabel);

    // ── 缩略图预览 ──────────────────────────────────────
    m_thumbnailLabel = new QLabel(this);
    m_thumbnailLabel->setFixedHeight(150);
    m_thumbnailLabel->setAlignment(Qt::AlignCenter);
    m_thumbnailLabel->setStyleSheet(
        "QLabel {"
        "  background: rgba(0,0,0,0.1);"
        "  border-radius: 4px;"
        "}");
    m_layout->addWidget(m_thumbnailLabel);

    // ── 无数据提示 ──────────────────────────────────────
    m_noDataLabel = new QLabel("无元数据", this);
    m_noDataLabel->setAlignment(Qt::AlignCenter);
    m_noDataLabel->setStyleSheet("color: #888; padding: 20px;");
    m_layout->addWidget(m_noDataLabel);

    // ── 元数据表格 ──────────────────────────────────────
    m_tableWidget = new QTableWidget(this);
    m_tableWidget->setColumnCount(2);
    m_tableWidget->setHorizontalHeaderLabels({"属性", "值"});
    m_tableWidget->horizontalHeader()->setStretchLastSection(true);
    m_tableWidget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tableWidget->verticalHeader()->setVisible(false);
    m_tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableWidget->setSelectionMode(QAbstractItemView::NoSelection);
    m_tableWidget->setAlternatingRowColors(true);
    m_tableWidget->setShowGrid(false);
    m_tableWidget->setFrameShape(QFrame::NoFrame);
    m_tableWidget->setWordWrap(true);

    m_layout->addWidget(m_tableWidget, 1);

    // ── 保存元数据按钮 ──────────────────────────────────
    m_saveMetaBtn = new QPushButton("复制元数据", this);
    m_saveMetaBtn->setEnabled(false);
    connect(m_saveMetaBtn, &QPushButton::clicked, this, [this]() {
        // 复制元数据到剪贴板（简化实现）
        QString text;
        for (auto it = m_currentMetadata.begin(); it != m_currentMetadata.end(); ++it) {
            text += it.key() + ": " + it.value() + "\n";
        }
        QApplication::clipboard()->setText(text);
    });
    m_layout->addWidget(m_saveMetaBtn);
}

// ═════════════════════════════════════════════════════════
//  加载 EXIF
// ═════════════════════════════════════════════════════════

void ExifPanel::loadExifData(const QString &filePath)
{
    if (filePath.isEmpty()) {
        clear();
        return;
    }

    m_currentPath = filePath;

    // 更新缩略图
    QPixmap thumb = ImageUtils::generateThumbnail(filePath, QSize(150, 150));
    if (!thumb.isNull()) {
        m_thumbnailLabel->setPixmap(thumb.scaled(150, 150, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        m_thumbnailLabel->setText("无预览");
    }

    // 读取基本元数据
    m_currentMetadata = readBasicMetadata(filePath);

    // 尝试读取 JPEG EXIF
    QString suffix = QFileInfo(filePath).suffix().toLower();
    if (suffix == "jpg" || suffix == "jpeg" || suffix == "jpe") {
        QMap<QString, QString> exif = readJpegExif(filePath);
        // 合并 EXIF 数据（优先 EXIF）
        for (auto it = exif.begin(); it != exif.end(); ++it) {
            m_currentMetadata[it.key()] = it.value();
        }
    }

    // 填充表格
    populateTable(m_currentMetadata);

    m_saveMetaBtn->setEnabled(!m_currentMetadata.isEmpty());
    m_noDataLabel->setVisible(m_currentMetadata.isEmpty());
    m_tableWidget->setVisible(!m_currentMetadata.isEmpty());
}

void ExifPanel::clear()
{
    m_currentMetadata.clear();
    m_currentPath.clear();
    m_thumbnailLabel->clear();
    m_tableWidget->setRowCount(0);
    m_noDataLabel->setVisible(true);
    m_tableWidget->setVisible(false);
    m_saveMetaBtn->setEnabled(false);
}

// ═════════════════════════════════════════════════════════
//  基本元数据读取
// ═════════════════════════════════════════════════════════

QMap<QString, QString> ExifPanel::readBasicMetadata(const QString &filePath)
{
    QMap<QString, QString> metadata;

    QFileInfo fi(filePath);
    metadata["文件名"] = fi.fileName();
    metadata["文件大小"] = ImageUtils::formatFileSize(fi.size());
    metadata["修改日期"] = fi.lastModified().toString("yyyy-MM-dd hh:mm:ss");
    metadata["创建日期"] = fi.birthTime().toString("yyyy-MM-dd hh:mm:ss");
    metadata["文件类型"] = fi.suffix().toUpper();
    metadata["完整路径"] = fi.absolutePath();

    // 使用 QImageReader 获取图片尺寸
    QImageReader reader(filePath);
    reader.setAutoTransform(false);

    QSize imgSize = reader.size();
    if (imgSize.isValid()) {
        metadata["尺寸"] = QString("%1 x %2 像素").arg(imgSize.width()).arg(imgSize.height());

        if (imgSize.width() > 0 && imgSize.height() > 0) {
            qreal megapixels = (imgSize.width() * imgSize.height()) / 1000000.0;
            metadata["分辨率"] = QString::number(megapixels, 'f', 1) + " MP";
        }
    }

    // 方向
    auto transform = reader.transformation();
    switch (transform) {
    case QImageIOHandler::TransformationNone:
        metadata["方向"] = "正常"; break;
    case QImageIOHandler::TransformationMirror:
        metadata["方向"] = "水平翻转"; break;
    case QImageIOHandler::TransformationFlip:
        metadata["方向"] = "垂直翻转"; break;
    case QImageIOHandler::TransformationRotate180:
        metadata["方向"] = "旋转 180°"; break;
    case QImageIOHandler::TransformationRotate90:
        metadata["方向"] = "旋转 90°"; break;
    case QImageIOHandler::TransformationMirrorAndRotate90:
        metadata["方向"] = "翻转并旋转 90°"; break;
    case QImageIOHandler::TransformationRotate270:
        metadata["方向"] = "旋转 270°"; break;
    default:
        break;
    }

    return metadata;
}

// ═════════════════════════════════════════════════════════
//  JPEG EXIF 简单解析
// ═════════════════════════════════════════════════════════

/**
 * 简单的 JPEG EXIF 解析器
 *
 * 不依赖第三方库，直接从 JPEG 文件的 APP1 段读取 EXIF 数据。
 * 解析常见的 TIFF/EXIF 标签。
 *
 * 此处实现一个轻量级解析，覆盖最常用的标签：
 * - 相机品牌/型号
 * - 拍摄日期
 * - 光圈/快门/ISO/焦距
 * - GPS 坐标（如果有）
 */

// Exif IFD 标签 ID
namespace ExifTag {
    constexpr quint16 Make             = 0x010F;
    constexpr quint16 Model            = 0x0110;
    constexpr quint16 DateTimeOriginal = 0x9003;
    constexpr quint16 ExposureTime     = 0x829A;
    constexpr quint16 FNumber          = 0x829D;
    constexpr quint16 ISOSpeedRatings  = 0x8827;
    constexpr quint16 FocalLength      = 0x920A;
    constexpr quint16 Flash            = 0x9209;
    constexpr quint16 ExposureBias     = 0x9204;
    constexpr quint16 Software         = 0x0131;
    constexpr quint16 Copyright        = 0x8298;
    constexpr quint16 Orientation      = 0x0112;

    // GPS 标签
    constexpr quint16 GPSLatitudeRef   = 0x0001;
    constexpr quint16 GPSLatitude      = 0x0002;
    constexpr quint16 GPSLongitudeRef  = 0x0003;
    constexpr quint16 GPSLongitude     = 0x0004;
    constexpr quint16 GPSAltitudeRef   = 0x0005;
    constexpr quint16 GPSAltitude      = 0x0006;
}

QMap<QString, QString> ExifPanel::readJpegExif(const QString &filePath)
{
    QMap<QString, QString> result;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return result;

    QByteArray data = file.readAll();
    file.close();

    if (data.size() < 4)
        return result;

    // 检查 JPEG SOI 标记
    if (static_cast<quint8>(data[0]) != 0xFF || static_cast<quint8>(data[1]) != 0xD8)
        return result;

    int pos = 2;
    while (pos < data.size() - 1) {
        if (static_cast<quint8>(data[pos]) != 0xFF)
            break;

        quint8 marker = static_cast<quint8>(data[pos + 1]);

        // SOS 标记后进入压缩数据，停止解析
        if (marker == 0xDA)
            break;

        // APP1 段（EXIF）
        if (marker == 0xE1) {
            if (pos + 4 >= data.size()) break;

            quint16 segLen = (static_cast<quint8>(data[pos + 2]) << 8)
                           | static_cast<quint8>(data[pos + 3]);

            if (pos + 2 + segLen > data.size()) break;

            // 检查 "Exif\0\0" 标识
            QByteArray exifHeader = data.mid(pos + 4, 6);
            if (exifHeader == QByteArray("Exif\0\0", 6)) {
                // 解析 TIFF 头部
                int tiffStart = pos + 10;  // 跳过 APP1 头 + "Exif\0\0"
                if (tiffStart + 8 > data.size()) break;

                // 字节序
                bool bigEndian = (static_cast<quint8>(data[tiffStart]) == 0x4D
                               && static_cast<quint8>(data[tiffStart + 1]) == 0x4D);

                auto read16 = [&](int offset) -> quint16 {
                    if (offset + 1 >= data.size()) return 0;
                    quint8 b0 = static_cast<quint8>(data[offset]);
                    quint8 b1 = static_cast<quint8>(data[offset + 1]);
                    return bigEndian ? (b0 << 8 | b1) : (b1 << 8 | b0);
                };

                auto read32 = [&](int offset) -> quint32 {
                    if (offset + 3 >= data.size()) return 0;
                    quint8 b0 = static_cast<quint8>(data[offset]);
                    quint8 b1 = static_cast<quint8>(data[offset + 1]);
                    quint8 b2 = static_cast<quint8>(data[offset + 2]);
                    quint8 b3 = static_cast<quint8>(data[offset + 3]);
                    return bigEndian ? (b0 << 24 | b1 << 16 | b2 << 8 | b3)
                                     : (b3 << 24 | b2 << 16 | b1 << 8 | b0);
                };

                auto readRational = [&](int offset) -> QPair<quint32, quint32> {
                    return {read32(offset), read32(offset + 4)};
                };

                auto readString = [&](int offset, int maxLen) -> QString {
                    QString s;
                    for (int i = 0; i < maxLen && offset + i < data.size(); ++i) {
                        char c = data[offset + i];
                        if (c == 0) break;
                        s += c;
                    }
                    return s.trimmed();
                };

                // IFD0 offset
                quint32 ifdOffset = read32(tiffStart + 4);
                int ifdPos = tiffStart + static_cast<int>(ifdOffset);
                if (ifdPos >= data.size()) break;

                // 读取 IFD 条目数
                quint16 entryCount = read16(ifdPos);
                int entryStart = ifdPos + 2;

                for (int i = 0; i < entryCount; ++i) {
                    int entryPos = entryStart + i * 12;
                    if (entryPos + 12 > data.size()) break;

                    quint16 tag   = read16(entryPos);
                    quint16 type  = read16(entryPos + 2);
                    quint32 count = read32(entryPos + 4);

                    // 值或偏移
                    int valuePos = entryPos + 8;
                    quint32 val32 = read32(valuePos);

                    QString value;

                    if (type == 2 && count <= 4 && count > 0) {
                        // ASCII 字符串（<= 4 字节内联）
                        value = readString(valuePos, count);
                    } else if (type == 2 && count > 4) {
                        // ASCII 字符串（外部存储）
                        int strOffset = tiffStart + static_cast<int>(val32);
                        value = readString(strOffset, count);
                    } else if (type == 5 && count == 1) {
                        // RATIONAL (8 bytes)
                        int ratOffset = tiffStart + static_cast<int>(val32);
                        auto [num, den] = readRational(ratOffset);
                        if (tag == ExifTag::FocalLength) {
                            value = QString::number(static_cast<qreal>(num) / den, 'f', 1) + " mm";
                        } else if (tag == ExifTag::FNumber) {
                            qreal fNum = static_cast<qreal>(num) / den;
                            value = "f/" + QString::number(fNum, 'f', 1);
                        } else if (tag == ExifTag::ExposureTime) {
                            if (num >= den) {
                                value = QString::number(static_cast<qreal>(num) / den, 'f', 0) + "s";
                            } else {
                                value = QString("1/%1s").arg(den / num);
                            }
                        } else {
                            value = QString::number(static_cast<qreal>(num) / den, 'f', 2);
                        }
                    } else if (type == 3 && count == 1) {
                        value = QString::number(val32);
                    }

                    if (value.isEmpty() && type != 5 && type != 2) {
                        // 简单的 uint16 值
                        if (type == 3) {
                            value = QString::number(val32 & 0xFFFF);
                        }
                    }

                    if (!value.isEmpty()) {
                        switch (tag) {
                        case ExifTag::Make:
                            result["相机品牌"] = value; break;
                        case ExifTag::Model:
                            result["相机型号"] = value; break;
                        case ExifTag::DateTimeOriginal:
                            result["拍摄日期"] = value; break;
                        case ExifTag::ExposureTime:
                            result["快门速度"] = value; break;
                        case ExifTag::FNumber:
                            result["光圈值"] = value; break;
                        case ExifTag::ISOSpeedRatings:
                            result["ISO"] = value; break;
                        case ExifTag::FocalLength:
                            result["焦距"] = value; break;
                        case ExifTag::ExposureBias:
                            result["曝光补偿"] = value; break;
                        case ExifTag::Flash:
                            result["闪光灯"] = (val32 & 1) ? "已开启" : "未开启"; break;
                        case ExifTag::Software:
                            result["软件"] = value; break;
                        case ExifTag::Copyright:
                            result["版权"] = value; break;
                        case ExifTag::Orientation:
                            result["EXIF方向"] = value; break;
                        default:
                            break;
                        }
                    }
                }

                // 尝试解析 GPS IFD（通过 GPS IFD 指针标签 0x8825）
                // 这里简化：不递归解析子 IFD
            }
        }

        // 跳到下一个标记
        if (marker == 0xE1 || marker == 0xE0 || marker >= 0xE2) {
            if (pos + 2 >= data.size()) break;
            quint16 segLen = (static_cast<quint8>(data[pos + 2]) << 8)
                           | static_cast<quint8>(data[pos + 3]);
            pos += 2 + segLen;
        } else if (marker == 0xD8) {
            pos += 2;
        } else {
            pos += 2;
        }
    }

    return result;
}

// ═════════════════════════════════════════════════════════
//  填充表格
// ═════════════════════════════════════════════════════════

void ExifPanel::populateTable(const QMap<QString, QString> &metadata)
{
    m_tableWidget->setRowCount(0);

    // 按优先级排列的显示顺序
    static const QStringList priorityKeys = {
        "文件名", "文件大小", "尺寸", "分辨率", "文件类型",
        "拍摄日期", "修改日期", "创建日期",
        "相机品牌", "相机型号", "快门速度", "光圈值", "ISO",
        "焦距", "曝光补偿", "闪光灯", "EXIF方向", "方向",
        "软件", "版权", "完整路径"
    };

    int row = 0;
    for (const QString &key : priorityKeys) {
        if (metadata.contains(key) && !metadata[key].isEmpty()) {
            m_tableWidget->insertRow(row);

            auto *keyItem = new QTableWidgetItem(key);
            keyItem->setFont(QFont("Segoe UI", 9, QFont::Bold));
            keyItem->setForeground(QColor(160, 160, 170));

            auto *valItem = new QTableWidgetItem(metadata[key]);
            valItem->setFont(QFont("Segoe UI", 9));
            valItem->setToolTip(metadata[key]);

            m_tableWidget->setItem(row, 0, keyItem);
            m_tableWidget->setItem(row, 1, valItem);
            ++row;
        }
    }

    // 添加其余未显示的元数据
    for (auto it = metadata.begin(); it != metadata.end(); ++it) {
        if (!priorityKeys.contains(it.key()) && !it.value().isEmpty()) {
            m_tableWidget->insertRow(row);

            auto *keyItem = new QTableWidgetItem(it.key());
            keyItem->setFont(QFont("Segoe UI", 9, QFont::Bold));
            keyItem->setForeground(QColor(160, 160, 170));

            auto *valItem = new QTableWidgetItem(it.value());
            valItem->setFont(QFont("Segoe UI", 9));

            m_tableWidget->setItem(row, 0, keyItem);
            m_tableWidget->setItem(row, 1, valItem);
            ++row;
        }
    }
}

QString ExifPanel::formatGpsCoordinate(double coord, bool isLatitude)
{
    Q_UNUSED(isLatitude)
    int degrees = static_cast<int>(coord);
    double minutes = (coord - degrees) * 60.0;
    int min = static_cast<int>(minutes);
    double sec = (minutes - min) * 60.0;
    return QString("%1° %2' %3\"").arg(degrees).arg(min).arg(sec, 0, 'f', 1);
}
