// SPDX-License-Identifier: AGPL-3.0-or-later
#include "src/mediaplayer-svdrp.h"
#include <cassert>
#include <iostream>

int main() {
    using Action = MediaSvdrpRequest::Action;
    const auto pause = ParseMediaSvdrp("42 pause");
    assert(pause && pause->session == 42 && pause->action == Action::Pause);
    assert(ParseMediaSvdrp("42 resume")->action == Action::Resume);
    assert(ParseMediaSvdrp("42 stop")->action == Action::Stop);
    const auto seek = ParseMediaSvdrp(" 4294967295 seek -10000 ");
    assert(seek && seek->session == UINT32_MAX && seek->action == Action::Seek && seek->value == -10000);
    for (auto bad : {"", "0 pause", "-1 stop", "4294967296 pause", "1 pause 0",
                     "1 seek", "1 seek 2147483648", "1 seek -2147483649", "1 seek 1x",
                     "1 stop extra", "1 play", "1 pause\n"}) {
        assert(!ParseMediaSvdrp(bad));
    }
    std::cout << "MEDIAPLAYER_SESSION_SVDRP=PASS\n";
}
