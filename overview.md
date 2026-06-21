# Session 蒸馏报告

## 产出文件

| 文件 | 用途 |
|------|------|
| `.workbuddy/skills/qt-custom-widgets.md` | 自绘 UI 元件开发规范（ComboEdit / SpinEdit / QListWidget 选中持久化） |
| `.workbuddy/agent.yaml` | Agent 配置，自动加载 qt-custom-widgets 技能 |
| `.workbuddy/memory/MEMORY.md` | 项目记忆（已更新自绘 UI 原则和已知陷阱速查表） |
| `.workbuddy/memory/2026-06-21.md` | 当日工作日志（已追加 session 蒸馏记录） |

## 核心经验沉淀

1. **Qt 6.8.3 Windows 上 QComboBox/QSpinBox 的 QSS 子控件不可靠** — 自绘是唯一可靠路径
2. **ComboEdit** — QWidget frame + QLabel text + QLabel ▼ + QListWidget popup (FramelessWindowHint)
3. **SpinEdit** — QLineEdit + ▲/▼ QPushButton，Expanding 自适应宽度
4. **QListWidget 选中持久化** — NoFocus + 内联 :selected 三态
5. **全局 eventFilter** — 弹出框外部点击关闭
6. **QSlider handle 裁剪** — 整体加 padding + min-height
7. **PowerShell 5.1 中文** — 必须 UTF-8 BOM

以后创建类似 Qt 自定义控件时，Agent 将自动加载 qt-custom-widgets 技能，优先采用自绘方案。
