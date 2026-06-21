/**
 * WindyPics - LogManager.cpp
 * 全局日志管理器实现
 */

#include "LogManager.h"

#include <QStandardPaths>
#include <QDir>
#include <QTextStream>
#include <QDebug>
#include <QCoreApplication>

// ═════════════════════════════════════════════════════════
//  单例
// ═════════════════════════════════════════════════════════

LogManager &LogManager::instance()
{
    static LogManager inst;
    return inst;
}

LogManager::LogManager(QObject *parent)
    : QObject(parent)
{
    qDebug() << "[LogManager] initialized";
}

LogManager::~LogManager()
{
    // 自动保存日志
    QString path = autoSavePath();
    if (saveToFile(path)) {
        qDebug() << "[LogManager] log saved to:" << path;
    }
}

// ═════════════════════════════════════════════════════════
//  记录日志
// ═════════════════════════════════════════════════════════

void LogManager::log(LogLevel level, const QString &category, const QString &message)
{
    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level     = level;
    entry.category  = category;
    entry.message   = message;

    {
        QMutexLocker locker(&m_mutex);

        // 限制日志数量
        while (m_entries.size() >= MAX_ENTRIES) {
            m_entries.removeFirst();
        }
        m_entries.append(entry);
    }

    // 同时输出到 Qt 调试流
    QString debugMsg = QString("[%1] [%2] %3: %4")
        .arg(entry.timestamp.toString("hh:mm:ss.zzz"))
        .arg(entry.levelString())
        .arg(category)
        .arg(message);

    switch (level) {
    case LogLevel::Debug:   qDebug().noquote()    << debugMsg; break;
    case LogLevel::Info:    qDebug().noquote()    << debugMsg; break;
    case LogLevel::Warning: qWarning().noquote()  << debugMsg; break;
    case LogLevel::Error:   qCritical().noquote() << debugMsg; break;
    case LogLevel::Fatal:   qCritical().noquote() << debugMsg; break;
    }

    // 通知 UI 面板（仅在面板启用时发送信号以减少开销）
    if (m_panelEnabled) {
        emit entryAdded(entry);
    }
}

// ═════════════════════════════════════════════════════════
//  面板控制
// ═════════════════════════════════════════════════════════

void LogManager::setPanelEnabled(bool enabled)
{
    if (m_panelEnabled == enabled) return;
    m_panelEnabled = enabled;

    // 面板首次启用时回放已有日志
    if (enabled) {
        QMutexLocker locker(&m_mutex);
        for (const auto &entry : m_entries) {
            emit entryAdded(entry);
        }
    }

    emit panelEnabledChanged(enabled);
}

// ═════════════════════════════════════════════════════════
//  文件保存
// ═════════════════════════════════════════════════════════

QString LogManager::autoSavePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                  + "/logs";
    QDir().mkpath(dir);

    QString filename = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss")
                       + ".log";
    return dir + "/" + filename;
}

bool LogManager::saveToFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        qWarning() << "[LogManager] Failed to open log file:" << filePath;
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);

    stream << "═══════════════════════════════════════════════════\n";
    stream << "  WindyPics Log\n";
    stream << "  Saved: " << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") << "\n";
    stream << "═══════════════════════════════════════════════════\n\n";

    QMutexLocker locker(&m_mutex);
    int count = 0;
    for (const auto &entry : m_entries) {
        stream << QString("[%1] [%2] [%3] %4\n")
            .arg(entry.timestamp.toString("yyyy-MM-dd hh:mm:ss.zzz"))
            .arg(entry.levelString(), -5)
            .arg(entry.category, -20)
            .arg(entry.message);
        ++count;
    }

    stream << "\n───────────────────────────────────────────────────\n";
    stream << QString("Total entries: %1\n").arg(count);

    file.close();
    return true;
}
