#!/usr/bin/env python3
"""Compile the fork's actual LPCM normalization and service dispatch snippets
against the 1.14 owner names, without VDR/FFmpeg hardware dependencies."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
audio = (root / "src/audio.cpp").read_text()
plugin = (root / "vaapivideo.cpp").read_text()
start = audio.index("        auto frameFormat =", audio.index("auto cAudioProcessor::DecodeToPcm(const AVPacket"))
end = audio.index("        // The decoded layout", start)
pcm = audio[start:end]
start = plugin.index('    if (std::strcmp(serviceId, VDR_LPCM24_SERVICE)')
end = plugin.index('    if (std::strcmp(serviceId, MediaplayerBookmarkDurationsService)', start)
services = plugin[start:end]
source = r'''
#include "pcm-samples.h"
#include "lpcm-output-service.h"
#include "still-service.h"
#include <cassert>
#include <memory>
#include <vector>

enum AVSampleFormat { AV_SAMPLE_FMT_S16, AV_SAMPLE_FMT_S32 };
enum AVCodecID { AV_CODEC_ID_PCM_DVD, AV_CODEC_ID_OTHER };
struct AVCodecContext { AVCodecID codec_id; };
struct Frame {
    int format = AV_SAMPLE_FMT_S16;
    struct { int nb_channels = 2; } ch_layout;
    int nb_samples = 1;
    uint8_t *data[1];
};
class cAudioProcessor {
public:
    std::unique_ptr<AVCodecContext> codecCtx;
    bool Check(Frame *frame, bool expectPromotion) {
''' + pcm + r'''
        assert((frameFormat == AV_SAMPLE_FMT_S32) == expectPromotion);
        if (expectPromotion) {
            assert(dvdPcm.size() == 2 && dvdPcm[0] == -65536 && dvdPcm[1] == 65536);
        } else assert(dvdPcm.empty());
        return true;
    }
};
class cDevice {};
class cVaapiDevice : public cDevice {
public:
    bool ready = true, primary = true;
    bool IsPrimaryDevice() const { return primary; }
    bool IsHardwareReady() const { return ready; }
    void ExternalStill(VaapiStillRequest_v1_0 &request) { request.accepted = ready; }
};
class cVaapiVideoPlugin {
public:
    cVaapiDevice *device = nullptr;
    bool Service(const char *serviceId, void *data) {
''' + services + r'''
        return false;
    }
};
int main() {
    cAudioProcessor audio;
    audio.codecCtx = std::make_unique<AVCodecContext>();
    int16_t samples[] = {-1, 1};
    Frame frame;
    frame.data[0] = reinterpret_cast<uint8_t *>(samples);
    audio.codecCtx->codec_id = AV_CODEC_ID_PCM_DVD;
    assert(audio.Check(&frame, true));
    audio.codecCtx->codec_id = AV_CODEC_ID_OTHER;
    assert(audio.Check(&frame, false));
    cVaapiDevice device, other;
    cVaapiVideoPlugin plugin;
    VdrLpcm24_v1_0 lpcm{sizeof(lpcm), &device, true};
    VaapiStillRequest_v1_0 still;
    assert(plugin.Service(VDR_LPCM24_SERVICE, &lpcm) && !lpcm.accepted);
    assert(plugin.Service("VaapiVideo-Still-v1.0", &still) && !still.accepted);
    plugin.device = &device;
    assert(plugin.Service(VDR_LPCM24_SERVICE, &lpcm) && lpcm.accepted);
    lpcm.device = &other;
    assert(plugin.Service(VDR_LPCM24_SERVICE, &lpcm) && !lpcm.accepted);
    lpcm.device = &device;
    device.primary = false;
    assert(plugin.Service(VDR_LPCM24_SERVICE, &lpcm) && !lpcm.accepted);
    device.primary = true;
    device.ready = false;
    assert(plugin.Service(VDR_LPCM24_SERVICE, &lpcm) && !lpcm.accepted);
    device.ready = true;
    assert(plugin.Service("VaapiVideo-Still-v1.0", &still) && still.accepted);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    code = Path(tmp) / "bindings.cpp"
    exe = Path(tmp) / "bindings"
    code.write_text(source)
    subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-I", str(root / "src"), str(code), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("VAAPIVIDEO_114_MIGRATION_BINDINGS=PASS")
