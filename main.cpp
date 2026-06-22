/**
 * WindyPics - 相册图片查看器
 * main.cpp - 应用程序入口
 *
 * 职责：初始化 QApplication、加载样式、解析命令行参数、启动主窗口
 */

#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QFile>
#include <QDebug>
#include <QCommandLineParser>

#include "MainWindow.h"
#include "ThemeManager.h"
#include "LogManager.h"
#include "Utils/ImageUtils.h"

int main(int argc, char *argv[])
{
    // ── 高 DPI 缩放策略 (Qt6 默认已处理，显式确保) ──────────
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication app(argc, argv);

    // ── 应用元信息 ──────────────────────────────────────────
    app.setApplicationName("WindyPics");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("WindyPics");
    app.setOrganizationDomain("windypics.local");

    // ── 应用图标 ────────────────────────────────────────────
    app.setWindowIcon(QIcon(":/favicon.ico"));

    // ── 命令行参数 ──────────────────────────────────────────
    QCommandLineParser parser;
    parser.setApplicationDescription("WindyPics - 相册图片查看器");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption debugOption(
        QStringList() << "d" << "debug",
        "启用调试日志面板");
    parser.addOption(debugOption);

    parser.process(app);

    bool debugMode = parser.isSet(debugOption);

    // ── 确保 Fusion 风格（统一跨平台外观） ──────────────────
    app.setStyle(QStyleFactory::create("Fusion"));

    // ── 创建必要的数据目录 ──────────────────────────────────
    const QString cachePath = ImageUtils::thumbnailCachePath();
    QDir().mkpath(cachePath);

    // ── 初始化日志管理器 ────────────────────────────────────
    LogManager &log = LogManager::instance();
    if (debugMode) {
        log.setPanelEnabled(true);
    }
    log.info("App", QString("WindyPics v%1 starting...").arg(app.applicationVersion()));
    log.info("App", "Cache path: " + cachePath);
    if (debugMode) {
        log.info("App", "Debug mode enabled - log panel active");
    }

    // ── 初始化主题管理器 ────────────────────────────────────
    ThemeManager &theme = ThemeManager::instance();
    theme.applyTheme(ThemeManager::currentTheme());
    log.info("App", "Theme applied");

    // ── 创建并显示主窗口 ────────────────────────────────────
    MainWindow mainWindow(debugMode);
    mainWindow.setWindowTitle("WindyPics");
    mainWindow.resize(1920, 1200);
    mainWindow.show();

    log.info("App", "Main window shown");

    int ret = app.exec();

    // ── 程序退出时自动保存日志 ──────────────────────────────
    log.info("App", "WindyPics shutting down...");
    // LogManager 析构时会自动调用 saveToFile

    return ret;
}
