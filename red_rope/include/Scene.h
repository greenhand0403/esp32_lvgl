#pragma once
#include "Game.h"

// One horizontal strip of the 240 x 320 composition, shared by LVGL and desktop tests.
struct Scene {
    static constexpr int width = 240, rows = 20;
    const uint8_t *assets;
    uint16_t *pixels;
    int top;

    void draw(const Game &game);
    void actors(const Game &game);
    void panel(const Game &game);
    void sprite(unsigned offset, int x, int y);
    void box(int x, int y, int w, int h, uint16_t color);
    void number(int x, int y, int value);
};
