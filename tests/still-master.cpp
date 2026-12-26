// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline test of the actual still-master conversion; no VDR, DRM or tuner.
#include "src/image.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <vector>

// The only VDR runtime calls reached by this isolated conversion are logging.
// Production image.cpp and filter.cpp are linked, not substitute algorithms.
int SysLogLevel = 0;
auto syslog_with_tid(int, const char *, ...) -> void {}

auto main() -> int {
    constexpr int kW = 1024;
    constexpr int kH = 8;
    constexpr int kStride = kW * 6;
    std::vector<uint8_t> rgb(static_cast<size_t>(kStride * kH));
    for (size_t y = 0; y < static_cast<size_t>(kH); ++y) {
        for (size_t x = 0; x < static_cast<size_t>(kW); ++x) {
            const auto code = static_cast<uint16_t>(x * 65535 / (kW - 1));
            const size_t offset = y * kStride + x * 6;
            for (size_t c = 0; c < 3; ++c) {
                rgb[offset + 2*c] = static_cast<uint8_t>(code & 255);
                rgb[offset + 2*c + 1] = static_cast<uint8_t>(code >> 8);
            }
        }
    }
    const auto original = rgb;
    assert(!PrepareStillFromRgb48({}, kW, kH, kStride, AVCOL_PRI_BT2020, AVCOL_TRC_SMPTE2084));
    assert(!PrepareStillFromRgb48(rgb, kW, kH, kStride-1, AVCOL_PRI_BT2020, AVCOL_TRC_SMPTE2084));
    assert(!PrepareStillFromRgb48(rgb, 4000, 4000, kStride, AVCOL_PRI_BT2020, AVCOL_TRC_SMPTE2084));
    assert(!PrepareStillFromRgb48(rgb, kW, kH, kStride, AVCOL_PRI_UNSPECIFIED, AVCOL_TRC_SMPTE2084));
    assert(!PrepareStillFromRgb48(rgb, kW, kH, kStride, AVCOL_PRI_BT2020, AVCOL_TRC_UNSPECIFIED));
    for (const auto transfer : {AVCOL_TRC_SMPTE2084, AVCOL_TRC_ARIB_STD_B67}) {
        const auto image = PrepareStillFromRgb48(rgb, kW, kH, kStride, AVCOL_PRI_BT2020, transfer);
        assert(image && image->frame);
        assert(image->frame->format == AV_PIX_FMT_YUV444P10LE);
        assert(image->frame->width == kW && image->frame->height == kH);
        assert(image->frame->color_trc == transfer);
        assert(image->frame->color_primaries == AVCOL_PRI_BT2020);
        assert(image->frame->color_range == AVCOL_RANGE_MPEG);
        assert(image->hdr.kind == (transfer == AVCOL_TRC_SMPTE2084 ? StreamHdrKind::Hdr10 : StreamHdrKind::Hlg));
        assert(image->peakNits > 500);
        std::set<unsigned> levels;
        const auto *row = image->frame->data[0];
        for (size_t x = 0; x < static_cast<size_t>(kW); ++x)
            levels.insert(static_cast<unsigned>(row[2*x]) | (static_cast<unsigned>(row[2*x+1]) << 8));
        assert(levels.size() > 256);
        assert(rgb == original);
    }
    return std::puts("VAAPIVIDEO_EXTERNAL_RGB48_HDR_MASTER=PASS") < 0 ? 1 : 0;
}
