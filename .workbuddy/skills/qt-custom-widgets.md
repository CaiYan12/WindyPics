# Qt Custom Widget Skill — 自绘元件开发规范

## 触发条件
当创建设置界面、表单控件、下拉菜单、数字微调等 Qt 控件时，若 QSS 样式无法达到预期效果（尤其是 Windows 原生弹出框、QComboBox 下拉外框、QSpinBox 3D 按钮、QListWidget 选中褪色等问题），立即使用自绘方案。

## 核心自绘元件

### 1. ComboEdit（替代 QComboBox）
- **结构**：QWidget(frame) + QLabel(text) + QLabel(▼) + QListWidget(popup)
- **frame** 承载边框/圆角/背景色，通过 `objectName` 匹配 QSS
- **popup** 使用 `Qt::Popup | Qt::FramelessWindowHint`，`setFrameShape(NoFrame)`
- **弹出关闭**：showPopup 时 `installEventFilter(this)` 到 QApplication，MousePress 判断是否在 popup rect 内
- **选中防白字**：popup item 设 `~Qt::ItemIsSelectable` + showPopup 时 `clearSelection()`
- **三角位置**：▽ label 固定在 frame 右侧，不随文字移动
- API：addItem(text, data), currentIndex(), setCurrentIndex(), currentData(), findData()

### 2. SpinEdit（替代 QSpinBox）
- **结构**：QLineEdit(readonly) + 两个 QPushButton(▲/▼)
- **宽度自适应**：LineEdit 设 Expanding，buttons 设 FixedWidth(22)
- **按钮对齐**：上按钮 `border-bottom: none; border-radius: 0 4px 0 0`，下按钮 `border-radius: 0 0 4px 0`
- API：value(), setValue(), setRange(), setSuffix()

### 3. QListWidget 导航选中持久化
- `setFocusPolicy(Qt::NoFocus)` 防止失焦褪色
- 内联 styleSheet 只设 `:selected` 三态（selected / selected:!active / selected:hover）为蓝底白字
- hover 样式委托全局 QSS 的 `:hover:!selected` 按主题配色

## QSS 规则
- 所有自绘元件使用 `objectName` 选择器（如 `#comboEditFrame`、`#spinEditLine`），不写内联 styleSheet
- 两只主题文件（dark.qss / light.qss）各一套独立配色
- 边框使用 `border-*` 逐个方向声明，避免简写被全局规则覆盖

## 已知陷阱
- Qt 6.8.3 Windows QComboBox 弹出框有原生灰框，QSS 和 FramelessWindowHint 事后设置均无效 → 必须完全自绘
- QSpinBox::up-button / down-button QSS 子控件可能不生效 → 用自绘
- QSlider handle `margin: -6px 0` 可能被裁剪 → QSlider 整体加 `min-height: 20px; padding: 6px 0`
- PowerShell 5.1 需 UTF-8 BOM 才能正确解析中文；tasks.json 用 `pwsh.exe` 代替 `powershell.exe`
- CMake `CMAKE_EXPORT_COMPILE_COMMANDS=ON` 须在 CMakeLists.txt 中设置，确保 compile_commands.json 始终生成
