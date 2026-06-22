<p align="center">
  <img src="resources/icons/favicon.svg" width="80" alt="WindyPics">
</p>

<h1 align="center">WindyPics</h1>
<p align="center">一个轻量的本地图片查看器，基于 Qt 6.8 + C++17</p>

---

## 有啥功能

- **文件夹浏览** — 左侧目录树，点一下就能切文件夹，支持递归扫描子目录
- **缩略图网格** — 名字/大小可调，按名称/日期/大小排序，异步加载不卡 UI
- **图片查看** — 滚轮缩放、拖拽平移、旋转 90°、水平/垂直翻转，全屏切换
- **幻灯片播放** — 定时自动切图，支持随机顺序和间隔设置
- **EXIF 面板** — 内置 JPEG EXIF 解析器（不依赖第三方库），读取相机型号、光圈快门 ISO 等
- **暗黑/明亮主题** — 两套 QSS + 双色 SVG 图标，Ctrl+T 一键切换
- **基础文件操作** — 复制、移动、删除（移入回收站）、重命名，拖放支持

## 跑起来

### 前置条件

- Qt 6.8+ (MinGW 或 MSVC)
- CMake 3.21+
- C++17 编译器

### 一键构建 (PowerShell)

```powershell
.\build.ps1           # 配置 → 编译 → 部署 → 打包到 dist/
.\build.ps1 run        # 全流程 + 启动
.\build.ps1 rebuild    # 清理干净完全重建
```

脚本会自动检测 Qt6 安装路径（环境变量 `Qt6_DIR` → PATH → `C:\Qt\` 目录扫描），不需要手动配。

### VSCode

Ctrl+Shift+B 直接跑全流程，F5 调试启动。

### 手动构建

```bash
cmake -S . -B build -G "MinGW Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"
cmake --build build --config Release -j 8
windeployqt build/WindyPics.exe
```

编译好的 `dist/WindyPics/` 就是可直接分发的绿色包，拷走就能跑。

## 项目结构

```
WindyPics/
├── main.cpp                  # 入口
├── MainWindow.h/cpp          # 主窗口（粘合层，模式切换）
├── ThumbnailGrid.h/cpp       # 缩略图网格（自定义 Model + Delegate）
├── ImageViewer.h/cpp         # 图片查看器（QGraphicsView）
├── FolderTree.h/cpp          # 文件夹树（QFileSystemModel）
├── SlideshowManager.h/cpp    # 幻灯片管理器
├── ExifPanel.h/cpp           # EXIF 面板 + JPEG 解析器
├── ThemeManager.h/cpp        # 主题管理
├── SettingsDialog.h/cpp      # 设置对话框（含自绘 SpinEdit/ComboEdit）
├── Worker.h/cpp              # 后台线程（扫描、缩略图生成）
├── LogManager.h/cpp          # 日志系统
├── LogPanel.h/cpp            # 日志面板
├── Utils/ImageUtils.h/cpp    # 图片工具（加载、缩略图、缓存）
├── resources/
│   ├── windy.qrc             # Qt 资源文件
│   ├── windy.rc              # Windows 图标嵌入
│   ├── styles/               # dark.qss / light.qss
│   └── icons/                # SVG 图标（dark/light 各一套）
└── build.ps1                 # 一键构建脚本
```

## 技术栈

| 层 | 选型 |
|---|---|
| 语言 | C++17 |
| 框架 | Qt 6.8.3 (Core / Gui / Widgets / Concurrent) |
| 构建 | CMake 3.21 + MinGW (mingw1310_64) |
| 图标 | 84 个 SVG（Fusion + 自绘），QSS 主题化 |
| EXIF | 自实现 JPEG TIFF/EXIF 解析（不依赖 exiv2/libexif） |

## 截图

> 如果 clone 了仓库，可以在 app 里截几张图放 `screenshots/` 目录，再补到这里。

## License

MIT
