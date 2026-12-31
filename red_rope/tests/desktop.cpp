// Run from the project root. With --preview, also write RGB565 snapshots into .pio.
#include "Scene.h"
#include <cassert>
#include <fstream>
#include <vector>
#include <iostream>

static void inputTests() {
    Input d;
    assert(!d.poll(0,3,false));
    assert(!d.poll(1,1,false) && !d.poll(2,3,false)); // bounce
    assert(!d.poll(3,1,false) && d.poll(4,0,false)==Right);
    assert(!d.poll(5,2,false) && !d.poll(6,3,false));
    assert(!d.poll(7,2,false) && d.poll(8,0,false)==Left);
    assert(!d.poll(9,1,false) && !d.poll(10,3,false));
    for (int n=0; n<2; ++n) {
        uint32_t start=1000*n+100;
        assert(!d.poll(start,3,true));
        assert(!d.poll(start+cfg::debounceMs,3,true));
        uint32_t release=start+cfg::holdMs-1+n;
        assert(!d.poll(release,3,false));
        assert(d.poll(release+cfg::debounceMs,3,false)==(n ? Up : Down));
        assert(!d.poll(release+50,3,false));
    }
}

static Game level(int beat) {
    Game g;
    g.start(0,false);
    g.beat=beat;
    g.knots=beat<=15 ? 0 : beat<=30 ? 7 : 14;
    return g;
}

static void buttonTests() {
    for (int beat=1; beat<=61; ++beat) {
        if (level(beat).answer()<Up) continue;
        int w=level(beat).window();
        for (int offset : {-w-1,-w,0,w,w+1}) {
            Game g=level(beat);
            Key expected=g.answer();
            int edge=g.target()+offset;
            int press=expected==Up ? edge-45 : edge;
            int release=expected==Up ? edge : edge+60;
            Input d;
            int events=0;
            for (int i=press-5; i<=g.target()+315; ++i) {
                Key key=g.sample(d,i,3,i>=press && i<release);
                if (key) {
                    ++events;
                    assert(key==expected && i==edge+cfg::debounceMs);
                }
                if (i==edge+cfg::debounceMs && offset==0)
                    assert(g.grade==Perfect && g.error==0);
            }
            // A late edge can be discarded once the timeout has settled.
            assert(events<=1 && (events==1 || offset>w));
            assert(g.grade==(offset==0 ? Perfect : abs(offset)==w ? Good : Miss));
        }
    }
    // A prepared jump may start well before the window and survive contact bounce.
    Game jump=level(2);
    Input dial;
    int t=jump.target();
    for (int i=t-680; i<=t+40; ++i) {
        jump.sample(dial,i,3,i<t && i!=t-35);
        if (i==t-10) assert(jump.jumpReady && !jump.choice);
    }
    assert(jump.grade==Perfect && !jump.jumpReady && jump.error==0);

    // An already-held Down cannot trigger Up on the next beat.
    int pair=0;
    for (int i=1; i<61; ++i)
        if (level(i).answer()==Down && level(i+1).answer()==Up) { pair=i; break; }
    assert(pair);
    Game held=level(pair);
    Input sw;
    t=held.target();
    int next=level(pair+1).target();
    for (int i=t; i<=next+30; ++i) {
        Key key=held.sample(sw,i,3,i<next);
        assert(key==(i==t+cfg::debounceMs ? Down : None));
    }
    assert(held.beat==pair+1 && !held.choice && held.perfect==1);

    // Releasing after a missed jump must not select a menu item.
    Game lost=level(2);
    Input stuck;
    t=lost.target();
    for (int i=t-500; i<=t+800; ++i) lost.sample(stuck,i,3,i<t+700);
    assert(lost.mode==Lost);

    // Play the whole chart using physical button edges and quadrature steps.
    Game run=level(1);
    Input encoder;
    for (int i=0; i<=60000; ++i) {
        int dt=i-run.target();
        Key move=run.answer();
        bool pushed=move==Up ? dt>=-260 && dt<0 : move==Down && dt>=0 && dt<50;
        int ab=3;
        if (move==Left || move==Right) {
            if (dt==-1) ab=move==Left ? 2 : 1;
            if (dt==0) ab=0;
            if (dt==1) ab=move==Left ? 1 : 2;
        }
        run.sample(encoder,i,ab,pushed);
    }
    assert(run.mode==Won && run.perfect==61 && run.cuts==0);
}

static void logicTests() {
    assert(level(1).target()==1875 && level(15).target()==19375);
    assert(level(16).target()==21250 && level(30).target()==38750);
    assert(level(31).target()==40625 && level(61).target()==59375);
    for (int beat : {1,16,31}) {
        int limit=beat==31 ? 99 : 80;
        for (int sign : {-1,1}) {
            for (int value : {limit,limit+1,level(beat).window(),level(beat).window()+1}) {
                Game g=level(beat);
                int t=g.target();
                g.update(t+sign*value,g.answer());
                g.update(t+261);
                assert(g.grade==(value<=limit ? Perfect : value<=g.window() ? Good : Miss));
            }
        }
    }
    for (int beat : {1,16}) {
        Game g=level(beat);
        int t=g.target();
        g.update(t-100, g.answer()==Left ? Right : Left);
        g.update(t,g.answer()); // first in-window key wins
        assert(g.fatal);
        g.update(t+341);
        assert(g.mode==Lost);
        g.update(t+500,Down);
        assert(g.mode==Playing && g.beat==1 && !g.fatal);
        g.update(t+500+1875+241);
        assert(g.fatal);
    }
    Game g;
    g.update(42,Up);
    assert(g.practice && g.time==38750 && g.beat==31);
    for (int i=1; i<=3; ++i) {
        uint32_t t=g.origin+g.target();
        g.update(t+261);
        assert(g.cuts==i && g.fatal==(i==3));
        g.update(t+602);
    }
    assert(g.mode==Lost);
    g.update(5000,Up);
    assert(g.mode==Home);

    for (unsigned start : {0u,0xfffff000u}) {
        g.start(start,false);
        for (int i=0; i<=60000; ++i) {
            if (g.beat==16) assert(g.knots==7);
            if (g.beat>=31) assert(g.knots==14);
            Key expected=g.cue();
            if (g.beat>15 && g.beat<=30) {
                const Key opposite[]={None,Right,Left,Down,Up};
                expected=opposite[expected];
            }
            g.update(start+i,i==g.target() ? expected : None);
        }
        assert(g.beat==61 && g.perfect==61 && g.mode==Won && !g.cuts);
    }
}

int main(int argc,char**) {
    inputTests();
    buttonTests();
    logicTests();
    std::ifstream file("assets/graphics.bin",std::ios::binary);
    assert(file);
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),{});
    std::vector<uint16_t> screen(240*320);
    auto render=[&](Game g,const char *path=nullptr) {
        for (int y=0; y<320; y+=Scene::rows) {
            Scene s{data.data(),screen.data()+y*240,y};
            s.draw(g);
        }
        if (path && argc>1) {
            std::ofstream out(path,std::ios::binary);
            out.write(reinterpret_cast<char*>(screen.data()),screen.size()*2);
            assert(out);
        }
    };
    render(Game{},".pio/home.raw");
    Game g;
    g.start(0,false);
    for (int i=0; i<=60000; ++i) {
        g.update(i,i==g.target() ? g.answer() : None);
        if (i%16==0) render(g);
        if (i==1500) render(g,".pio/follow.raw");
        if (i==21180) render(g,".pio/rescue.raw");
        if (i==40500) render(g,".pio/solo.raw");
        if (i==44300) render(g,".pio/hit.raw");
    }
    render(g,".pio/win.raw");
    for (int i=1; i<=61; ++i) {
        Game bad=level(i);
        int target=bad.target();
        for (int j=0; j<=610; j+=10) {
            bad.update(target+j,j ? None : (bad.answer()==Left ? Right : Left));
            render(bad);
        }
    }
    std::cout << "PASS input, timing, scoring, replay, 61 beats, timeout, rollover, render\n";
}
