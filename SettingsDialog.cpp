/**
 * WindyPics - SettingsDialog.cpp
 * 设置对话框实现
 */

#include "SettingsDialog.h"

#include <QColorDialog>
#include <QFileDialog>
#include <QStandardPaths>
#include <QDir>
#include <QStyle>
#include <QApplication>
#include <QMessageBox>
#include <QKeyEvent>
#include <QListView>
#include <QEvent>
#include <QMouseEvent>
#include <QPixmapCache>

#include "Utils/ImageUtils.h"

// ═════════════════════════════════════════════════════════
//  SpinEdit 实现 — 扁平化数字输入控件
// ═════════════════════════════════════════════════════════

SpinEdit::SpinEdit(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    m_edit = new QLineEdit(this);
    m_edit->setReadOnly(true);
    m_edit->setAlignment(Qt::AlignCenter);
    m_edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // 不设固定样式，由 QLineEdit 继承应用主题 QSS
    m_edit->setObjectName("spinEditLine");

    auto *btnFrame = new QWidget(this);
    btnFrame->setObjectName("spinEditBtnFrame");
    btnFrame->setFixedWidth(22);
    btnFrame->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    auto *btnLayout = new QVBoxLayout(btnFrame);
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->setSpacing(0);

    m_btnUp = new QPushButton("\u25B2", btnFrame);
    m_btnDown = new QPushButton("\u25BC", btnFrame);
    m_btnUp->setObjectName("spinEditUp");
    m_btnDown->setObjectName("spinEditDown");

    btnLayout->addWidget(m_btnUp);
    btnLayout->addWidget(m_btnDown);

    layout->addWidget(m_edit);
    layout->addWidget(btnFrame);

    connect(m_btnUp, &QPushButton::clicked, this, &SpinEdit::onUp);
    connect(m_btnDown, &QPushButton::clicked, this, &SpinEdit::onDown);

    m_edit->installEventFilter(this);
    updateText();
}

int SpinEdit::value() const { return m_value; }

void SpinEdit::setValue(int v)
{
    v = qBound(m_min, v, m_max);
    if (v != m_value) {
        m_value = v;
        updateText();
    }
}

void SpinEdit::setRange(int min, int max)
{
    m_min = min;
    m_max = max;
    m_value = qBound(m_min, m_value, m_max);
    updateText();
}

void SpinEdit::setSuffix(const QString &suffix)
{
    m_suffix = suffix;
    updateText();
}

void SpinEdit::onUp()
{
    if (m_value < m_max) {
        ++m_value;
        updateText();
        emit valueChanged(m_value);
    }
}

void SpinEdit::onDown()
{
    if (m_value > m_min) {
        --m_value;
        updateText();
        emit valueChanged(m_value);
    }
}

void SpinEdit::updateText()
{
    m_edit->setText(QString::number(m_value) + m_suffix);
}

// ═════════════════════════════════════════════════════════
//  ComboEdit 实现 — 扁平化下拉选择控件
// ═════════════════════════════════════════════════════════

ComboEdit::ComboEdit(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 带边框的外框作为整体点击区域
    auto *frame = new QWidget(this);
    frame->setObjectName("comboEditFrame");
    frame->setCursor(Qt::PointingHandCursor);
    auto *frameLayout = new QHBoxLayout(frame);
    frameLayout->setContentsMargins(8, 4, 4, 4);
    frameLayout->setSpacing(0);

    m_label = new QLabel(frame);
    m_label->setObjectName("comboEditLabel");
    m_label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto *arrow = new QLabel("\u25BC", frame);
    arrow->setObjectName("comboEditArrow");
    arrow->setFixedWidth(18);
    arrow->setAlignment(Qt::AlignCenter);

    frameLayout->addWidget(m_label);
    frameLayout->addWidget(arrow);
    layout->addWidget(frame);

    m_popup = new QListWidget();
    m_popup->setObjectName("comboEditPopup");
    m_popup->setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
    m_popup->setFrameShape(QFrame::NoFrame);
    m_popup->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_popup->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    // 点击整个 frame 区域均可展开下拉
    frame->installEventFilter(this);

    connect(m_popup, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        onItemClicked(m_popup->row(item));
    });

    m_popup->installEventFilter(this);
    updateText();
}

void ComboEdit::addItem(const QString &text, const QVariant &data)
{
    m_items.append({text, data});
    auto *it = new QListWidgetItem(text);
    it->setFlags(it->flags() & ~Qt::ItemIsSelectable);
    m_popup->addItem(it);
    if (m_currentIdx < 0) {
        m_currentIdx = 0;
        updateText();
    }
}

int ComboEdit::currentIndex() const { return m_currentIdx; }

void ComboEdit::setCurrentIndex(int idx)
{
    if (idx >= 0 && idx < m_items.size()) {
        m_currentIdx = idx;
        updateText();
        emit currentIndexChanged(idx);
    }
}

QVariant ComboEdit::currentData() const
{
    if (m_currentIdx >= 0 && m_currentIdx < m_items.size())
        return m_items[m_currentIdx].data;
    return QVariant();
}

int ComboEdit::findData(const QVariant &data) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].data == data) return i;
    }
    return -1;
}

int ComboEdit::count() const { return m_items.size(); }

void ComboEdit::showPopup()
{
    m_popup->clearSelection();
    m_popup->setCurrentRow(-1);

    int itemHeight = 32;
    int maxVisible = 8;
    int h = qMin(m_items.size(), maxVisible) * itemHeight + 12;
    m_popup->setFixedSize(width(), h);

    QPoint pos = mapToGlobal(QPoint(0, height()));
    m_popup->move(pos);
    m_popup->show();
    m_popup->setFocus();

    // 全局过滤器：点击外部任意位置关闭弹窗
    QApplication::instance()->installEventFilter(this);
}

void ComboEdit::onItemClicked(int idx)
{
    QApplication::instance()->removeEventFilter(this);
    m_popup->hide();
    setCurrentIndex(idx);
}

void ComboEdit::updateText()
{
    if (m_currentIdx >= 0 && m_currentIdx < m_items.size())
        m_label->setText(m_items[m_currentIdx].text);
    else
        m_label->setText(QString());
}

bool ComboEdit::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() != QEvent::MouseButtonPress)
        return QWidget::eventFilter(obj, event);

    auto *me = static_cast<QMouseEvent *>(event);
    QPoint gp = me->globalPosition().toPoint();
    QRect popupGeo(m_popup->mapToGlobal(QPoint(0, 0)), m_popup->size());
    bool insidePopup = popupGeo.contains(gp);

    if (m_popup->isVisible()) {
        // 弹窗可见时：点击弹窗内部 → 交给 itemClicked 处理；点击外部 → 关闭
        if (!insidePopup) {
            QApplication::instance()->removeEventFilter(this);
            m_popup->hide();
            return true;
        }
        return false;
    } else {
        // 弹窗隐藏时：点击 ComboEdit 内部任意位置 → 展开
        QWidget *w = qobject_cast<QWidget *>(obj);
        if (w && isAncestorOf(w)) {
            showPopup();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

// ═════════════════════════════════════════════════════════
//  SettingsDialog 构造
// ═════════════════════════════════════════════════════════

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("WindyPics 设置");
    resize(680, 480);
    setMinimumSize(600, 400);

    setupUi();
    loadFromSettings();

    // 默认显示第一页
    m_navList->setCurrentRow(0);
}

// ═════════════════════════════════════════════════════════
//  UI 搭建
// ═════════════════════════════════════════════════════════

void SettingsDialog::setupUi()
{
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(8);

    // ── 左侧导航 ────────────────────────────────────────
    m_navList = new QListWidget(this);
    m_navList->setFixedWidth(140);
    m_navList->addItem("常规");
    m_navList->addItem("主题");
    m_navList->addItem("界面");
    m_navList->addItem("幻灯片");
    m_navList->addItem("缓存");
    m_navList->addItem("文件操作");

    mainLayout->addWidget(m_navList);
    m_navList->setFocusPolicy(Qt::NoFocus);
    // 仅强制选中状态为蓝底白字（双主题统一）；hover 由全局 QSS 控制
    m_navList->setStyleSheet(
        "QListWidget::item:selected { background: #4FA0E8; color: #FFFFFF; }"
        "QListWidget::item:selected:!active { background: #4FA0E8; color: #FFFFFF; }"
        "QListWidget::item:selected:hover { background: #4FA0E8; color: #FFFFFF; }"
    );

    // ── 右侧页面 + 按钮 ─────────────────────────────────
    auto *rightLayout = new QVBoxLayout();
    rightLayout->setSpacing(8);

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(createPageGeneral());     // 0 - 常规
    m_pages->addWidget(createPageTheme());       // 1 - 主题
    m_pages->addWidget(createPageAppearance());  // 2 - 界面
    m_pages->addWidget(createPageSlideshow());   // 3 - 幻灯片
    m_pages->addWidget(createPageCache());       // 4 - 缓存
    m_pages->addWidget(createPageFileOps());     // 5 - 文件操作

    rightLayout->addWidget(m_pages, 1);

    // 底部按钮
    m_btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply,
        this);
    m_btnBox->button(QDialogButtonBox::Ok)->setText("确定");
    m_btnBox->button(QDialogButtonBox::Cancel)->setText("取消");
    m_btnBox->button(QDialogButtonBox::Apply)->setText("应用");

    rightLayout->addWidget(m_btnBox);

    mainLayout->addLayout(rightLayout, 1);

    // ── 信号连接 ────────────────────────────────────────
    connect(m_navList, &QListWidget::currentRowChanged,
            this, &SettingsDialog::onPageChanged);
    connect(m_btnBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onOkClicked);
    connect(m_btnBox, &QDialogButtonBox::rejected, this, &SettingsDialog::onCancelClicked);
    connect(m_btnBox->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SettingsDialog::onApplyClicked);
}

// ═════════════════════════════════════════════════════════
//  创建五大页面
// ═════════════════════════════════════════════════════════

QWidget *SettingsDialog::createPageGeneral()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    // 启动行为
    auto *grpStart = new QGroupBox("启动行为", page);
    auto *formStart = new QFormLayout(grpStart);

    m_chkRestoreDir = new QCheckBox("启动时恢复上次浏览的文件夹", page);
    m_chkRestoreDir->setChecked(true);
    formStart->addRow(m_chkRestoreDir);

    m_chkStartupFixedDir = new QCheckBox("启动时打开指定目录", page);
    formStart->addRow(m_chkStartupFixedDir);

    // 互斥：勾选一个自动取消另一个
    connect(m_chkRestoreDir, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked) m_chkStartupFixedDir->setChecked(false);
    });
    connect(m_chkStartupFixedDir, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked) m_chkRestoreDir->setChecked(false);
        m_editDefaultDir->setEnabled(checked);
        m_btnBrowseDefaultDir->setEnabled(checked);
    });

    // 默认目录（选择行）
    auto *dirRow = new QHBoxLayout();
    m_editDefaultDir = new QLineEdit(page);
    m_editDefaultDir->setPlaceholderText("请选择默认打开的文件夹...");
    m_editDefaultDir->setReadOnly(true);
    m_editDefaultDir->setEnabled(false);
    dirRow->addWidget(m_editDefaultDir);

    m_btnBrowseDefaultDir = new QPushButton("浏览...", page);
    m_btnBrowseDefaultDir->setFixedWidth(60);
    m_btnBrowseDefaultDir->setEnabled(false);
    m_btnBrowseDefaultDir->setCursor(Qt::PointingHandCursor);
    connect(m_btnBrowseDefaultDir, &QPushButton::clicked, this, [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, "选择默认目录",
            m_editDefaultDir->text(), QFileDialog::ShowDirsOnly);
        if (!dir.isEmpty()) {
            m_editDefaultDir->setText(QDir::toNativeSeparators(dir));
        }
    });
    dirRow->addWidget(m_btnBrowseDefaultDir);
    formStart->addRow("默认目录:", dirRow);

    m_chkStartFullscreen = new QCheckBox("启动时自动全屏", page);
    formStart->addRow(m_chkStartFullscreen);

    layout->addWidget(grpStart);

    // 外观
    auto *grpViewer = new QGroupBox("图片查看器", page);
    auto *formViewer = new QFormLayout(grpViewer);

    auto *colorRow = new QHBoxLayout();
    m_btnBgColor = new QPushButton(page);
    m_btnBgColor->setFixedSize(40, 24);
    m_btnBgColor->setCursor(Qt::PointingHandCursor);
    m_btnBgColor->setToolTip("点击选择背景色");
    connect(m_btnBgColor, &QPushButton::clicked, this, &SettingsDialog::onColorButtonClicked);
    colorRow->addWidget(m_btnBgColor);
    colorRow->addStretch();
    formViewer->addRow("背景色:", colorRow);

    m_cmbLanguage = new ComboEdit(page);
    m_cmbLanguage->addItem("跟随系统", "");
    m_cmbLanguage->addItem("简体中文", "zh_CN");
    m_cmbLanguage->addItem("English", "en_US");
    formViewer->addRow("语言:", m_cmbLanguage);

    layout->addWidget(grpViewer);
    layout->addStretch();

    return page;
}

QWidget *SettingsDialog::createPageTheme()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *grp = new QGroupBox("主题选择", page);
    auto *form = new QFormLayout(grp);

    m_cmbTheme = new ComboEdit(page);
    m_cmbTheme->addItem("暗黑 (Dark)", "dark");
    m_cmbTheme->addItem("明亮 (Light)", "light");
    form->addRow("当前主题:", m_cmbTheme);

    auto *hintLabel = new QLabel("点击应用按钮即可实时预览主题效果。", page);
    hintLabel->setStyleSheet("color: #888; font-size: 11px; padding-top: 8px;");
    form->addRow(hintLabel);

    layout->addWidget(grp);
    layout->addStretch();

    return page;
}

QWidget *SettingsDialog::createPageAppearance()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    // 缩略图
    auto *grpThumb = new QGroupBox("缩略图", page);
    auto *formThumb = new QFormLayout(grpThumb);

    m_sldThumbSpacing = new QSlider(Qt::Horizontal, page);
    m_sldThumbSpacing->setRange(2, 20);
    m_lblThumbSpacing = new QLabel("8", page);
    auto *spacingRow = new QHBoxLayout();
    spacingRow->addWidget(m_sldThumbSpacing);
    spacingRow->addWidget(m_lblThumbSpacing);
    formThumb->addRow("网格间距:", spacingRow);

    m_sldThumbSize = new QSlider(Qt::Horizontal, page);
    m_sldThumbSize->setRange(64, 256);
    m_lblThumbSize = new QLabel("128", page);
    auto *sizeRow = new QHBoxLayout();
    sizeRow->addWidget(m_sldThumbSize);
    sizeRow->addWidget(m_lblThumbSize);
    formThumb->addRow("默认大小:", sizeRow);

    connect(m_sldThumbSpacing, &QSlider::valueChanged, this, [this](int v) {
        m_lblThumbSpacing->setText(QString::number(v));
    });
    connect(m_sldThumbSize, &QSlider::valueChanged, this, [this](int v) {
        m_lblThumbSize->setText(QString::number(v));
    });

    layout->addWidget(grpThumb);

    // 显示选项
    auto *grpDisp = new QGroupBox("显示选项", page);
    auto *formDisp = new QFormLayout(grpDisp);

    m_chkShowExt = new QCheckBox("显示文件扩展名", page);
    m_chkShowExt->setChecked(true);
    formDisp->addRow(m_chkShowExt);

    m_chkStatusResolution = new QCheckBox("状态栏显示图片分辨率", page);
    m_chkStatusResolution->setChecked(true);
    formDisp->addRow(m_chkStatusResolution);

    layout->addWidget(grpDisp);
    layout->addStretch();

    return page;
}

QWidget *SettingsDialog::createPageSlideshow()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *grp = new QGroupBox("幻灯片播放", page);
    auto *form = new QFormLayout(grp);

    m_spnInterval = new SpinEdit(page);
    m_spnInterval->setRange(1, 30);
    m_spnInterval->setSuffix(" 秒");
    m_spnInterval->setValue(5);
    form->addRow("默认间隔:", m_spnInterval);

    m_cmbTransition = new ComboEdit(page);
    m_cmbTransition->addItem("淡入淡出", "fade");
    m_cmbTransition->addItem("向左滑动", "slide");
    m_cmbTransition->addItem("无过渡", "none");
    form->addRow("过渡效果:", m_cmbTransition);

    m_chkSlideshowRandom = new QCheckBox("随机播放", page);
    form->addRow(m_chkSlideshowRandom);

    m_chkSlideshowLoop = new QCheckBox("播放到末尾后循环", page);
    m_chkSlideshowLoop->setChecked(true);
    form->addRow(m_chkSlideshowLoop);

    layout->addWidget(grp);
    layout->addStretch();

    return page;
}

QWidget *SettingsDialog::createPageCache()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *grp = new QGroupBox("缩略图缓存", page);
    auto *form = new QFormLayout(grp);

    m_chkDiskCache = new QCheckBox("启用磁盘缩略图缓存", page);
    m_chkDiskCache->setChecked(true);
    form->addRow(m_chkDiskCache);

    auto *pathRow = new QHBoxLayout();
    m_editCachePath = new QLineEdit(page);
    m_btnCacheBrowse = new QPushButton("浏览...", page);
    m_btnCacheBrowse->setFixedWidth(70);
    connect(m_btnCacheBrowse, &QPushButton::clicked, this, &SettingsDialog::onCachePathBrowse);
    pathRow->addWidget(m_editCachePath);
    pathRow->addWidget(m_btnCacheBrowse);
    form->addRow("缓存位置:", pathRow);

    m_spnDiskCacheMB = new SpinEdit(page);
    m_spnDiskCacheMB->setRange(50, 1000);
    m_spnDiskCacheMB->setSuffix(" MB");
    form->addRow("最大磁盘缓存:", m_spnDiskCacheMB);

    m_spnMemoryCache = new SpinEdit(page);
    m_spnMemoryCache->setRange(100, 2000);
    m_spnMemoryCache->setSuffix(" 张");
    form->addRow("内存缓存上限:", m_spnMemoryCache);

    layout->addWidget(grp);
    layout->addStretch();

    // ── 清除缓存按钮 ────────────────────────────────────
    auto *btnClearCache = new QPushButton("清除所有缓存", page);
    btnClearCache->setToolTip("清除内存缩略图缓存和磁盘缓存文件");
    btnClearCache->setCursor(Qt::PointingHandCursor);
    connect(btnClearCache, &QPushButton::clicked, this, &SettingsDialog::onClearCache);
    layout->addWidget(btnClearCache);

    return page;
}

QWidget *SettingsDialog::createPageFileOps()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *grp = new QGroupBox("文件操作", page);
    auto *form = new QFormLayout(grp);

    m_chkConfirmDelete = new QCheckBox("删除前确认", page);
    m_chkConfirmDelete->setChecked(true);
    form->addRow(m_chkConfirmDelete);

    m_chkAutoSaveTransform = new QCheckBox("旋转/翻转后自动保存", page);
    form->addRow(m_chkAutoSaveTransform);

    m_chkPreserveMetadata = new QCheckBox("复制/移动时保留EXIF元数据", page);
    m_chkPreserveMetadata->setChecked(true);
    form->addRow(m_chkPreserveMetadata);

    layout->addWidget(grp);
    layout->addStretch();

    return page;
}

// ═════════════════════════════════════════════════════════
//  页面切换
// ═════════════════════════════════════════════════════════

void SettingsDialog::onPageChanged(int row)
{
    if (row >= 0 && row < m_pages->count()) {
        m_pages->setCurrentIndex(row);
    }
}

// ═════════════════════════════════════════════════════════
//  颜色选择
// ═════════════════════════════════════════════════════════

void SettingsDialog::onColorButtonClicked()
{
    QColor color = QColorDialog::getColor(m_viewerBgColor, this, "选择图片查看器背景色");
    if (color.isValid()) {
        m_viewerBgColor = color;
        updateColorButton();
    }
}

void SettingsDialog::updateColorButton()
{
    m_btnBgColor->setStyleSheet(
        QString("QPushButton { background-color: %1; border: 2px solid #555; "
                "border-radius: 4px; } QPushButton:hover { border-color: #4FA0E8; }")
            .arg(m_viewerBgColor.name()));
}

// ═════════════════════════════════════════════════════════
//  缓存路径浏览
// ═════════════════════════════════════════════════════════

void SettingsDialog::onCachePathBrowse()
{
    QString dir = QFileDialog::getExistingDirectory(
        this, "选择缓存目录", m_editCachePath->text());
    if (!dir.isEmpty()) {
        m_editCachePath->setText(QDir::toNativeSeparators(dir));
    }
}

void SettingsDialog::onClearCache()
{
    // 清除内存缓存
    QPixmapCache::clear();

    // 清除磁盘缓存
    QString cacheDir = ImageUtils::thumbnailCachePath();
    QDir dir(cacheDir);
    if (dir.exists()) {
        QFileInfoList files = dir.entryInfoList(QDir::Files);
        for (const auto &fi : files) {
            QFile::remove(fi.absoluteFilePath());
        }
    }

    QMessageBox::information(this, "缓存已清除",
        QString("已清除所有缩略图缓存。\n\n内存缓存: 已清空\n磁盘缓存: %1 个文件已删除")
            .arg(QDir(cacheDir).entryInfoList(QDir::Files).size() > 0
                ? "部分" : "全部"));
}

// ═════════════════════════════════════════════════════════
//  加载 / 保存
// ═════════════════════════════════════════════════════════

void SettingsDialog::loadFromSettings()
{
    QSettings s;

    // ── 常规 ────────────────────────────────────────────
    bool restoreLast = s.value("General/startupRestoreLastDir", true).toBool();
    bool fixedDir = s.value("General/startupFixedDir", false).toBool();
    m_chkRestoreDir->setChecked(!fixedDir && restoreLast);
    m_chkStartupFixedDir->setChecked(fixedDir);
    m_editDefaultDir->setText(s.value("General/defaultDir", "").toString());
    m_editDefaultDir->setEnabled(fixedDir);
    m_btnBrowseDefaultDir->setEnabled(fixedDir);
    m_chkStartFullscreen->setChecked(s.value("General/startupFullscreen", false).toBool());
    m_viewerBgColor = QColor(s.value("General/viewerBgColor", "#1e1e24").toString());
    updateColorButton();
    int langIdx = m_cmbLanguage->findData(s.value("General/language", ""));
    if (langIdx >= 0) m_cmbLanguage->setCurrentIndex(langIdx);

    // ── 界面 ────────────────────────────────────────────
    int themeIdx = m_cmbTheme->findData(s.value("Appearance/theme", "dark"));
    if (themeIdx >= 0) m_cmbTheme->setCurrentIndex(themeIdx);
    m_sldThumbSpacing->setValue(s.value("Appearance/thumbnailSpacing", 8).toInt());
    m_sldThumbSize->setValue(s.value("Appearance/thumbnailSize", 128).toInt());
    m_chkShowExt->setChecked(s.value("Appearance/showExtension", true).toBool());
    m_chkStatusResolution->setChecked(s.value("Appearance/statusbarShowResolution", true).toBool());

    // ── 幻灯片 ──────────────────────────────────────────
    m_spnInterval->setValue(s.value("Slideshow/interval", 5).toInt());
    int transIdx = m_cmbTransition->findData(s.value("Slideshow/transition", "fade"));
    if (transIdx >= 0) m_cmbTransition->setCurrentIndex(transIdx);
    m_chkSlideshowRandom->setChecked(s.value("Slideshow/random", false).toBool());
    m_chkSlideshowLoop->setChecked(s.value("Slideshow/loop", true).toBool());

    // ── 缓存 ────────────────────────────────────────────
    m_chkDiskCache->setChecked(s.value("Cache/diskCacheEnabled", true).toBool());
    QString defaultCachePath = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    m_editCachePath->setText(QDir::toNativeSeparators(
        s.value("Cache/diskCachePath", defaultCachePath).toString()));
    m_spnDiskCacheMB->setValue(s.value("Cache/diskCacheMaxMB", 200).toInt());
    m_spnMemoryCache->setValue(s.value("Cache/memoryCacheLimit", 500).toInt());

    // ── 文件操作 ────────────────────────────────────────
    m_chkConfirmDelete->setChecked(s.value("FileOps/confirmDelete", true).toBool());
    m_chkAutoSaveTransform->setChecked(s.value("FileOps/autoSaveAfterTransform", false).toBool());
    m_chkPreserveMetadata->setChecked(s.value("FileOps/preserveMetadata", true).toBool());
}

void SettingsDialog::saveToSettings()
{
    QSettings s;

    // ── 常规 ────────────────────────────────────────────
    s.setValue("General/startupRestoreLastDir", !m_chkStartupFixedDir->isChecked() && m_chkRestoreDir->isChecked());
    s.setValue("General/startupFixedDir", m_chkStartupFixedDir->isChecked());
    s.setValue("General/defaultDir", m_editDefaultDir->text());
    s.setValue("General/startupFullscreen", m_chkStartFullscreen->isChecked());
    s.setValue("General/viewerBgColor", m_viewerBgColor.name());
    s.setValue("General/language", m_cmbLanguage->currentData().toString());

    // ── 界面 ────────────────────────────────────────────
    s.setValue("Appearance/theme", m_cmbTheme->currentData().toString());
    s.setValue("Appearance/thumbnailSpacing", m_sldThumbSpacing->value());
    s.setValue("Appearance/thumbnailSize", m_sldThumbSize->value());
    s.setValue("Appearance/showExtension", m_chkShowExt->isChecked());
    s.setValue("Appearance/statusbarShowResolution", m_chkStatusResolution->isChecked());

    // ── 幻灯片 ──────────────────────────────────────────
    s.setValue("Slideshow/interval", m_spnInterval->value());
    s.setValue("Slideshow/transition", m_cmbTransition->currentData().toString());
    s.setValue("Slideshow/random", m_chkSlideshowRandom->isChecked());
    s.setValue("Slideshow/loop", m_chkSlideshowLoop->isChecked());

    // ── 缓存 ────────────────────────────────────────────
    s.setValue("Cache/diskCacheEnabled", m_chkDiskCache->isChecked());
    s.setValue("Cache/diskCachePath", QDir::fromNativeSeparators(m_editCachePath->text()));
    s.setValue("Cache/diskCacheMaxMB", m_spnDiskCacheMB->value());
    s.setValue("Cache/memoryCacheLimit", m_spnMemoryCache->value());

    // ── 文件操作 ────────────────────────────────────────
    s.setValue("FileOps/confirmDelete", m_chkConfirmDelete->isChecked());
    s.setValue("FileOps/autoSaveAfterTransform", m_chkAutoSaveTransform->isChecked());
    s.setValue("FileOps/preserveMetadata", m_chkPreserveMetadata->isChecked());

    s.sync();
}

// ═════════════════════════════════════════════════════════
//  按钮槽
// ═════════════════════════════════════════════════════════

void SettingsDialog::onOkClicked()
{
    saveToSettings();
    emit settingsApplied();
    accept();
}

void SettingsDialog::onApplyClicked()
{
    saveToSettings();
    emit settingsApplied();
}

void SettingsDialog::onCancelClicked()
{
    reject();
}
