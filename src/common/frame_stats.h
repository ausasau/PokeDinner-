// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <algorithm>
#include <chrono>
#include <deque>
#include <iterator>
#include <mutex>
#include <vector>

namespace Common::FrameStats {

using Clock = std::chrono::steady_clock;

namespace Detail {

struct HostPresentHistory {
    std::mutex mutex;
    std::deque<Clock::time_point> timestamps;
};

inline HostPresentHistory& History() {
    static HostPresentHistory history;
    return history;
}

inline void Trim(HostPresentHistory& history, Clock::time_point now, Clock::duration span) {
    const auto cutoff = now - span;
    while (history.timestamps.size() > 2 && history.timestamps[1] < cutoff) {
        history.timestamps.pop_front();
    }
    while (history.timestamps.size() > 8192) {
        history.timestamps.pop_front();
    }
}

} // namespace Detail

inline void NoteHostPresent(Clock::time_point now) {
    auto& history = Detail::History();
    std::scoped_lock lock{history.mutex};
    if (!history.timestamps.empty() && now <= history.timestamps.back()) {
        return;
    }
    history.timestamps.push_back(now);
    while (history.timestamps.size() > 8192) {
        history.timestamps.pop_front();
    }
}

[[nodiscard]] inline double HostPresentRate(Clock::duration span) {
    const auto now = Clock::now();
    auto& history = Detail::History();
    std::scoped_lock lock{history.mutex};
    Detail::Trim(history, now, span);
    if (history.timestamps.size() < 2 || history.timestamps.back() < now - span) {
        return 0.0;
    }

    auto first = std::lower_bound(history.timestamps.begin(), history.timestamps.end(), now - span);
    if (first == history.timestamps.end()) {
        return 0.0;
    }
    if (first != history.timestamps.begin()) {
        --first;
    }
    const auto frames = std::distance(first, history.timestamps.end()) - 1;
    const double seconds = std::chrono::duration<double>(history.timestamps.back() - *first).count();
    return seconds > 0.0 ? static_cast<double>(frames) / seconds : 0.0;
}

[[nodiscard]] inline std::vector<double> GetRecentHostPresentFrameTimes(Clock::duration span) {
    const auto now = Clock::now();
    auto& history = Detail::History();
    std::scoped_lock lock{history.mutex};
    Detail::Trim(history, now, span);

    std::vector<double> frame_times;
    if (history.timestamps.size() < 2 || history.timestamps.back() < now - span) {
        return frame_times;
    }

    auto first = std::lower_bound(history.timestamps.begin(), history.timestamps.end(), now - span);
    if (first == history.timestamps.end()) {
        return frame_times;
    }
    if (first != history.timestamps.begin()) {
        --first;
    }
    auto previous = first;
    for (auto current = std::next(first); current != history.timestamps.end(); ++current) {
        frame_times.push_back(
            std::chrono::duration<double, std::milli>(*current - *previous).count());
        previous = current;
    }
    return frame_times;
}

} // namespace Common::FrameStats
