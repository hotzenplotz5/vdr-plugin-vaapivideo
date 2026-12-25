// SPDX-License-Identifier: MIT
#include "../src/mediaplayer-bookmark-queue.h"
#include <cassert>
#include <cstdio>
#include <thread>

int main() {
    using MediaPlayerBookmarks::MakeEvent;
    MediaPlayerBookmarkQueue queue;
    queue.Push(MakeEvent(0,true,1,2));
    queue.Push(MakeEvent(1,false,1,2));
    queue.Push(MakeEvent(1,true,3,2));
    queue.Drain([](auto &){ assert(false); });
    std::thread producer([&]{queue.Push(MakeEvent(7,true,12345,90000));});
    producer.join();
    int count=0;
    queue.Drain([&](auto &e){
        assert(e.size==16 && e.session==7 && e.positionMs==12345 && e.durationMs==90000);
        ++count;
        queue.Push(MakeEvent(8,true,0,-1));
    });
    queue.Drain([&](auto &e){
        assert(e.session==8 && !e.positionMs && !e.durationMs);
        ++count;
    });
    queue.Drain([](auto &){assert(false);});
    assert(count==2);
    for(unsigned i=1;i<=10;++i) queue.Push(MakeEvent(i,true,500,700));
    queue.Drain([&](auto &e){++count; assert(e.session==unsigned(count));});
    assert(count==10);
    std::puts("MP7_BOOKMARK_EVENT=PASS");
}
