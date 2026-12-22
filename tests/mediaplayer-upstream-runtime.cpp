#include <vdr/plugin.h>
#include <vdr/player.h>
#include <cstdio>
#include <strings.h>
#include <vdr/tools.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <atomic>
#include <chrono>

struct MediaPlayerServiceV1 {
    uint32_t size{sizeof(MediaPlayerServiceV1)};
    uint32_t command{0};
    int64_t value{0};
    std::array<char,64> returnPlugin{};
    uint32_t result{0};
    uint32_t state{0};
    uint32_t kind{0};
    uint32_t session{0};
    uint32_t entry{0};
    uint32_t entries{0};
    int32_t positionMs{0};
    int32_t durationMs{0};
    int32_t audioTrack{-1};
    uint32_t audioTracks{0};
    int32_t subtitleTrack{-1};
    uint32_t subtitleTracks{0};
    std::array<char,256> title{};
    std::array<char,4096> uri{};
};

static_assert(sizeof(MediaPlayerServiceV1)==4480);
static_assert(
    std::is_trivially_copyable_v<MediaPlayerServiceV1>
);

class cPluginMpapitest : public cPlugin {
private:

    bool checked = false;
    std::atomic<bool> audioRequested{false};
    bool audioMode = false;
    bool returnSeen = false;
    bool idleSeen = false;
    bool audioProgress = false;
    uint32_t previousSession = 0;
    uint32_t audioSession = 0;
    std::atomic<bool> requested{false};
    std::atomic<bool> running{false};

    unsigned phase = 0;
    uint32_t session = 0;
    unsigned events = 0;
    unsigned initialEvents = 0;

    using Clock = std::chrono::steady_clock;
    Clock::time_point deadline;

    bool Call(MediaPlayerServiceV1 &r) {
        return cPluginManager::CallFirstService(
            "MediaPlayer-Control-v1.0", &r);
    }

    bool Command(uint32_t command, int64_t value=0) {
        MediaPlayerServiceV1 r{};
        r.command = command;
        r.value = value;

        if (command == 1)
            snprintf(r.uri.data(), r.uri.size(),
                "/var/tmp/vdr-mpapi-test.mp4");

        bool ok = Call(r) && r.result == 0;

        isyslog(
            "MPAPI_TEST COMMAND=%u RESULT=%u ACCEPTED=%s",
            command, r.result, ok ? "YES" : "NO");

        return ok;
    }

    void Advance(unsigned next) {
        phase = next;
        deadline = Clock::now() +
            std::chrono::seconds(12);
    }

    void Fail(const char *reason) {
        esyslog("MPAPI_TEST FUNCTIONAL=FAIL REASON=%s",
            reason);

        MediaPlayerServiceV1 r{};

        if (Call(r) && session != 0 &&
            r.session == session && r.state != 0)
            Command(2);

        running = false;
        phase = 0;
    }

    bool ExistingPlayback() {
        cMutexLock lock;
        bool lockedOtherwise = false;
        return cControl::Control(
            lock, false, &lockedOtherwise
        ) != nullptr || lockedOtherwise;
    }


    void RunAudioTest() {
        MediaPlayerServiceV1 r{};

        if (!Call(r) || r.result != 0) {
            Fail("audio-status");
            return;
        }

        if (phase != 0 && Clock::now() > deadline) {
            Fail("audio-timeout");
            return;
        }

        switch (phase) {
        case 0:
            if (r.state != 0 || ExistingPlayback()) {
                Fail("existing-playback");
                return;
            }

            session = 0;
            audioSession = 0;
            previousSession = r.session;
            returnSeen = false;
            idleSeen = false;
            audioProgress = false;

            r.command = 1;

            snprintf(r.uri.data(), r.uri.size(),
                "/var/tmp/vdr-mpapi-audio-test.flac");

            snprintf(r.returnPlugin.data(),
                r.returnPlugin.size(), "mpapitest");

            if (!Call(r) || r.result != 0) {
                Fail("audio-play-command");
                return;
            }

            Advance(1);
            break;

        case 1:
            if (r.state != 0 &&
                r.session != previousSession) {
                session = r.session;
                audioSession = r.session;
            }

            if (r.state == 2 &&
                r.kind == 2 &&
                r.session == audioSession &&
                r.durationMs >= 7900 &&
                r.audioTracks >= 1 &&
                r.positionMs >= 500) {

                audioProgress = true;

                isyslog(
                    "MPAPI_TEST AUDIO_PLAY=PASS "
                    "SESSION=%u DURATION=%d POSITION=%d",
                    r.session,r.durationMs,r.positionMs);

                Advance(2);
            }
            break;

        case 2:
            if (r.state == 0 &&
                r.session == audioSession) {

                idleSeen = true;

                isyslog(
                    "MPAPI_TEST NATURAL_EOF=PASS");

                Advance(3);
            }
            break;

        case 3:
            if (returnSeen && idleSeen && audioProgress) {
                isyslog(
                    "MPAPI_TEST RETURN_PLUGIN=PASS");

                isyslog(
                    "MPAPI_TEST AUDIO_FUNCTIONAL=PASS");

                running = false;
                phase = 0;
                audioMode = false;
            }
            break;
        }
    }

    void RunTest() {

        MediaPlayerServiceV1 r{};

        if (!Call(r) || r.result != 0) {
            Fail("status");
            return;
        }

        if (phase != 0 && Clock::now() > deadline) {
            Fail("timeout");
            return;
        }

        switch (phase) {
        case 0:
            if (r.state != 0 || ExistingPlayback()) {
                Fail("existing-playback");
                return;
            }

            session = 0;
            initialEvents = events;

            if (!Command(1)) {
                Fail("play");
                return;
            }

            Advance(1);
            break;

        case 1:
            if (r.state != 0)
                session = r.session;

            if (r.state == 2 && r.kind == 1 &&
                r.durationMs >= 29000 &&
                r.positionMs >= 500) {

                isyslog("MPAPI_TEST VIDEO_PLAY=PASS");

                if (!Command(3)) {
                    Fail("pause-command");
                    return;
                }

                Advance(2);
            }
            break;

        case 2:
            if (r.state == 3 && r.session == session) {
                isyslog("MPAPI_TEST PAUSE=PASS");

                if (!Command(4)) {
                    Fail("resume-command");
                    return;
                }

                Advance(3);
            }
            break;

        case 3:
            if (r.state == 2 && r.session == session) {
                isyslog("MPAPI_TEST RESUME=PASS");

                if (!Command(5,15000)) {
                    Fail("seek-command");
                    return;
                }

                Advance(4);
            }
            break;

        case 4:
            if (r.session == session &&
                r.positionMs >= 14500 &&
                r.positionMs <= 19000) {

                isyslog(
                    "MPAPI_TEST SEEK=PASS POSITION=%d",
                    r.positionMs);

                if (!Command(2)) {
                    Fail("stop-command");
                    return;
                }

                Advance(5);
            }
            break;

        case 5:
            if (r.state == 0) {
                isyslog("MPAPI_TEST STOP=PASS");

                bool eventOk = events > initialEvents;

                isyslog(
                    "MPAPI_TEST EVENTS=%s COUNT=%u",
                    eventOk ? "PASS" : "FAIL",
                    events-initialEvents);

                isyslog(
                    "MPAPI_TEST FUNCTIONAL=%s",
                    eventOk ? "PASS" : "FAIL");

                running = false;
                phase = 0;
            }
            break;
        }
    }


public:
    const char *Version() override {
        return "0.3.0";
    }

    const char *Description() override {
        return "MediaPlayer service integration test";
    }

    void MainThreadHook() override {
        if (requested.exchange(false)) {
            audioMode = audioRequested.exchange(false);
            running = true;
            phase = 0;
        }

        if (running) {
            if (audioMode)
                RunAudioTest();
            else
                RunTest();
            return;
        }

        if (checked)
            return;

        checked = true;

        cPlugin *provider =
            cPluginManager::GetPlugin("vaapivideo");

        if (!provider) {
            esyslog("MPAPI_TEST PROVIDER=FAIL");
            return;
        }

        bool discovery = provider->Service(
            "MediaPlayer-Control-v1.0", nullptr);

        MediaPlayerServiceV1 status{};

        bool served = provider->Service(
            "MediaPlayer-Control-v1.0", &status);

        MediaPlayerServiceV1 invalid{};
        invalid.size = sizeof(invalid)-1;

        bool rejected = !provider->Service(
            "MediaPlayer-Control-v1.0", &invalid);

        isyslog(
            "MPAPI_TEST DISCOVERY=%s ABI=%zu "
            "STATUS=%s INVALID_SIZE=%s "
            "RESULT=%u STATE=%u SESSION=%u",
            discovery ? "PASS" : "FAIL",
            sizeof(status),
            served && status.result == 0
                ? "PASS" : "FAIL",
            rejected ? "PASS" : "FAIL",
            status.result,
            status.state,
            status.session
        );
    }



    cOsdObject *MainMenuAction() override {
        if (running && audioMode) {
            returnSeen = true;
            isyslog("MPAPI_TEST RETURN_CALLBACK=YES");
        }
        return nullptr;
    }

    cString SVDRPCommand(

        const char *Command,
        const char *Option,
        int &ReplyCode) override {

        (void)Option;

        bool audio = strcasecmp(Command,"AUDIO") == 0;

        if (!audio && strcasecmp(Command,"RUN") != 0)
            return nullptr;

        if (running || requested.load()) {
            ReplyCode = 550;
            return "Test already active";
        }

        audioRequested.store(audio);
        requested.store(true);

        ReplyCode = 250;
        return "MediaPlayer test queued";
    }

    bool Service(const char *id, void *data) override {

        if (!id || strcmp(
                id,"MediaPlayer-Event-v1.0") != 0)
            return false;

        if (!data)
            return true;

        uint32_t size = 0;
        memcpy(&size,data,sizeof(size));

        if (size != sizeof(MediaPlayerServiceV1))
            return false;

        MediaPlayerServiceV1 event{};
        memcpy(&event,data,sizeof(event));
        ++events;

        isyslog(
            "MPAPI_TEST EVENT state=%u kind=%u "
            "session=%u entry=%u position=%d "
            "duration=%d",
            event.state,event.kind,event.session,
            event.entry,event.positionMs,
            event.durationMs
        );

        return true;
    }
};

VDRPLUGINCREATOR(cPluginMpapitest);
