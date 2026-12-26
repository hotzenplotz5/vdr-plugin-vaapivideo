// SPDX-License-Identifier: AGPL-3.0-or-later
#include "src/bookmark-duration-probe.h"
#include <cassert>
#include <iostream>

int main(int argc, char **argv){
    assert(argc==4);
    // 2-second local Matroska fixture, plus a regular non-media file and FIFO.
    const int duration=bookmark_duration::ProbeBookmarkDuration(argv[1]);
    assert(duration>=1900 && duration<=2100);
    assert(bookmark_duration::ProbeBookmarkDuration(argv[2])==0);
    assert(bookmark_duration::ProbeBookmarkDuration(argv[3])==0);
    assert(bookmark_duration::ProbeBookmarkDuration("https://example.invalid/video.mkv")==0);
    std::cout<<"BOOKMARK_CONTAINER_DURATION=PASS\n";
}
