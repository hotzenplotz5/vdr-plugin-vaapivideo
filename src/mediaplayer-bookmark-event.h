// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <type_traits>

// Optional producer-to-consumer VDR service. No URI or account data.
struct MediaPlayerBookmarkEventV1 {
    static constexpr const char *Id = "MediaPlayer-Bookmark-v1.0";
    std::uint32_t size{sizeof(MediaPlayerBookmarkEventV1)};
    std::uint32_t session{};
    std::int32_t positionMs{}; // zero: no resume point, never proof of EOF
    std::int32_t durationMs{}; // zero: unknown
};
static_assert(sizeof(MediaPlayerBookmarkEventV1) == 16);
static_assert(std::is_trivially_copyable_v<MediaPlayerBookmarkEventV1>);

namespace MediaPlayerBookmarks {
inline auto MakeEvent(std::uint32_t session, bool singleLocalVideo, int position, int duration)
    -> MediaPlayerBookmarkEventV1 {
    if (!session || !singleLocalVideo || position < 0 || (duration > 0 && position > duration)) {
        return {};
    }
    return {.session = session, .positionMs = position, .durationMs = duration > 0 ? duration : 0};
}
} // namespace MediaPlayerBookmarks
