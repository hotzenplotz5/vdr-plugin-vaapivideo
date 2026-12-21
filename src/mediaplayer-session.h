// SPDX-License-Identifier: MIT
#ifndef VAAPIVIDEO_MEDIAPLAYER_SESSION_H
#define VAAPIVIDEO_MEDIAPLAYER_SESSION_H

#include "mediaplayer-service.h"
#include <mutex>
#include <string_view>

namespace VaapiMediaplayer {
// No calls into VDR while holding the snapshot lock. A demux completion
// cannot publish into the next control even if the same path is replayed.
class Sessions final {
    std::mutex mutex;
    Status active{}, last{};
    std::uint64_t sequence{};
    Error failure{Error::None};

  public:
    bool query(Status &out) {
        if (out.size != sizeof(Status) || out.version != Version) return false;
        const std::lock_guard guard(mutex);
        const auto id = out.id;
        out = id == active.id ? active : id == last.id ? last : Status{};
        out.id = id;
        return true;
    }

    template<class Launch>
    bool start(Start &request, Launch launch) {
        if (request.size != sizeof(Start) || request.version != Version || request.reserved != 0) return false;
        request.id = 0;
        request.result = Result::Invalid;
        if (!request.path || request.path[0] != '/') return true;
        std::uint64_t id{};
        {
            const std::lock_guard guard(mutex);
            if (active.id) {
                request.result = Result::Busy;
                return true;
            }
            if (sequence == UINT64_MAX) {
                request.result = Result::Unavailable;
                return true;
            }
            id = ++sequence;
            active.id = id;
            active.state = State::Opening;
            failure = Error::None;
        }
        request.result = launch(id);
        if (request.result == Result::Accepted) {
            request.id = id;
        } else {
            const std::lock_guard guard(mutex);
            if (active.id == id) active = {};
        }
        return true;
    }

    void fail(std::uint64_t id, Error reason) {
        const std::lock_guard guard(mutex);
        if (id && active.id == id && failure == Error::None) failure = reason;
    }

    void update(std::uint64_t id, bool presented, bool paused, int position, int duration) {
        const std::lock_guard guard(mutex);
        if (!id || id != active.id || failure != Error::None) return;
        active.durationMs = duration > 0 ? duration : -1;
        if (!presented && active.state == State::Opening) return;
        active.positionMs = position >= 0 ? position : -1;
        active.state = paused ? State::Paused : State::Playing;
    }

    void release(std::uint64_t id, bool eof) {
        const std::lock_guard guard(mutex);
        if (!id || id != active.id) return;
        last = active;
        active = {};
        if (failure != Error::None || (eof && last.state == State::Opening)) {
            last.state = State::Failed;
            last.error = failure != Error::None ? failure : Error::Decode;
        } else {
            last.state = eof ? State::Ended : State::Stopped;
        }
    }
};
} // namespace VaapiMediaplayer
#endif
