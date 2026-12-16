// SPDX-License-Identifier: MIT
#ifndef VAAPIVIDEO_STILL_LEASE_H
#define VAAPIVIDEO_STILL_LEASE_H
#include <cstdint>

// All access serialized by the output device's existing stillMutex.
// No runtime pointers, threads or VDR dependencies.
class StillLease {
public:
    auto SetVideoOnly(bool value) noexcept -> void {
        Revoke();
        videoOnly = value;
    }
    [[nodiscard]] auto Acquire() noexcept -> std::uint64_t {
        if (!videoOnly || active != 0) return 0;
        if (++counter == 0) ++counter;
        active = counter;
        sequence = 0;
        return active;
    }
    [[nodiscard]] auto Owns(std::uint64_t token) const noexcept -> bool {
        return token != 0 && token == active;
    }
    [[nodiscard]] auto Begin(std::uint64_t token, std::uint64_t next) noexcept -> bool {
        if (!Owns(token) || next <= sequence) return false;
        sequence = next;
        return true;
    }
    [[nodiscard]] auto Current(std::uint64_t token, std::uint64_t current) const noexcept -> bool {
        return Owns(token) && current != 0 && current == sequence;
    }
    auto Revoke() noexcept -> void { active = 0; sequence = 0; }
private:
    bool videoOnly{false};
    std::uint64_t active{0};
    std::uint64_t counter{0};
    std::uint64_t sequence{0};
};
#endif
