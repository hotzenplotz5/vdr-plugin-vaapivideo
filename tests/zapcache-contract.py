#!/usr/bin/env python3
"""Exercise the actual optional-service wrapper with fake VDR/ABI callbacks.
This is a contract test, not a tuner/decoder integration test.
"""
from pathlib import Path
import tempfile
import subprocess
root = Path(__file__).resolve().parents[1]
src = (root / "src/device.cpp").read_text()
start = src.index("auto cVaapiDevice::InitZapCache()")
end = src.index("// ============================================================================", start)
methods = src[start:end]
audio = (root / "src/audio.h").read_text()
threshold = next(line for line in audio.splitlines() if line.startswith("inline constexpr int AUDIO_ALSA_START_MS = "))
prefix = r'''
#include <cassert>
#include <vector>
#include <array>
#include "zapcache_service.h"
using uchar = unsigned char;
constexpr int TS_SIZE = 188;
#define isyslog(...) ((void)0)
#define dsyslog(...) ((void)0)
static std::vector<int> calls;
static bool armed = true, present = true, fail = false, output = false;
static int thresholdSeen = -1;
static int baseResult = TS_SIZE;
static auto checkArmed() -> bool { calls.push_back(1); return armed; }
static auto splice(const uchar *data, int threshold, int (*play)(void *, const uchar *, int), void *ctx) -> int {
    calls.push_back(2);
    thresholdSeen = threshold;
    if (fail) return -1;
    std::array<uchar, TS_SIZE> packet{};
    packet[0] = 3;
    assert(play(ctx, packet.data(), TS_SIZE) == TS_SIZE);
    assert(data[0] == 4);
    return 40;
}
static auto availability(bool value) -> void { output = value; calls.push_back(5); }
struct cPluginManager {
    static auto CallFirstService(const char *, ZapCacheService_v1_0 *s) -> bool {
        if (!present) return false;
        *s = {checkArmed, splice, nullptr, nullptr, availability};
        return true;
    }
};
class cDevice {
public:
    virtual ~cDevice() = default;
    virtual auto PlayTs(const uchar *p, int, bool = false) -> int {
        calls.push_back(p ? p[0] : 0);
        return baseResult;
    }
};
class cVaapiDevice : public cDevice {
public:
    bool ready = true, transfer = true, primary = true;
    auto IsHardwareReady() const -> bool { return ready; }
    auto Transferring() const -> bool { return transfer; }
    auto IsPrimaryDevice(bool) const -> bool { return primary; }
    auto InitZapCache() -> void;
    auto UpdateZapCacheAvailability() -> void;
    auto PlayTs(const uchar *, int, bool = false) -> int override;
private:
    static auto PlayBufferedTs(void *, const uchar *, int) -> int;
    ZapCacheService_v1_0 zapCache{};
};
'''
suffix = r'''
int main() {
    std::array<uchar, TS_SIZE> packet{};
    packet[0] = 4;
    present = false;
    cVaapiDevice noService;
    noService.InitZapCache();
    assert(noService.PlayTs(packet.data(), TS_SIZE) == TS_SIZE);
    assert((calls == std::vector<int>{4}));
    present = true;
    cVaapiDevice dev;
    calls.clear();
    dev.InitZapCache();
    assert(output && (calls == std::vector<int>{5}));
    calls.clear();
    assert(dev.PlayTs(packet.data(), TS_SIZE) == TS_SIZE);
    assert((calls == std::vector<int>{1,2,3,4}));
    assert(thresholdSeen == AUDIO_ALSA_START_MS);
    fail = true;
    calls.clear();
    assert(dev.PlayTs(packet.data(), TS_SIZE) == TS_SIZE);
    assert((calls == std::vector<int>{1,2,4}));
    fail = false;
    armed = false;
    calls.clear();
    baseResult = 0;
    assert(dev.PlayTs(packet.data(), TS_SIZE) == 0);
    assert((calls == std::vector<int>{1,4}));
    armed = true;
    baseResult = -1;
    dev.transfer = false;
    calls.clear();
    assert(dev.PlayTs(packet.data(), TS_SIZE) == -1);
    assert((calls == std::vector<int>{4}));
    baseResult = TS_SIZE;
    dev.transfer = true;
    calls.clear();
    assert(dev.PlayTs(packet.data(), TS_SIZE, true) == TS_SIZE);
    assert(dev.PlayTs(nullptr, 0) == TS_SIZE);
    assert(dev.PlayTs(packet.data(), 3) == TS_SIZE);
    assert((calls == std::vector<int>{4,0,4}));
    dev.ready = false;
    calls.clear();
    dev.UpdateZapCacheAvailability();
    assert(!output);
    assert(dev.PlayTs(packet.data(), TS_SIZE) == TS_SIZE);
    assert((calls == std::vector<int>{5,4}));
    calls.clear();
    dev.primary = false;
    dev.ready = true;
    dev.UpdateZapCacheAvailability();
    assert(calls.empty());
    assert(dev.PlayTs(packet.data(), TS_SIZE) == TS_SIZE);
    assert((calls == std::vector<int>{4}));
}
'''
with tempfile.TemporaryDirectory() as d:
    p = Path(d) / "contract.cpp"
    p.write_text(prefix + "\n" + threshold + "\n" + methods + suffix)
    exe = Path(d) / "contract"
    subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-I", str(root / "src"), str(p), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
