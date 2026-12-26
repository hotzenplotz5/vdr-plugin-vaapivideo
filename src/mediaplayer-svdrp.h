// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

struct MediaSvdrpRequest {
    uint32_t session{};
    enum class Action { Pause, Resume, Seek, Stop } action{};
    int32_t value{};
};

// A nonzero session is mandatory. Never interpret a missing session as "current".
inline auto ParseMediaSvdrp(std::string_view input) -> std::optional<MediaSvdrpRequest> {
    auto token = [&input]() {
        const auto first = input.find_first_not_of(" \t");
        if (first == input.npos) {
            input = {};
            return std::string_view{};
        }
        input.remove_prefix(first);
        const auto end = input.find_first_of(" \t");
        const auto word = input.substr(0, end);
        input.remove_prefix(word.size());
        return word;
    };
    auto number = [](std::string_view word, auto &value) {
        if (word.empty()) {
            return false;
        }
        const auto result = std::from_chars(word.data(), word.data() + word.size(), value);
        return result.ec == std::errc{} && result.ptr == word.data() + word.size();
    };
    MediaSvdrpRequest request;
    if (!number(token(), request.session) || request.session == 0) {
        return std::nullopt;
    }
    const auto action = token();
    using Action = MediaSvdrpRequest::Action;
    if (action == "pause") {
        request.action = Action::Pause;
    } else if (action == "resume") {
        request.action = Action::Resume;
    } else if (action == "seek") {
        request.action = Action::Seek;
        if (!number(token(), request.value)) {
            return std::nullopt;
        }
    } else if (action == "stop") {
        request.action = Action::Stop;
    } else {
        return std::nullopt;
    }
    if (!token().empty()) {
        return std::nullopt;
    }
    return request;
}
