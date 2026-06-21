/**
 * WindyPics - ThemeManager.h
 * 主题管理器：明亮/暗黑主题切换，QSS 样式表管理
 *
 * 职责：
 * - 单例模式管理全局主题状态
 * - 加载编译进 qrc 的 QSS 样式表
 * - 提供主题切换信号，通知所有组件更新
 */

#pragma once

#include <QObject>
#include <QString>
#include <QColor>
#include <QIcon>

/** 主题枚举 */
enum class AppTheme : quint8 {
    Light,   // 明亮主题
    Dark,    // 暗黑主题
    System   // 跟随系统
};

/**
 * ThemeManager - 全局主题单例
 *
 * 使用方式：
 *   ThemeManager::instance().toggleTheme();
 *   connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &MyWidget::onThemeChanged);
 */
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    /// 获取单例实例
    static ThemeManager &instance();

    /// 获取当前有效主题（System 会被解析为实际主题）
    static AppTheme effectiveTheme();

    /// 获取当前用户选择的主题设置
    static AppTheme currentTheme();

    /// 设置并应用主题
    void setTheme(AppTheme theme);

    /// 切换明暗主题（Light <-> Dark）
    void toggleTheme();

    /// 根据当前主题获取图标路径
    static QIcon themedIcon(const QString &name);

    /// 应用当前主题的 QSS 样式表到整个应用
    void applyTheme(AppTheme theme);

    // ── 主题色常量 ──────────────────────────────────────
    struct Colors {
        // 亮色主题
        static inline const QColor LightBg        { 0xF5, 0xF5, 0xF5 };
        static inline const QColor LightSurface   { 0xFF, 0xFF, 0xFF };
        static inline const QColor LightText      { 0x1A, 0x1A, 0x1A };
        static inline const QColor LightTextSec   { 0x66, 0x66, 0x66 };
        static inline const QColor LightBorder    { 0xE0, 0xE0, 0xE0 };

        // 暗色主题
        static inline const QColor DarkBg         { 0x1E, 0x1E, 0x2E };
        static inline const QColor DarkSurface    { 0x2B, 0x2B, 0x3C };
        static inline const QColor DarkText       { 0xE0, 0xE0, 0xE0 };
        static inline const QColor DarkTextSec    { 0xA0, 0xA0, 0xB0 };
        static inline const QColor DarkBorder     { 0x3E, 0x3E, 0x50 };

        // 通用强调色
        static inline const QColor Accent         { 0x4F, 0xA0, 0xE8 };  // 柔蓝
        static inline const QColor AccentHover    { 0x6A, 0xB8, 0xF4 };
        static inline const QColor Danger         { 0xE8, 0x4F, 0x4F };
        static inline const QColor Success        { 0x4F, 0xE8, 0x8F };
    };

signals:
    /// 主题已切换（参数为应用后的主题）
    void themeChanged(AppTheme theme);

private:
    explicit ThemeManager(QObject *parent = nullptr);
    ~ThemeManager() override = default;

    ThemeManager(const ThemeManager &) = delete;
    ThemeManager &operator=(const ThemeManager &) = delete;

    /// 从 qrc 资源加载 QSS 文件并应用到全局
    void loadStyleSheet(AppTheme theme);

    /// 根据系统主题设置（Windows 注册表）判断当前系统主题
    static AppTheme detectSystemTheme();

    AppTheme m_currentTheme = AppTheme::System;
};
