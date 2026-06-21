/**
 * WindyPics - SettingsDialog.h
 * 设置对话框：左侧导航 + 右侧 QStackedWidget
 *
 * 分类：常规 / 界面 / 幻灯片 / 缓存 / 文件操作
 */

#pragma once

#include <QDialog>
#include <QListWidget>
#include <QStackedWidget>
#include <QDialogButtonBox>
#include <QSettings>
#include <QCheckBox>
#include <QSlider>
#include <QComboBox>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QSpinBox>
#include <QGroupBox>
#include <QColor>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>

// ─────────────────────────────────────────────────────────
//  SpinEdit — 扁平化数字输入控件（替代 QSpinBox）
// ─────────────────────────────────────────────────────────

class SpinEdit : public QWidget
{
    Q_OBJECT
public:
    explicit SpinEdit(QWidget *parent = nullptr);

    int  value() const;
    void setValue(int v);
    void setRange(int min, int max);
    void setSuffix(const QString &suffix);

signals:
    void valueChanged(int v);

private slots:
    void onUp();
    void onDown();

private:
    void updateText();
    QLineEdit   *m_edit;
    QPushButton *m_btnUp;
    QPushButton *m_btnDown;
    int          m_min = 0;
    int          m_max = 100;
    int          m_value = 0;
    QString      m_suffix;
};

// ─────────────────────────────────────────────────────────
//  ComboEdit — 扁平化下拉选择控件（替代 QComboBox）
// ─────────────────────────────────────────────────────────

class ComboEdit : public QWidget
{
    Q_OBJECT
public:
    explicit ComboEdit(QWidget *parent = nullptr);

    void addItem(const QString &text, const QVariant &data = QVariant());
    int  currentIndex() const;
    void setCurrentIndex(int idx);
    QVariant currentData() const;
    int  findData(const QVariant &data) const;
    int  count() const;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void currentIndexChanged(int idx);

private:
    void showPopup();
    void onItemClicked(int idx);
    void updateText();

    struct Item {
        QString  text;
        QVariant data;
    };

    QLabel       *m_label;
    QListWidget  *m_popup;
    QList<Item>   m_items;
    int           m_currentIdx = -1;
};

// ─────────────────────────────────────────────────────────
//  SettingsDialog
// ─────────────────────────────────────────────────────────

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog() override = default;

signals:
    /// 点击"应用"时发出，主窗口监听以热更新部分设置
    void settingsApplied();

private slots:
    void onPageChanged(int row);
    void onOkClicked();
    void onApplyClicked();
    void onCancelClicked();
    void onColorButtonClicked();
    void onCachePathBrowse();
    void onClearCache();

private:
    void setupUi();
    void loadFromSettings();
    void saveToSettings();

    // ── 左侧导航 ────────────────────────────────────────
    QListWidget    *m_navList;

    // ── 右侧页面栈 ──────────────────────────────────────
    QStackedWidget *m_pages;

    // ── 底部按钮 ────────────────────────────────────────
    QDialogButtonBox *m_btnBox;

    // ═════════════════════════════════════════════════════
    //  常规页面 (page 0)
    // ═════════════════════════════════════════════════════
    QCheckBox *m_chkRestoreDir;
    QCheckBox *m_chkStartupFixedDir;
    QLineEdit *m_editDefaultDir;
    QPushButton *m_btnBrowseDefaultDir;
    QCheckBox *m_chkStartFullscreen;
    QPushButton *m_btnBgColor;
    QColor       m_viewerBgColor;
    ComboEdit   *m_cmbLanguage;

    // ═════════════════════════════════════════════════════
    //  界面页面 (page 1)
    // ═════════════════════════════════════════════════════
    ComboEdit   *m_cmbTheme;
    QSlider     *m_sldThumbSpacing;
    QLabel      *m_lblThumbSpacing;
    QSlider     *m_sldThumbSize;
    QLabel      *m_lblThumbSize;
    QCheckBox   *m_chkShowExt;
    QCheckBox   *m_chkStatusResolution;

    // ═════════════════════════════════════════════════════
    //  幻灯片页面 (page 2)
    // ═════════════════════════════════════════════════════
    SpinEdit    *m_spnInterval;
    ComboEdit   *m_cmbTransition;
    QCheckBox   *m_chkSlideshowRandom;
    QCheckBox   *m_chkSlideshowLoop;

    // ═════════════════════════════════════════════════════
    //  缓存页面 (page 3)
    // ═════════════════════════════════════════════════════
    QCheckBox   *m_chkDiskCache;
    QLineEdit   *m_editCachePath;
    QPushButton *m_btnCacheBrowse;
    SpinEdit    *m_spnDiskCacheMB;
    SpinEdit    *m_spnMemoryCache;

    // ═════════════════════════════════════════════════════
    //  文件操作页面 (page 5)
    // ═════════════════════════════════════════════════════
    QCheckBox   *m_chkConfirmDelete;
    QCheckBox   *m_chkAutoSaveTransform;
    QCheckBox   *m_chkPreserveMetadata;

    // ── 辅助方法 ────────────────────────────────────────
    void updateColorButton();
    QWidget *createPageGeneral();
    QWidget *createPageTheme();
    QWidget *createPageAppearance();
    QWidget *createPageSlideshow();
    QWidget *createPageCache();
    QWidget *createPageFileOps();
};
