# WindyPics 项目记忆

## 项目概述
- 名称：WindyPics - 相册图片查看器
- 技术栈：C++17, Qt 6.8.3, CMake 3.21+
- 构建：MinGW (mingw1310_64), CMake + Ninja/Make

## 目录结构
```
WindyPics/
├── CMakeLists.txt
├── main.cpp               # 入口
├── MainWindow.h/cpp       # 主窗口框架
├── ThumbnailGrid.h/cpp    # 缩略图网格
├── ImageViewer.h/cpp      # 图片查看器
├── FolderTree.h/cpp       # 文件夹树
├── SlideshowManager.h/cpp # 幻灯片播放
├── ExifPanel.h/cpp        # EXIF 面板
├── ThemeManager.h/cpp     # 主题管理
├── Worker.h/cpp           # 后台任务
├── Utils/ImageUtils.h/cpp # 图片工具
└── resources/
    ├── windy.qrc
    └── styles/{light,dark}.qss
```

## 构建命令

### 方式一：PowerShell 一键构建（推荐）
```powershell
.\build.ps1              # 配置→编译→部署→封装
.\build.ps1 run           # 全流程 + 启动
.\build.ps1 clean        # 清理build/后重建
.\build.ps1 rebuild      # 清理build/+dist/后完全重建
.\build.ps1 dist          # 仅重新封装dist（不编译）
.\build.ps1 configure     # 仅CMake配置
```

### 方式二：VSCode
- Ctrl+Shift+B: 默认"Build & Run" = `build.ps1 run`（全流程一键）
- F5: 构建 + 调试运行

### 方式三：手动 CMake
```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"
cmake --build build --config Release -j 8
windeployqt build/WindyPics.exe
```

## VSCode 配置文件
| 文件 | 用途 |
|------|------|
| build.ps1 | 自动检测 Qt6 路径 + CMake 配置 + 编译 |
| .vscode/tasks.json | Ctrl+Shift+B 构建任务 + 错误匹配器 |
| .vscode/c_cpp_properties.json | IntelliSense (compile_commands.json) |
| .vscode/launch.json | F5 调试 (MSVC cppvsdbg / MinGW GDB) |
| .vscode/settings.json | 编辑器设置 (.qss/.ui/.qrc 关联)

## 自绘 UI 元件（ComboEdit / SpinEdit）
- **原则**：Qt 6.8.3 Windows 上 QComboBox/QSpinBox 的 QSS 子控件样式不可靠（原生弹出框灰框、3D 按钮），优先使用自绘方案
- **ComboEdit**：QWidget(frame) + QLabel(text) + QLabel(▼) + QListWidget(popup, FramelessWindowHint)
- **SpinEdit**：QLineEdit + 两个 QPushButton(▲/▼)
- **QListWidget 选中持久化**：Qt::NoFocus + 内联 styleSheet 仅设 :selected 蓝底白字
- 所有自定义元件用 objectName 匹配 QSS，不写内联 styleSheet
- 技能文件：`.workbuddy/skills/qt-custom-widgets.md`
- Agent 配置：`.workbuddy/agent.yaml`

## 已知陷阱速查
- PowerShell 5.1 中文需要 UTF-8 BOM；tasks.json 用 pwsh.exe
- QSlider handle 裁剪 → QSlider 整体加 padding+min-height
- 全局 eventFilter 用于 popup 外部点击关闭
- CMakeLists.txt 设 CMAKE_EXPORT_COMPILE_COMMANDS=ON
- **model guard 必须用 rowCount()**：加入文件夹后 rowCount > m_paths.size()，所有超过 member 的行被拒绝
- **FolderTree 构造器不能自动 setRootPath**：setCurrentIndex 触发 clicked 信号抢占 loadSettings
- **onFolderSelected 需同步 m_folderTree->setRootPath()**：否则左侧树不选中当前文件夹
- **菜单 action 必须 connect**：setupMenuBar 中 m_openAction 容易漏（工具栏版本有连接）
- 缩略图异步加载：QtConcurrent::run + 16ms throttle timer + signalFullReset 统一通知
- **ThumbnailGrid 防陈旧回调**：m_loadGeneration 计数器，signalFullReset 前检查是否过期
- **MainWindow 启动不硬编码 Pictures**：构造器中移除 QTimer::singleShot 加载，统一由 loadSettings 管理
- **SlideshowManager shuffle**：初始 m_shufflePos = -1（advanceIndex 先 ++ 再使用，确保不掉首张）
- **ImageViewer::resetTransform** 前必须调用 cleanupAnimations()，否则残留动画干扰新 pixmap
- **旋转/翻转需跳过淡入淡出**：applyCurrentTransform(false)，仅 loadImage 时用 animate=true
- **zoomToFit 每次更新 sceneRect**：m_scene->setSceneRect(m_pixmapItem->boundingRect())，旋转后宽高互换
- **全屏状态同步**：MainWindow::onRequestFullScreen 中 m_imageViewer->setFullScreen(enter)
- **主题切换需刷新所有 action 图标**：refreshAllIcons() + ImageViewer::refreshIcons()
- **QSS 文件末尾规则必须有闭合 `}`**：缺失会导致相邻规则被吞并
- **应用图标**：favicon.ico 通过 QRC + .rc 双重嵌入，app.setWindowIcon(":/favicon.ico")
- **dist 封装**：build.ps1 v2.0 自动 windeployqt → copy → 清理 .ilk/.pdb/.exp/.lib
