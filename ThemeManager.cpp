/**
 * WindyPics - ThemeManager.cpp
 * 主题管理器实现
 */

#include "ThemeManager.h"

#include <QApplication>
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include <QSettings>
#include <QStyleHints>
#include <QPalette>

// ThemeManager uses QSettings to detect Windows theme via registry

// ─────────────────────────────────────────────────────────
//  单例
// ─────────────────────────────────────────────────────────

ThemeManager &ThemeManager::instance()
{
    static ThemeManager s_instance;
    return s_instance;
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
    , m_currentTheme(AppTheme::System)
{
}

// ─────────────────────────────────────────────────────────
//  主题检测
// ─────────────────────────────────────────────────────────

AppTheme ThemeManager::detectSystemTheme()
{
#if defined(Q_OS_WIN)
    // 读取 Windows 注册表判断系统主题
    QSettings settings(
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        QSettings::NativeFormat);
    bool useLightTheme = settings.value("AppsUseLightTheme", 1).toBool();
    return useLightTheme ? AppTheme::Light : AppTheme::Dark;
#else
    // 非 Windows 平台：使用 Qt 的配色方案检测
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Dark)
        return AppTheme::Dark;
    return AppTheme::Light;
#endif
}

AppTheme ThemeManager::effectiveTheme()
{
    AppTheme current = instance().m_currentTheme;
    if (current == AppTheme::System) {
        return detectSystemTheme();
    }
    return current;
}

AppTheme ThemeManager::currentTheme()
{
    return instance().m_currentTheme;
}

// ─────────────────────────────────────────────────────────
//  主题切换
// ─────────────────────────────────────────────────────────

void ThemeManager::setTheme(AppTheme theme)
{
    if (m_currentTheme == theme)
        return;

    m_currentTheme = theme;
    applyTheme(effectiveTheme());
    emit themeChanged(effectiveTheme());
}

void ThemeManager::toggleTheme()
{
    AppTheme effective = effectiveTheme();
    AppTheme next = (effective == AppTheme::Dark) ? AppTheme::Light : AppTheme::Dark;
    setTheme(next);
}

// ─────────────────────────────────────────────────────────
//  应用 QSS
// ─────────────────────────────────────────────────────────

void ThemeManager::applyTheme(AppTheme theme)
{
    loadStyleSheet(theme);
}

void ThemeManager::loadStyleSheet(AppTheme theme)
{
    QString qssPath;
    if (theme == AppTheme::Dark)
        qssPath = ":/styles/dark.qss";
    else
        qssPath = ":/styles/light.qss";

    QFile file(qssPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "ThemeManager: Failed to load stylesheet:" << qssPath;
        return;
    }

    QTextStream stream(&file);
    QString styleSheet = stream.readAll();
    file.close();

    qApp->setStyleSheet(styleSheet);
    qDebug() << "ThemeManager: Applied theme" << ((theme == AppTheme::Dark) ? "Dark" : "Light");
}

// ─────────────────────────────────────────────────────────
//  主题图标
// ─────────────────────────────────────────────────────────

QIcon ThemeManager::themedIcon(const QString &name)
{
    AppTheme theme = effectiveTheme();
    QString prefix = (theme == AppTheme::Dark) ? "dark" : "light";
    QString path = QString(":/icons/%1/%2.svg").arg(prefix).arg(name);
    return QIcon(path);
}
