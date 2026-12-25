// SPDX-License-Identifier: MIT
#pragma once
#include "mediaplayer-bookmark-event.h"
#include <array>
#include <mutex>

// A teardown may run on the SVDRP thread. Never call subscribers under
// control, bookmark or mailbox locks. Keep only the newest eight events.
class MediaPlayerBookmarkQueue {
    std::mutex mutex;
    std::array<MediaPlayerBookmarkEventV1, 8> entries{};
    std::size_t next{};
public:
    void Push(MediaPlayerBookmarkEventV1 event) {
        if (!event.session) return;
        const std::lock_guard guard(mutex);
        entries[next] = event;
        next = (next + 1) % entries.size();
    }
    template<class Send> void Drain(Send send) {
        decltype(entries) batch{};
        std::size_t first{};
        {
            const std::lock_guard guard(mutex);
            if (!entries[0].session) return;
            batch = entries;
            first = next;
            entries = {};
            next = 0;
        }
        for (std::size_t i = 0; i < batch.size(); ++i) {
            auto &event = batch[(first + i) % batch.size()];
            if (event.session) send(event);
        }
    }
};
