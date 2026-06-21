/**
 * WindyPics - LogPanel.cpp
 * 日志查看面板实现
 */

#include "LogPanel.h"

#include <QFileDialog>
#include <QScrollBar>
#include <QFont>
#include <QTextCursor>

// ═════════════════════════════════════════════════════════
//  构造
// ═════════════════════════════════════════════════════════

LogPanel::LogPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void LogPanel::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    // ── 工具栏 ──────────────────────────────────────────
    auto *toolbar = new QHBoxLayout();

    m_filterCombo = new QComboBox(this);
    m_filterCombo->addItem("全部", static_cast<int>(LogLevel::Debug));
    m_filterCombo->addItem("INFO+", static_cast<int>(LogLevel::Info));
    m_filterCombo->addItem("WARN+", static_cast<int>(LogLevel::Warning));
    m_filterCombo->addItem("ERROR+", static_cast<int>(LogLevel::Error));
    m_filterCombo->setCurrentIndex(0);

    m_saveBtn = new QPushButton("保存日志", this);
    m_clearBtn = new QPushButton("清空", this);

    toolbar->addWidget(m_filterCombo);
    toolbar->addStretch();
    toolbar->addWidget(m_saveBtn);
    toolbar->addWidget(m_clearBtn);
    layout->addLayout(toolbar);

    // ── 日志文本框 ──────────────────────────────────────
    m_textEdit = new QPlainTextEdit(this);
    m_textEdit->setReadOnly(true);
    m_textEdit->setFont(QFont("Consolas", 10));
    m_textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_textEdit->setMaximumBlockCount(5000);  // 限制 UI 中的最大行数
    m_textEdit->setStyleSheet(
        "QPlainTextEdit {"
        "  background: #0d0d14;"
        "  color: #ccc;"
        "  border: 1px solid #2a2a3a;"
        "  border-radius: 4px;"
        "}");
    layout->addWidget(m_textEdit);

    // ── 信号连接 ────────────────────────────────────────
    connect(m_filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &LogPanel::onFilterChanged);
    connect(m_saveBtn, &QPushButton::clicked, this, &LogPanel::onSaveClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, &LogPanel::onClearClicked);
}

// ═════════════════════════════════════════════════════════
//  日志追加
// ═════════════════════════════════════════════════════════

void LogPanel::appendEntry(const LogEntry &entry)
{
    // 按当前过滤级别筛选
    if (entry.level < m_currentFilter)
        return;

    QColor color = colorForLevel(entry.level);
    QString line = QString("<span style='color: gray;'>[%1]</span> "
                           "<span style='color: %2;'>[%3]</span> "
                           "<span style='color: #888;'>[%4]</span> "
                           "%5")
        .arg(entry.timestamp.toString("hh:mm:ss.zzz"))
        .arg(color.name())
        .arg(entry.levelString())
        .arg(entry.category)
        .arg(entry.message.toHtmlEscaped());

    m_textEdit->appendHtml(line);
    ++m_entryCount;

    // 自动滚动到底部
    auto *sb = m_textEdit->verticalScrollBar();
    sb->setValue(sb->maximum());
}

QColor LogPanel::colorForLevel(LogLevel level) const
{
    switch (level) {
    case LogLevel::Debug:   return QColor("#7f8c8d");  // 灰色
    case LogLevel::Info:    return QColor("#2ecc71");  // 绿色
    case LogLevel::Warning: return QColor("#f39c12");  // 橙色
    case LogLevel::Error:   return QColor("#e74c3c");  // 红色
    case LogLevel::Fatal:   return QColor("#e74c3c");  // 红色加粗（同上）
    }
    return QColor("#ccc");
}

// ═════════════════════════════════════════════════════════
//  操作按钮
// ═════════════════════════════════════════════════════════

void LogPanel::onFilterChanged(int index)
{
    m_currentFilter = static_cast<LogLevel>(m_filterCombo->itemData(index).toInt());
    // 重新加载所有已记录日志
    m_textEdit->clear();
    m_entryCount = 0;
    for (const auto &entry : LogManager::instance().entries()) {
        appendEntry(entry);
    }
}

void LogPanel::onSaveClicked()
{
    QString path = QFileDialog::getSaveFileName(
        this, "保存日志文件",
        LogManager::instance().autoSavePath(),
        "Log Files (*.log);;All Files (*)");

    if (!path.isEmpty()) {
        LogManager::instance().saveToFile(path);
    }
}

void LogPanel::onClearClicked()
{
    m_textEdit->clear();
    m_entryCount = 0;
}

void LogPanel::clearLog()
{
    m_textEdit->clear();
    m_entryCount = 0;
}
