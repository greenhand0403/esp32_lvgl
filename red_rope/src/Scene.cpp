#include "Scene.h"
#include <initializer_list>
#include <string.h>
#include <assert.h>

namespace {
constexpr uint16_t navy=0x0885, edge=0x4228, gold=0xFE4D, coral=0xFB6C, ice=0x6EFC;
uint16_t blend(uint16_t fg, uint16_t bg, unsigned alpha) {
    if (alpha == 255) return fg;
    unsigned a = (alpha+4)>>3;
    unsigned rb = ((fg&0xf81f)*a + (bg&0xf81f)*(32-a))>>5;
    unsigned g  = ((fg&0x07e0)*a + (bg&0x07e0)*(32-a))>>5;
    return (rb&0xf81f) | (g&0x07e0);
}

int glance(int t) {
    if (t < 190 || t > 1066) return 1;
    return t<260 ? 91 : t<550 ? 90 : t<618 ? 91 : t<686 ? 92 : t<996 ? 93 : 92;
}

int soloPose(const Game &g, int dt) {
    if (g.mode==Won) return glance((g.time-60000)%2026-960);
    int d = g.cue()-1;
    if (g.judged) {
        int age = g.since();
        if (g.grade == Miss)
            return age >= 115 ? 1 : 114+7*d+(age<25 ? 0 : age<83 ? 1 : 2);
        if (dt >= 271) return 1;
        return 110+7*d+(age<18 ? 0 : dt<122 ? 1 : dt<223 ? 2 : 3);
    }
    if (dt >= -450) {
        const int base[] = {68,79,24,35};
        return base[d]+(dt < -263 ? 0 : dt < -209 ? 1 : dt < -105 ? 2 : 3);
    }
    return glance(g.time-39165);
}
}

// Packed palette + per-row (start, length, palette indices), terminated by 255.
void Scene::sprite(unsigned offset, int x, int y) {
    if (!offset) return;
    const uint8_t *p = assets+offset;
    x += int8_t(p[0]);
    y += int8_t(p[1]);
    int end = y+p[2];
    if (end <= top || y >= top+rows) return;
    const uint8_t *palette = p+4;
    p = palette+3*p[3];
    for (; y < end && y < top+rows; ++y) {
        while (*p != 255) {
            int col = x+*p++;
            int len = *p++;
            if (y >= top) {
                for (int i=0; i<len; ++i) {
                    if (unsigned(col+i) >= width) continue;
                    const uint8_t *c = palette+3*p[i];
                    auto &pixel = pixels[(y-top)*width+col+i];
                    pixel = blend(c[0] | (c[1]<<8), pixel, c[2]);
                }
            }
            p += len;
        }
        ++p;
    }
}

void Scene::box(int x, int y, int w, int h, uint16_t color) {
    assert(x >= 0 && x+w <= width);
    for (int line=y; line<y+h; ++line) {
        if (line<top || line>=top+rows) continue;
        uint16_t *row = pixels+(line-top)*width+x;
        for (int i=0; i<w; ++i) row[i]=color;
    }
}

void Scene::number(int x, int y, int value) {
    sprite(art::digits[value/10],x-5,y);
    sprite(art::digits[value%10],x+5,y);
}

void Scene::actors(const Game &g) {
    int dt = g.time-g.target(), age = g.since();
    int d = g.cue()-1, a = g.answer()-1;
    bool rescue = g.phase()==2, solo = g.phase()==3;
    bool active = dt >= -820 && dt < 415;
    bool miss = g.grade == Miss;
    if (solo) {
        sprite(art::solo[soloPose(g,dt)],120,130);
    } else {
        int dancer = 1, king = 1, hazard = 0;
        const int base[] = {47,58,25,36};
        if (active) {
            king = base[d] + (dt < -750 ? 0 : dt < -690 ? 2 : dt < -635 ? 3 :
                             dt < -545 ? 4 : dt < -445 ? 5 : 4);
            if (rescue) {
                king = base[d] + (dt < -733 ? 0 : dt < -644 ? 2 : dt < -540 || d==2 ? 3 : 4);
                hazard = 6*d+(dt < -640 ? 1 : dt < -487 ? 2 : dt < -355 ? 3 :
                              dt < -229 ? 2 : dt < -106 ? 3 : 4);
            }
            if (g.judged && rescue) {
                int frame = age<34 ? 0 : dt<346 ? 1 : 2;
                dancer = miss ? 71+4*d : 68+4*a+frame;
                king = miss ? 97+4*d : 94+4*a+frame;
                if (miss || age>=105) hazard = 6*d+(miss ? 6 : 5);
                if (dt>=315) hazard = 0;
                if (dt>=391) dancer = king = 1;
            } else if (g.judged) {
                int frame = miss ? (age<100 || age>=185 ? 12 : 11) :
                            age<45 ? 4 : age<85 ? 6 : age<195 ? 7 :
                            age<295 ? 8 : age<345 ? 9 : 10;
                if (age < (miss ? 240 : 380)) dancer = 11*a+frame;
                int back = d<2 ? dt-241 : age;
                if (back>=0) king = back>=125 ? 1 : base[d]+(back<65 ? 6 : 7);
            }
        }
        sprite(art::dancer[dancer],120,130);
        sprite(art::king[king],120,80);
        if (hazard) sprite(art::hazard[hazard],120,80);
        if (g.judged && age<174) {
            sprite(art::fire[(miss ? 6 : 3)+(age<48 ? 0 : age<106 ? 1 : 2)],114,165);
        } else if (!g.judged && dt>=0) {
            sprite(art::fire[2],114,165);
        } else if (!g.judged && dt>=-656) {
            // Seven 93.75 ms steps, lit for the first 57 ms of each step.
            int tick = (dt*4+2625)/375;
            const int xs[][7] = {{-36,-28,-23,-24,-24,-21,-17},
                                 {34,-1,-23,-24,-24,-21,-17},
                                 {2,-19,-23,-24,-24,-21,-17}};
            const int ys[] = {116,93,69,47,21,-8,-39};
            if ((dt*4+2625)%375<228)
                sprite(art::fire[1],120+xs[d<2?d:2][tick]/2,130-ys[tick]/2);
        }
    }
    int knot = solo ? 15+g.cuts : g.knots+1;
    if (age<105 && g.judged) {
        if (solo && miss) knot = 32+g.cuts;
        else if (g.knotBeat() && !miss) knot = 18+g.knots;
    }
    sprite(art::knots[knot],197,52);
}

void Scene::panel(const Game &g) {
    box(0,220,240,1,gold);
    if (g.mode==Home) {
        sprite(art::start,120,242);
        box(22,242,44,1,gold);
        box(174,242,44,1,gold);
        sprite(art::practice,120,268);
        box(12,285,216,1,edge);
        sprite(art::controls,120,302);
        return;
    }
    if (g.mode!=Playing) {
        unsigned label = g.mode==Lost ? art::fail : g.practice ? art::done :
                         g.perfect==61 ? art::win : art::clear;
        sprite(label,120,242);
        sprite(art::score,97,269);
        number(146,269,g.perfect);
        sprite(art::retry,120,299);
        return;
    }
    int phase = g.phase(), dt = g.time-g.target();
    int lead = phase==3 ? 450 : 820;
    uint16_t accent = phase==1 ? gold : phase==2 ? coral : ice;
    unsigned label = g.practice ? art::training :
                     phase==1 ? art::round1 : phase==2 ? art::round2 : art::round3;
    sprite(label,46,240);
    number(188,240,g.beat);
    sprite(art::digits[10],204,240);
    number(220,240,61);
    if (g.jumpReady) sprite(art::pressed,123,240);
    else if (g.lastKey && g.time-g.keyAt<110) sprite(art::arrow[g.lastKey],123,240);
    if (g.judged && (g.since()<300 || g.fatal)) {
        sprite(g.grade==Perfect ? art::perfect : g.grade==Good ? art::good : art::miss,120,273);
    } else if (dt < -lead) {
        sprite(phase==1 ? art::ready1 : phase==2 ? art::ready2 : art::ready3,120,273);
    } else if (phase!=3) {
        sprite(art::arrow[g.cue()],120,273);
    } else {
        // In the solo the player must read the pharaoh's pose.
        for (int i=0; i<3; ++i) box(92+i*20,270,16,5,i<3-g.cuts ? ice : edge);
    }
    if (dt>=-lead && !g.judged) {
        int gap = dt<0 ? -dt*80/lead : 0;
        for (int side : {-1,1}) {
            int x = 120+side*(26+gap);
            box(side<0 ? 13 : 145,273,83,1,edge);
            box(x-2,267,4,13,accent);
            box(x-4,271,8,5,accent);
        }
    }
    box(12,303,216,3,edge);
    int elapsed = g.practice ? g.time-38750 : g.time;
    int progress = elapsed*216/(g.practice ? 21250 : 60000);
    if (progress>0) box(12,303,progress>216 ? 216 : progress,3,accent);
}

void Scene::draw(const Game &game) {
    if (top>=40 && top<220) {
        int offset = (game.phase()==3 ? 180 : 0) + top-40;
        memcpy(pixels, assets+offset*width*2, rows*width*2);
        actors(game);
    } else {
        box(0,top,width,rows,navy);
        if (top<40) {
            box(10,12,3,16,coral);
            sprite(art::title,58,20);
            sprite(art::score,153,20);
            number(211,20,game.perfect);
            box(0,39,width,1,gold);
        } else panel(game);
    }
}
