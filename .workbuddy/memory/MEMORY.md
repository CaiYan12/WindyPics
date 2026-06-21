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
.\build.ps1              # 默认构建
.\build.ps1 clean        # 清理后构建
.\build.ps1 rebuild      # 完全重建
```

### 方式二：VSCode
- Ctrl+Shift+B: 构建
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
