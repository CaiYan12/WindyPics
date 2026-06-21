/**
 * WindyPics - LogPanel.h
 * 日志查看面板（QDockWidget 内嵌）
 *
 * 职责：
 * - 实时展示 LogManager 的日志流
 * - 按级别过滤
 * - 自动滚动到底部
 * - 支持复制、清空、保存
 */

#pragma once

#include <QWidget>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

#include "LogManager.h"

class LogPanel : public QWidget
{
    Q_OBJECT

public:
    explicit LogPanel(QWidget *parent = nullptr);

public slots:
    /// 添加一条日志到显示
    void appendEntry(const LogEntry &entry);

    /// 清空显示
    void clearLog();

private slots:
    void onFilterChanged(int index);
    void onSaveClicked();
    void onClearClicked();

private:
    void setupUi();
    QColor colorForLevel(LogLevel level) const;

    QPlainTextEdit *m_textEdit;
    QComboBox      *m_filterCombo;
    QPushButton    *m_saveBtn;
    QPushButton    *m_clearBtn;

    LogLevel        m_currentFilter = LogLevel::Debug;  // 默认显示所有
    int             m_entryCount = 0;
};
