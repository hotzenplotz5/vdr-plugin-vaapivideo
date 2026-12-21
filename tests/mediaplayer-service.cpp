// SPDX-License-Identifier: MIT
// Standalone caller and provider double. No VDR, display or filesystem required.
#include "../src/mediaplayer-service.h"
#include <cassert>
#include <string>
#include <string_view>

namespace mp = VaapiMediaplayer;
using mp::State;
using mp::Result;
using mp::Error;

struct Provider {
    bool occupied{}, ready{true};
    std::string path, title;
    mp::Status active{}, last{};
    std::uint64_t sequence{};

    bool Service(std::string_view name, void *data) {
        if (name == mp::StartId) {
            if (!data) return true;
            auto &r = *static_cast<mp::Start *>(data);
            if (r.size != sizeof(r) || r.version != mp::Version || r.reserved) return false;
            r.id = 0;
            const std::string_view file = r.path ? r.path : "";
            if (file.empty() || file.front() != '/' || file.ends_with(".m3u8"))
                r.result = Result::Invalid;
            else if (!ready)
                r.result = Result::Unavailable;
            else if (occupied || active.id)
                r.result = Result::Busy;
            else {
                path = file;
                title = r.title ? r.title : "";
                active = {};
                active.state = State::Opening;
                active.id = r.id = ++sequence;
                r.result = Result::Accepted;
            }
            return true;
        }
        if (name != mp::StatusId) return false;
        if (!data) return true;
        auto &q = *static_cast<mp::Status *>(data);
        if (q.size != sizeof(q) || q.version != mp::Version) return false;
        const auto id = q.id;
        q = id == active.id ? active : id == last.id ? last : mp::Status{};
        q.id = id;
        return true;
    }

    // Test driver simulates main-thread events after the demux work.
    void publish(std::uint64_t id, State state, Error error = Error::None) {
        if (!id || id != active.id) return;
        active.state = state;
        active.error = error;
        if (mp::terminal(state)) {
            last = active;
            active = {};
        }
    }
};

// The caller only uses the two Service calls. An actual VDR caller supplies cPlugin.
template<class Plugin>
mp::Start start(Plugin &plugin, const char *path, const char *title = nullptr) {
    mp::Start request;
    request.path = path;
    request.title = title;
    if (plugin.Service(mp::StartId, nullptr) && plugin.Service(mp::StatusId, nullptr))
        plugin.Service(mp::StartId, &request);
    request.path = request.title = nullptr;
    return request;
}

struct Caller {
    std::uint64_t pending{};
    template<class Plugin>
    bool restore(Plugin &plugin, bool controlFree) {
        mp::Status q;
        q.id = pending;
        if (!pending || !plugin.Service(mp::StatusId, &q) || q.id != pending ||
            !mp::terminal(q.state) || !controlFree) return false;
        pending = 0;
        return true;
    }
};

int main() {
    Provider p;
    assert(!p.Service("Other", nullptr));
    assert(p.Service(mp::StartId, nullptr) && p.Service(mp::StatusId, nullptr));
    assert(!p.sequence);
    mp::Start bad;
    bad.size = 4;
    assert(!p.Service(mp::StartId, &bad));
    mp::Status q;
    q.version++;
    assert(!p.Service(mp::StatusId, &q));
    q = {};
    assert(p.Service(mp::StatusId, &q) && q.state == State::Unknown);
    assert(start(p, nullptr).result == Result::Invalid);
    for (auto file : {"", "file", "https://example.invalid/x", "/list.m3u8"})
        assert(start(p, file).result == Result::Invalid);
    char file[] = "/film.mkv";
    p.ready = false;
    assert(start(p, file).result == Result::Unavailable);
    p.ready = true;
    p.occupied = true;
    assert(start(p, file).result == Result::Busy && p.occupied);
    p.occupied = false;
    char title[] = "Film";
    auto first = start(p, file, title);
    file[1] = title[0] = 'X';
    assert(p.path == "/film.mkv" && p.title == "Film");
    assert(first.result == Result::Accepted && first.id);
    auto duplicate = start(p, file);
    assert(!duplicate.id && duplicate.result == Result::Busy);
    q.id = first.id;
    assert(p.Service(mp::StatusId, &q) && q.state == State::Opening && q.positionMs == -1);
    Caller caller{first.id};
    assert(!caller.restore(p, true));
    p.publish(first.id, State::Failed, Error::Open);
    assert(p.Service(mp::StatusId, &q) && q.state == State::Failed && q.error == Error::Open);
    assert(!caller.restore(p, false));
    assert(caller.restore(p, true) && !caller.restore(p, true));
    for (auto end : {State::Ended, State::Stopped}) {
        auto id = start(p, file).id;
        assert(id && id != first.id);
        caller.pending = id;
        p.publish(id, State::Playing);
        p.active.positionMs = 800;
        p.active.durationMs = 30000;
        p.publish(first.id, State::Failed, Error::Decode);
        q.id = id;
        assert(p.Service(mp::StatusId, &q) && q.state == State::Playing);
        assert(q.positionMs == 800 && q.durationMs == 30000 && q.error == Error::None);
        p.publish(id, State::Paused);
        assert(p.Service(mp::StatusId, &q) && q.state == State::Paused);
        assert(!caller.restore(p, true));
        p.publish(id, State::Playing);
        p.publish(id, end);
        assert(caller.restore(p, true));
        q.id = first.id;
        assert(p.Service(mp::StatusId, &q) && q.state == State::Unknown);
        assert(q.positionMs == -1 && q.durationMs == -1 && q.error == Error::None);
    }
}
