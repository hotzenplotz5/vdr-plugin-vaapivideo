#!/usr/bin/env python3
"""Exercise the real external-still device methods with fake display and VDR.
No claim of hardware acceptance; test stale work, fallback and teardown order."""
from pathlib import Path
import tempfile
import subprocess

root = Path(__file__).resolve().parents[1]
src = (root / "src/device.cpp").read_text()
def method(signature):
    start = src.index(signature)
    end = src.index("\n}", start) + 2
    return src[start:end]
methods = "\n".join(method(signature) for signature in (
    "auto cVaapiDevice::RetireExternalStillLocked()",
    "auto cVaapiDevice::SetExternalStillMode(",
    "auto cVaapiDevice::ExternalStill(",
    "auto cVaapiDevice::ClearStill()",
    "auto cVaapiDevice::PresentStill(",
))
for anchor in (
    "SetExternalStillMode(false);",
    "SetExternalStillMode(PlayMode == pmVideoOnly);",
    "SetExternalStillMode(false); // wait for any external presentation before destroying hardware",
):
    assert anchor in src
assert src.index("SetExternalStillMode(false); // wait") < src.index("DestroySubsystems();", src.index("auto cVaapiDevice::DetachHardware()"))
prefix = r'''
#include "still-service.h"
#include "still-lease.h"
#include <atomic>
#include <cassert>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
struct cMutex {};
struct cMutexLock { cMutexLock() = default; explicit cMutexLock(cMutex*) {} };
struct cThread {
    static inline bool main = true;
    static auto IsMainThread() -> bool { return main; }
};
struct cControl {
    static inline cControl *current = nullptr;
    static auto Control(cMutexLock&, bool) -> cControl* { return current; }
};
enum class StreamHdrKind { Hdr10, Hlg };
enum AVColorPrimaries { primaries };
enum AVColorTransferCharacteristic { transfer };
struct StillImage {};
static std::function<void()> duringPrepare;
static bool prepareOk = true;
static int preparations = 0;
auto PrepareStillFromRgb48(std::span<const uint8_t>,int,int,int,AVColorPrimaries,AVColorTransferCharacteristic)
    -> std::shared_ptr<const StillImage> {
    ++preparations;
    if (duringPrepare) duringPrepare();
    return prepareOk ? std::make_shared<StillImage>() : nullptr;
}
class cVaapiDevice {
public:
    bool ready = true, primary = true, replay = true, transferring = false, hdr = true;
    bool paintOk = true, blackOk = true;
    int paints = 0, blacks = 0;
    cMutex stillMutex;
    StillLease externalStillLease;
    bool externalStillHeld = false, externalStillQueued = false;
    std::atomic<bool> stillHeld{false};
    std::shared_ptr<const StillImage> stillImage;
    std::string stillCaption;
    int stillPaintAttempts = 0;
    auto IsHardwareReady() const -> bool { return ready; }
    auto IsPrimaryDevice(bool) const -> bool { return primary; }
    auto Replaying() const -> bool { return replay; }
    auto Transferring() const -> bool { return transferring; }
    auto IsHdrStillOutputAllowed(StreamHdrKind) const -> bool { return hdr; }
    auto PaintHeldStillLocked() -> bool { ++paints; return paintOk; }
    auto SubmitBlackFrame() -> bool { ++blacks; return blackOk; }
    auto RetireExternalStillLocked() -> void;
    auto SetExternalStillMode(bool) -> void;
    auto ExternalStill(VaapiStillRequest_v1_0&) -> void;
    auto ClearStill() -> void;
    auto PresentStill(std::shared_ptr<const StillImage>,std::string) -> bool;
};
'''
suffix = r'''
auto main() -> int {
    cVaapiDevice dev;
    cControl control, other;
    cControl::current = &control;
    VaapiStillRequest_v1_0 req;
    req.control = &other;
    dev.SetExternalStillMode(true);
    dev.ExternalStill(req);
    assert(!req.accepted && !req.token);
    req.control = &control;
    cThread::main = false;
    dev.ExternalStill(req);
    assert(!req.accepted);
    cThread::main = true;
    dev.transferring = true;
    dev.ExternalStill(req);
    assert(!req.accepted);
    dev.transferring = false;
    dev.hdr = false;
    dev.ExternalStill(req);
    assert(!req.accepted && !req.token);
    dev.hdr = true;
    dev.ExternalStill(req);
    assert(req.accepted && req.token);
    const auto token = req.token;
    req.op = VaapiStillOp::Begin; req.sequence = 1;
    dev.ExternalStill(req);
    assert(req.accepted);
    uint8_t raster[6]{};
    req.op = VaapiStillOp::Present;
    req.rgb = raster; req.bytes = sizeof(raster); req.width = 1; req.height = 1;
    req.stride = 6; req.primaries = 9; req.transfer = 16;
    dev.hdr = false;
    dev.ExternalStill(req);
    assert(!req.accepted && preparations == 0);
    dev.hdr = true;
    // A next-image command arrives while CPU-only preparation is running.
    duringPrepare = [&] {
        auto next = req; next.op = VaapiStillOp::Begin; next.sequence = 2;
        dev.ExternalStill(next); assert(next.accepted);
    };
    dev.ExternalStill(req);
    assert(!req.accepted && !dev.stillHeld && !dev.paints);
    duringPrepare = {};
    req.sequence = 2;
    dev.ExternalStill(req);
    assert(req.accepted && dev.stillHeld && dev.externalStillQueued);
    auto stale = req; stale.op = VaapiStillOp::Fallback; stale.sequence = 1;
    dev.ExternalStill(stale);
    assert(!stale.accepted && dev.stillHeld && !dev.blacks);
    req.op = VaapiStillOp::Fallback;
    dev.blackOk = false;
    dev.ExternalStill(req);
    assert(!req.accepted && !dev.stillHeld && dev.externalStillQueued);
    dev.blackOk = true;
    dev.ExternalStill(req);
    assert(req.accepted && !dev.externalStillQueued && dev.blacks == 2);
    req.op = VaapiStillOp::Begin; req.sequence = 3;
    dev.ExternalStill(req);
    assert(req.accepted);
    req.op = VaapiStillOp::Present;
    dev.paintOk = false;
    dev.ExternalStill(req);
    assert(!req.accepted && !dev.stillHeld && !dev.stillImage && dev.externalStillQueued);
    dev.paintOk = true;
    duringPrepare = [&] { dev.SetExternalStillMode(false); };
    dev.ExternalStill(req);
    assert(!req.accepted && !dev.stillHeld && dev.paints == 2);
    duringPrepare = {};
    req.op = VaapiStillOp::Release;
    dev.ExternalStill(req);
    assert(!req.accepted && dev.blacks == 2);
    dev.SetExternalStillMode(true);
    req.op = VaapiStillOp::Acquire;
    dev.ExternalStill(req);
    assert(req.accepted && req.token != token);
    req.op = VaapiStillOp::Begin; req.sequence = 1;
    dev.ExternalStill(req); assert(req.accepted);
    req.op = VaapiStillOp::Present;
    dev.ExternalStill(req); assert(req.accepted && dev.stillHeld);
    req.op = VaapiStillOp::Release;
    dev.ExternalStill(req);
    assert(req.accepted && !dev.stillHeld && dev.blacks == 3);
    assert(dev.PresentStill(std::make_shared<StillImage>(), "native player"));
    dev.SetExternalStillMode(false);
    assert(dev.stillHeld && dev.stillCaption == "native player");
    dev.ClearStill();
    assert(!dev.stillHeld);
}
'''
with tempfile.TemporaryDirectory() as d:
    p = Path(d) / "contract.cpp"
    p.write_text(prefix + "\n" + methods + suffix)
    exe = Path(d) / "contract"
    subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-I", str(root / "src"), str(p), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("VAAPIVIDEO_EXTERNAL_STILL_DEVICE_CONTRACT=PASS")
