// SPDX-License-Identifier: MIT
#include "../src/mediaplayer-session.h"
#include <cassert>
#include <thread>

int main() {
    using namespace VaapiMediaplayer;
    Sessions sessions;
    Start request;
    Status query;
    auto accept = [](std::uint64_t) { return Result::Accepted; };
    assert(sessions.start(request, accept) && request.result == Result::Invalid && !request.id);
    request.path = "/video.mkv";
    request.version++;
    assert(!sessions.start(request, accept));
    request.version = Version;
    assert(sessions.start(request, [](auto) { return Result::Busy; }) && !request.id);
    assert(sessions.start(request, [&](auto id) {
        query.id = id;
        assert(sessions.query(query) && query.state == State::Opening);
        return Result::Accepted;
    }));
    const auto first = request.id;
    assert(first && first == query.id);
    assert(sessions.start(request, accept) && !request.id && request.result == Result::Busy);
    sessions.update(first, false, false, 50, 10000);
    assert(sessions.query(query) && query.state == State::Opening && query.positionMs == -1);
    sessions.fail(first, Error::Open);
    assert(sessions.query(query) && !terminal(query.state));
    sessions.release(first, true);
    assert(sessions.query(query) && query.state == State::Failed && query.error == Error::Open);
    assert(sessions.start(request, accept) && request.id != first);
    assert(sessions.query(query) && query.state == State::Failed);
    const auto id = request.id;
    query.id = id;
    sessions.update(id, true, false, 0, 0);
    assert(sessions.query(query) && query.state == State::Playing && query.durationMs == -1);
    std::thread demux([&] {
        for (int i = 0; i < 10000; ++i) {
            sessions.fail(first, Error::Device);
            sessions.release(first, true);
            sessions.update(id, true, i % 2 == 0, i, 10000);
        }
    });
    for (int i = 0; i < 10000; ++i) {
        assert(sessions.query(query) && query.error == Error::None);
        assert(query.state == State::Playing || query.state == State::Paused);
    }
    demux.join();
    sessions.update(id, false, true, 250, 10000);
    assert(sessions.query(query) && query.state == State::Paused && query.positionMs == 250);
    sessions.release(id, true);
    assert(sessions.query(query) && query.state == State::Ended);
    query.id = first;
    assert(sessions.query(query) && query.state == State::Unknown && query.positionMs == -1);
    for (bool eof : {false, true}) {
        assert(sessions.start(request, accept));
        query.id = request.id;
        sessions.release(query.id, eof);
        assert(sessions.query(query));
        assert(query.state == (eof ? State::Failed : State::Stopped));
        assert(query.error == (eof ? Error::Decode : Error::None));
    }
}
