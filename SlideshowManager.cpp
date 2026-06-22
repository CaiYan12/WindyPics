/**
 * WindyPics - SlideshowManager.cpp
 * 幻灯片播放管理器实现
 */

#include "SlideshowManager.h"

#include <algorithm>
#include <random>

SlideshowManager::SlideshowManager(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &SlideshowManager::onTimerTick);
}

// ═════════════════════════════════════════════════════════
//  配置
// ═════════════════════════════════════════════════════════

void SlideshowManager::setImageList(const QStringList &paths)
{
    m_imageList = paths;
    m_currentIndex = -1;
    m_shuffledIndices.clear();
    m_shufflePos = -1;
}

void SlideshowManager::setInterval(int seconds)
{
    m_interval = qBound(1, seconds, 30);
    if (m_timer->isActive()) {
        m_timer->setInterval(m_interval * 1000);
    }
}

void SlideshowManager::setTransition(Transition effect)
{
    m_transition = effect;
}

void SlideshowManager::setShuffle(bool enabled)
{
    if (m_shuffle == enabled) return;
    m_shuffle = enabled;

    if (enabled) {
        // 生成随机序列
        m_shuffledIndices.clear();
        for (int i = 0; i < m_imageList.size(); ++i) {
            m_shuffledIndices.append(i);
        }
        std::shuffle(m_shuffledIndices.begin(), m_shuffledIndices.end(),
                     std::mt19937(std::random_device{}()));
        m_shufflePos = -1;  // advanceIndex 总是 ++ 后使用，初始 -1 确保从 0 开始
    }
}

// ═════════════════════════════════════════════════════════
//  控制
// ═════════════════════════════════════════════════════════

void SlideshowManager::play()
{
    if (m_imageList.isEmpty()) return;

    if (m_state == State::Playing) return;

    m_state = State::Playing;
    m_timer->setInterval(m_interval * 1000);

    // 如果从头开始，先切换到第一张
    if (m_currentIndex < 0 || m_currentIndex >= m_imageList.size()) {
        advanceIndex();
    }

    m_timer->start();
    emit stateChanged(m_state);
    emit progressChanged(m_currentIndex + 1, m_imageList.size());

    // 触发第一张切换
    if (m_currentIndex >= 0 && m_currentIndex < m_imageList.size()) {
        emit switchToImage(m_imageList[m_currentIndex], m_transition);
    }
}

void SlideshowManager::pause()
{
    if (m_state != State::Playing) return;

    m_timer->stop();
    m_state = State::Paused;
    emit stateChanged(m_state);
}

void SlideshowManager::resume()
{
    if (m_state != State::Paused) return;

    m_state = State::Playing;
    m_timer->start();
    emit stateChanged(m_state);
}

void SlideshowManager::stop()
{
    m_timer->stop();
    m_state = State::Stopped;
    m_currentIndex = -1;
    m_shufflePos = -1;
    emit stateChanged(m_state);
}

void SlideshowManager::togglePlayPause()
{
    switch (m_state) {
    case State::Stopped:
        play();
        break;
    case State::Playing:
        pause();
        break;
    case State::Paused:
        resume();
        break;
    }
}

void SlideshowManager::next()
{
    advanceIndex();
    if (m_currentIndex >= 0 && m_currentIndex < m_imageList.size()) {
        emit switchToImage(m_imageList[m_currentIndex], m_transition);
        emit progressChanged(m_currentIndex + 1, m_imageList.size());
    }
}

void SlideshowManager::previous()
{
    if (m_imageList.isEmpty()) return;

    if (m_shuffle) {
        if (m_shufflePos > 0) {
            m_shufflePos--;
        } else {
            m_shufflePos = m_shuffledIndices.size() - 1;
        }
        m_currentIndex = m_shuffledIndices[m_shufflePos];
    } else {
        m_currentIndex--;
        if (m_currentIndex < 0) {
            m_currentIndex = m_imageList.size() - 1;
        }
    }

    emit switchToImage(m_imageList[m_currentIndex], m_transition);
    emit progressChanged(m_currentIndex + 1, m_imageList.size());
}

QPair<int, int> SlideshowManager::progress() const
{
    return {m_currentIndex + 1, m_imageList.size()};
}

// ═════════════════════════════════════════════════════════
//  内部方法
// ═════════════════════════════════════════════════════════

void SlideshowManager::onTimerTick()
{
    next();
}

void SlideshowManager::advanceIndex()
{
    if (m_imageList.isEmpty()) {
        m_currentIndex = -1;
        return;
    }

    if (m_shuffle) {
        if (m_shuffledIndices.isEmpty()) {
            // 首次：生成随机序列
            for (int i = 0; i < m_imageList.size(); ++i)
                m_shuffledIndices.append(i);
            std::shuffle(m_shuffledIndices.begin(), m_shuffledIndices.end(),
                         std::mt19937(std::random_device{}()));
            m_shufflePos = -1;  // 下方 ++ 后变成 0
        }
        m_shufflePos++;
        if (m_shufflePos >= m_shuffledIndices.size()) {
            // 循环重新洗牌
            std::shuffle(m_shuffledIndices.begin(), m_shuffledIndices.end(),
                         std::mt19937(std::random_device{}()));
            m_shufflePos = 0;
        }
        m_currentIndex = m_shuffledIndices[m_shufflePos];
    } else {
        m_currentIndex++;
        if (m_currentIndex >= m_imageList.size()) {
            m_currentIndex = 0;  // 循环
        }
    }
}

int SlideshowManager::shuffledNext()
{
    if (m_shuffledIndices.isEmpty())
        return -1;

    m_shufflePos++;
    if (m_shufflePos >= m_shuffledIndices.size()) {
        std::shuffle(m_shuffledIndices.begin(), m_shuffledIndices.end(),
                     std::mt19937(std::random_device{}()));
        m_shufflePos = 0;
    }

    return m_shuffledIndices[m_shufflePos];
}
