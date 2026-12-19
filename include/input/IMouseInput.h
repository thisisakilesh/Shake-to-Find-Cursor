#pragma once

#include "input/MouseMovementEvent.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace shakecursor::input {

/// Consumer interface for normalized mouse movement events.
///
/// Observers run synchronously on the input message thread and MUST NOT block.
class IMouseInputObserver {
public:
    virtual ~IMouseInputObserver() = default;
    virtual void onMouseMovement(const MouseMovementEvent& event) = 0;
};

/// Platform-independent interface exposed by a mouse input provider.
class IMouseInput {
public:
    virtual ~IMouseInput() = default;

    virtual bool addObserver(IMouseInputObserver* observer) = 0;
    virtual bool removeObserver(IMouseInputObserver* observer) = 0;
    virtual void clearObservers() noexcept = 0;
    virtual bool isRunning() const noexcept = 0;
    virtual void shutdown() noexcept = 0;
};

/// Lightweight, single-threaded observer dispatcher with safe add/remove/clear
/// semantics (including removal during callback dispatch).
class MouseEventDispatcher {
public:
    bool addObserver(IMouseInputObserver* observer) {
        if (!observer) {
            return false;
        }
        auto it = std::find(m_observers.begin(), m_observers.end(), observer);
        if (it != m_observers.end()) {
            return false;
        }
        m_observers.push_back(observer);
        return true;
    }

    bool removeObserver(IMouseInputObserver* observer) {
        if (!observer) {
            return false;
        }
        auto it = std::find(m_observers.begin(), m_observers.end(), observer);
        if (it == m_observers.end()) {
            return false;
        }
        if (m_dispatchDepth > 0) {
            // Defer compaction until the outermost dispatch completes so
            // iterators/indices stay valid during re-entrant removal.
            *it = nullptr;
            m_needsCompact = true;
        } else {
            m_observers.erase(it);
        }
        return true;
    }

    void clear() noexcept {
        if (m_dispatchDepth > 0) {
            std::fill(m_observers.begin(), m_observers.end(), nullptr);
            m_needsCompact = true;
        } else {
            m_observers.clear();
        }
    }

    void dispatch(const MouseMovementEvent& event) {
        ++m_dispatchDepth;
        const std::size_t count = m_observers.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (IMouseInputObserver* obs = m_observers[i]) {
                obs->onMouseMovement(event);
            }
        }
        --m_dispatchDepth;

        if (m_dispatchDepth == 0 && m_needsCompact) {
            m_observers.erase(
                std::remove(m_observers.begin(), m_observers.end(), nullptr),
                m_observers.end());
            m_needsCompact = false;
        }
    }

    std::size_t observerCount() const noexcept {
        std::size_t count = 0;
        for (const auto* obs : m_observers) {
            if (obs != nullptr) {
                ++count;
            }
        }
        return count;
    }

private:
    std::vector<IMouseInputObserver*> m_observers;
    std::size_t m_dispatchDepth = 0;
    bool m_needsCompact = false;
};

}  // namespace shakecursor::input
