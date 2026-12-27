// SPDX-License-Identifier: AGPL-3.0-or-later
#include "src/mediaplayer-svdrp.h"
#include "src/mediaplayer-bookmarks-v1.h"
#include "src/mediaplayer-playlist-url.h"
#include <cassert>
#include <vector>
#include <string>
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
    struct Bookmark { int positionMs; std::string uri; int durationMs; };
    const std::vector<Bookmark> bookmarks{
        {12345,"/video/Film A.mkv",60000},{23456,"/video/Old.mkv",0},
        {0,"/video/Finished.mkv",1},{1,"https://invalid",0},
        {1,std::string(4096,'x'),0},{1,"/video/Z.mkv",0}};
    MediaplayerBookmarksV1 wire{}; wire.size=sizeof(wire);
    assert(CopyMediaplayerBookmarks(&wire,bookmarks));
    assert(wire.count==3 && wire.entries[0].positionMs==12345);
    assert(wire.entries[0].durationMs==60000 && wire.entries[1].durationMs==0);
    assert(std::string(wire.entries[1].uri)=="/video/Old.mkv");
    assert(std::string(wire.entries[2].uri)=="/video/Z.mkv");
    assert(wire.entries[3].uri[0]==0 && bookmarks.size()==6);
    uint32_t wrong=4; assert(!CopyMediaplayerBookmarks(&wrong,bookmarks)&&wrong==4);
    assert(CopyMediaplayerBookmarks(nullptr,bookmarks));
    using playlist_url::Resolve;
    using playlist_url::Display;
    const std::string effective="https://redirect.invalid/new/folder/list.m3u?signature=secret";
    assert(Resolve(effective,"../video.mp4?token=abc")=="https://redirect.invalid/new/video.mp4?token=abc");
    assert(Resolve(effective,"./clip.mp4")=="https://redirect.invalid/new/folder/clip.mp4");
    assert(Resolve(effective,"/root/clip.mp4")=="https://redirect.invalid/root/clip.mp4");
    assert(Resolve(effective,"?token=next")=="https://redirect.invalid/new/folder/list.m3u?token=next");
    assert(Resolve(effective,"#track")=="https://redirect.invalid/new/folder/list.m3u?signature=secret#track");
    assert(Resolve("https://user:pass@old.invalid/a/list","//cdn.invalid/vod")=="https://cdn.invalid/vod");
    assert(Resolve("https://host.invalid","clip.mp4")=="https://host.invalid/clip.mp4");
    assert(Resolve(effective,"https://other.invalid/a/../b?sig=raw")=="https://other.invalid/a/../b?sig=raw");
    assert(Resolve(effective,"concat:bad")=="https://redirect.invalid/new/folder/concat:bad");
    assert(Display("https://user:pass@host/secret/movie?token=abc")=="Network stream");
    assert(Display("rtsp://host/secret")=="Network stream");
    assert(Display("concat:secret")=="Network stream");
    assert(Display("/video/A:B.mkv")=="/video/A:B.mkv");
    std::cout << "MP12_PLAYLIST_URL=PASS\n";
    std::cout << "MEDIAPLAYER_BOOKMARK_SNAPSHOT=PASS\n";
    std::cout << "MEDIAPLAYER_SESSION_SVDRP=PASS\n";
}
