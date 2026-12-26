// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <limits>
#include <string>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libavutil/mem.h>
}

namespace bookmark_duration {
// Metadata only: already-bookmarked local regular files, custom AVIO with
// a byte/time budget. Never start playback, open a decoder or follow playlists.
struct BookmarkProbe {
    int fd{-1};
    int64_t remaining{8 * 1024 * 1024};
    std::chrono::steady_clock::time_point deadline;
    bool expired() const { return std::chrono::steady_clock::now() >= deadline; }
};

inline auto ProbeBookmarkDuration(const std::string &uri) -> int {
    if (uri.empty() || uri.front() != '/') return 0;
    BookmarkProbe probe;
    probe.fd = open(uri.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (probe.fd < 0) return 0;
    struct CloseFd { int fd; ~CloseFd() { close(fd); } } closeFd{probe.fd};
    struct stat st{};
    if (fstat(probe.fd, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
    probe.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    auto *buffer = static_cast<unsigned char *>(av_malloc(32768));
    if (!buffer) return 0;
    AVIOContext *io = avio_alloc_context(buffer, 32768, 0, &probe,
        [](void *opaque, uint8_t *dst, int wanted) -> int {
            auto &p = *static_cast<BookmarkProbe *>(opaque);
            if (p.expired() || p.remaining <= 0) return AVERROR_EXIT;
            const auto n = read(p.fd, dst, static_cast<size_t>(std::min<int64_t>(wanted, p.remaining)));
            if (n < 0) return AVERROR(errno);
            if (n == 0) return AVERROR_EOF;
            p.remaining -= n;
            return static_cast<int>(n);
        }, nullptr,
        [](void *opaque, int64_t offset, int whence) -> int64_t {
            auto &p = *static_cast<BookmarkProbe *>(opaque);
            if (p.expired()) return AVERROR_EXIT;
            if (whence == AVSEEK_SIZE) {
                struct stat info{};
                return fstat(p.fd, &info) == 0 ? info.st_size : AVERROR(errno);
            }
            const auto pos = lseek(p.fd, offset, whence & ~AVSEEK_FORCE);
            return pos < 0 ? AVERROR(errno) : pos;
        });
    if (!io) { av_free(buffer); return 0; }
    struct CloseIo {
        AVIOContext *io;
        ~CloseIo() { av_freep(&io->buffer); avio_context_free(&io); }
    } closeIo{io};
    AVFormatContext *fmt = avformat_alloc_context();
    if (!fmt) return 0;
    fmt->pb = io;
    fmt->flags |= AVFMT_FLAG_CUSTOM_IO;
    fmt->interrupt_callback = {[](void *opaque) -> int {
        return static_cast<BookmarkProbe *>(opaque)->expired() ? 1 : 0;
    }, &probe};
    // Disallow nested demuxer I/O, even for malformed local containers.
    fmt->io_open = [](AVFormatContext *, AVIOContext **, const char *, int, AVDictionary **) -> int {
        return AVERROR(EPERM);
    };
    AVDictionary *opts = nullptr;
    av_dict_set(&opts, "format_whitelist", "matroska,webm,mov,mp4,m4a,3gp,3g2,mj2,avi,mpegts,mpeg,asf,flv,ogg", 0);
    av_dict_set_int(&opts, "probesize", 2 * 1024 * 1024, 0);
    av_dict_set_int(&opts, "analyzeduration", 1000000, 0);
    const int opened = avformat_open_input(&fmt, uri.c_str(), nullptr, &opts);
    av_dict_free(&opts);
    if (opened < 0) return 0;
    if (fmt->duration <= 0 && !probe.expired()) {
        if (avformat_find_stream_info(fmt, nullptr) < 0) {
            avformat_close_input(&fmt);
            return 0;
        }
    }
    const int64_t ms = fmt->duration > 0 && fmt->duration_estimation_method != AVFMT_DURATION_FROM_BITRATE
        ? fmt->duration / 1000 : 0;
    avformat_close_input(&fmt);
    return ms > 0 && ms <= std::numeric_limits<int>::max() ? static_cast<int>(ms) : 0;
}
} // namespace bookmark_duration
