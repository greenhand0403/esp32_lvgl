#pragma once
#include <stdint.h>
#include "Assets.h"
#include "Settings.h"

enum Key { None, Left, Right, Up, Down };
enum Mode { Home, Playing, Lost, Won };
enum Grade { Waiting, Perfect, Good, Miss };

struct Input {
    bool down = false, raw = false, armed = false;
    enum ButtonAction { Idle, Menu, Jump, Consumed } action = Idle;
    uint32_t changed = 0, pressed = 0;
    int last = 3, travel = 0;

    // Hold the timeout at either physical edge until debounce resolves.
    uint32_t eventTime(uint32_t now, Key key) const {
        return (down != raw && !key) || key==Up || key==Down ? changed : now;
    }

    Key poll(uint32_t now, int ab, bool pushed, Mode mode=Home, Key expected=None) {
        if (pushed != raw) {
            raw = pushed;
            changed = now;
        }
        Key key = None;
        if (down != raw && now - changed >= cfg::debounceMs) {
            down = raw;
            if (down) {
                pressed = changed;
                if (mode != Playing) action = Menu;
                else if (expected == Up || expected == None) action = Jump;
                else {
                    // A new press is Down. Its release cannot score a second beat.
                    action = Consumed;
                    key = Down;
                }
            } else {
                if (action == Menu && mode != Playing)
                    key = changed - pressed >= cfg::holdMs ? Up : Down;
                else if (action == Jump && mode == Playing && expected == Up)
                    key = Up;
                action = Idle;
            }
        }
        // CLK/DT: clockwise 11 -> 01 -> 00 -> 10 -> 11. Reject single-edge bounce.
        static constexpr int delta[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
        if (ab == 3) {
            armed = true;
            travel = 0;
        } else if (armed) {
            travel += delta[last*4 + ab];
            if (travel >= 2 || travel <= -2) {
                armed = false;
                if (!key) key = ((travel > 0) != cfg::reverseDial) ? Right : Left;
            }
        }
        last = ab;
        return key;
    }
};

struct Game {
    Mode mode = Home;
    bool practice = false, fatal = false, judged = false;
    int beat = 1, perfect = 0, cuts = 0, knots = 0;
    int time = 0, feedbackAt = -1000, error = 0;
    Grade grade = Waiting;
    Key choice = None, lastKey = None;
    bool jumpReady = false;
    int keyAt = -1000;
    uint32_t origin = 0;

    int phase() const { return beat <= 15 ? 1 : beat <= 30 ? 2 : 3; }
    int target() const {
        return (phase() == 1 ? 625 + 1250*beat :
                phase() == 2 ? 1250 + 1250*beat : 21250 + 625*beat);
    }
    Key cue() const { return Key(art::chart[beat-1] - '0'); }
    Key answer() const { return phase() == 2 ? Key(((cue()-1)^1)+1) : cue(); }
    int window() const { return phase() == 3 ? 190 : 240; }
    int since() const { return time - feedbackAt; }
    Key sample(Input &dial, uint32_t now, int ab, bool pushed) {
        // During recovery the player may already be holding for the next jump.
        Key expected = mode == Playing && !judged && !choice ? answer() : None;
        Key key = dial.poll(now, ab, pushed, mode, expected);
        update(mode == Playing ? dial.eventTime(now,key) : now, key);
        jumpReady = dial.action == Input::Jump && !judged && !choice && answer() == Up;
        return key;
    }
    bool knotBeat() const {
        int local = beat > 15 ? beat-15 : beat;
        return phase() != 3 && (local == 15 || (local <= 12 && local%2 == 0));
    }
    void start(uint32_t now, bool solo) {
        *this = Game{};
        mode = Playing;
        practice = solo;
        if (solo) { beat = 31; knots = 14; }
        origin = now - (solo ? 38750u : 0u);
        time = int(now-origin)-cfg::offsetMs;
    }
    void update(uint32_t now, Key key = None) {
        if (mode != Playing) {
            if (key == Down) start(now, mode != Home && practice);
            else if (key == Up) {
                if (mode == Home) start(now, true);
                else *this = Game{};
            }
            else if (mode == Won) time = int(now-origin)-cfg::offsetMs;
            return;
        }
        time = int(now-origin)-cfg::offsetMs;
        int dt = time-target();
        if (fatal) {
            if (since() >= 340) mode = Lost;
            return;
        }
        if (key) {
            lastKey = key;
            keyAt = time;
        }
        // Settle the first in-window input on the beat, as in v701.
        if (!judged) {
            if (!choice && key && dt >= -window() && dt <= window()) {
                choice = key;
                error = dt;
            }
            if ((choice && dt >= 0) || dt > (phase() == 3 ? 260 : 240)) {
                judged = true;
                feedbackAt = time;
                if (choice == answer()) {
                    int limit = phase() == 3 ? 99 : 80;
                    grade = error >= -limit && error <= limit ? Perfect : Good;
                    if (grade == Perfect) ++perfect;
                    if (knotBeat()) ++knots;
                } else {
                    grade = Miss;
                    if (phase() == 3) ++cuts;
                    fatal = phase() < 3 || cuts == 3;
                }
            }
        }
        if (judged && !fatal && dt >= (phase() == 3 ? 316 : 415)) {
            if (beat < 61) {
                ++beat;
                choice = None;
                judged = false;
            } else if (time >= 60000) mode = Won;
        }
    }
};
