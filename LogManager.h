/**
 * WindyPics - LogManager.h
 * 全局日志管理器（单例）
 *
 * 职责：
 * - 分级记录日志（DEBUG / INFO / WARNING / ERROR / FATAL）
 * - 带时间戳和分类标记
 * - 信号通知 UI 面板实时刷新
 * - 程序退出时自动保存到磁盘
 */

#pragma once

#include <QObject>
#include <QString>
#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QFile>

// ── 日志级别 ────────────────────────────────────────────
enum class LogLevel {
    Debug   = 0,
    Info    = 1,
    Warning = 2,
    Error   = 3,
    Fatal   = 4
};

// ── 单条日志记录 ────────────────────────────────────────
struct LogEntry {
    QDateTime timestamp;
    LogLevel  level;
    QString   category;
    QString   message;

    QString levelString() const {
        switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO";
        case LogLevel::Warning: return "WARN";
        case LogLevel::Error:   return "ERROR";
        case LogLevel::Fatal:   return "FATAL";
        }
        return "UNKNOWN";
    }
};

// ── 日志管理器 ──────────────────────────────────────────
class LogManager : public QObject
{
    Q_OBJECT

public:
    static LogManager &instance();

    /// 记录一条日志（线程安全）
    void log(LogLevel level, const QString &category, const QString &message);

    /// 便捷宏替代函数
    void debug(const QString &category, const QString &message)   { log(LogLevel::Debug,   category, message); }
    void info(const QString &category, const QString &message)    { log(LogLevel::Info,    category, message); }
    void warning(const QString &category, const QString &message) { log(LogLevel::Warning, category, message); }
    void error(const QString &category, const QString &message)   { log(LogLevel::Error,   category, message); }
    void fatal(const QString &category, const QString &message)   { log(LogLevel::Fatal,   category, message); }

    /// 获取全部日志
    const QList<LogEntry> &entries() const { return m_entries; }

    /// 设置日志面板是否激活
    void setPanelEnabled(bool enabled);
    bool isPanelEnabled() const { return m_panelEnabled; }

    /// 保存日志到文件
    bool saveToFile(const QString &filePath);

    /// 自动保存路径
    QString autoSavePath() const;

signals:
    void entryAdded(const LogEntry &entry);
    void panelEnabledChanged(bool enabled);

private:
    explicit LogManager(QObject *parent = nullptr);
    ~LogManager() override;
    Q_DISABLE_COPY(LogManager)

    mutable QMutex  m_mutex;
    QList<LogEntry> m_entries;
    bool            m_panelEnabled = false;

    // 日志限制：最多保留 10000 条，超出移除旧条目
    static constexpr int MAX_ENTRIES = 10000;
};
