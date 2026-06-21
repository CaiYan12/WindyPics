/**
 * WindyPics - ExifPanel.h
 * EXIF / 元数据面板
 *
 * 职责：
 * - 侧边栏显示当前图片的元数据
 * - 读取 EXIF 标签（拍摄日期、相机型号、GPS、曝光等）
 * - 使用 QImageReader::transformation() 读取方向信息
 * - 如无法读取则显示 "无元数据"
 */

#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QTextEdit>
#include <QLabel>
#include <QScrollArea>
#include <QPushButton>
#include <QTableWidget>
#include <QFileInfo>
#include <QMap>

/**
 * ExifPanel - EXIF 信息侧边栏
 *
 * 显示当前图片的元数据信息。
 * 使用 QTableWidget 以键值对形式展示。
 */
class ExifPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ExifPanel(QWidget *parent = nullptr);
    ~ExifPanel() override = default;

    /// 加载并显示指定图片的 EXIF 信息
    void loadExifData(const QString &filePath);

    /// 清空面板
    void clear();

private:
    /// 从 QImageReader 读取基本元数据
    QMap<QString, QString> readBasicMetadata(const QString &filePath);

    /// 从 JPEG 文件读取 EXIF（简单解析）
    QMap<QString, QString> readJpegExif(const QString &filePath);

    /// 格式化 GPS 坐标
    QString formatGpsCoordinate(double coord, bool isLatitude);

    /// 设置 UI
    void setupUi();

    /// 填充表格
    void populateTable(const QMap<QString, QString> &metadata);

    // ── UI 组件 ─────────────────────────────────────────
    QVBoxLayout  *m_layout;
    QLabel       *m_titleLabel;
    QLabel       *m_thumbnailLabel;
    QTableWidget *m_tableWidget;
    QPushButton  *m_saveMetaBtn;
    QLabel       *m_noDataLabel;

    // ── 当前数据 ────────────────────────────────────────
    QMap<QString, QString> m_currentMetadata;
    QString m_currentPath;
};
