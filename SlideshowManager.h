/**
 * WindyPics - SlideshowManager.h
 * 幻灯片播放管理器
 *
 * 职责：
 * - 定时切换图片（1-30 秒可调）
 * - 支持过渡效果：淡入淡出、向左滑动
 * - 播放/暂停/停止控制
 * - 支持随机播放
 * - 状态栏进度显示
 */

#pragma once

#include <QObject>
#include <QTimer>
#include <QStringList>
#include <QRandomGenerator>

/**
 * SlideshowManager - 幻灯片播放逻辑
 *
 * 不负责 UI 渲染，仅管理播放状态和触发切换信号。
 * 使用 QTimer 定时器驱动切换。
 */
class SlideshowManager : public QObject
{
    Q_OBJECT

public:
    /// 过渡效果类型
    enum class Transition {
        Fade,       // 淡入淡出
        SlideLeft   // 向左滑动
    };
    Q_ENUM(Transition)

    /// 播放状态
    enum class State {
        Stopped,
        Playing,
        Paused
    };
    Q_ENUM(State)

    explicit SlideshowManager(QObject *parent = nullptr);

    // ── 配置 ────────────────────────────────────────────
    void setImageList(const QStringList &paths);
    void setInterval(int seconds);             // 1-30 秒
    void setTransition(Transition effect);
    void setShuffle(bool enabled);

    // ── 控制 ────────────────────────────────────────────
    void play();
    void pause();
    void resume();
    void stop();
    void togglePlayPause();
    void next();
    void previous();

    // ── 状态查询 ────────────────────────────────────────
    State state() const { return m_state; }
    int interval() const { return m_interval; }
    Transition transition() const { return m_transition; }
    bool isShuffle() const { return m_shuffle; }

    /// 获取播放进度 (当前索引, 总数)
    QPair<int, int> progress() const;

signals:
    /// 请求切换到指定图片
    void switchToImage(const QString &filePath, Transition effect);

    /// 播放状态改变
    void stateChanged(State newState);

    /// 进度更新
    void progressChanged(int current, int total);

private slots:
    void onTimerTick();

private:
    void advanceIndex();
    int shuffledNext();

    // ── 数据 ────────────────────────────────────────────
    QStringList m_imageList;
    int         m_currentIndex = -1;

    // ── 配置 ────────────────────────────────────────────
    int         m_interval = 5;               // 秒
    Transition  m_transition = Transition::Fade;
    bool        m_shuffle = false;

    // ── 定时器 ──────────────────────────────────────────
    QTimer     *m_timer;
    State       m_state = State::Stopped;

    // ── 随机播放 ────────────────────────────────────────
    QList<int>  m_shuffledIndices;
    int         m_shufflePos = -1;
};
