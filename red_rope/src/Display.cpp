#include <Arduino.h>
#include <driver/gpio.h>
#include <TFT_eSPI.h>
#include <lvgl.h>
#include "Scene.h"
#include "Display.h"

extern const uint8_t graphics[] asm("_binary_assets_graphics_bin_start");
static TFT_eSPI tft(240,320);
static constexpr int W=Scene::width, H=Scene::rows, count=320/H;
static lv_obj_t *strips[count];
static uint16_t *buffers[count];
static uint16_t scratch[W*H];
static lv_color_t transfer[W*H];
static_assert(sizeof(lv_color_t)==2);
static uint32_t bootPixels, bootChanges;
static bool firstFrame = true;

static void flush(lv_disp_drv_t *drv, const lv_area_t *rect, lv_color_t *colors) {
    int w=lv_area_get_width(rect), h=lv_area_get_height(rect);
    if (firstFrame) {
        bootPixels += w*h;
        for (int i=1; i<w*h; ++i)
            if (colors[i].full != colors[i-1].full) ++bootChanges;
    }
    // Reissue the address every four rows to contain any lost SPI clocks.
    for (int y=0; y<h; y+=4) {
        int lines = h-y < 4 ? h-y : 4;
        tft.startWrite();
        tft.setAddrWindow(rect->x1,rect->y1+y,w,lines);
        tft.pushColors(&colors[y*w].full, w*lines, true);
        tft.endWrite();
    }
    lv_disp_flush_ready(drv);
}

void initScreen() {
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);
    delay(80);
    Serial.printf("TFT BL GPIO%d=%d, SCLK=%d MOSI=%d CS=%d DC=%d RST=%d\n",
                  TFT_BL, digitalRead(TFT_BL), TFT_SCLK, TFT_MOSI, TFT_CS, TFT_DC, TFT_RST);
    tft.begin();
    // Reduce ringing on the breadboard jumper wires.
    gpio_set_drive_capability(gpio_num_t(TFT_SCLK), GPIO_DRIVE_CAP_1);
    gpio_set_drive_capability(gpio_num_t(TFT_MOSI), GPIO_DRIVE_CAP_1);
    tft.setRotation(2);
    if (digitalRead(cfg::sw)==LOW) {
        tft.fillRect(0,0,80,320,TFT_RED);
        tft.fillRect(80,0,80,320,TFT_GREEN);
        tft.fillRect(160,0,80,320,TFT_BLUE);
        delay(1600);
    }
    lv_init();
    static lv_disp_draw_buf_t draw;
    static lv_disp_drv_t driver;
    lv_disp_draw_buf_init(&draw,transfer,nullptr,W*H);
    lv_disp_drv_init(&driver);
    driver.hor_res = W;
    driver.ver_res = 320;
    driver.draw_buf = &draw;
    driver.flush_cb = flush;
    lv_disp_drv_register(&driver);
    lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_SCROLLABLE);
    for (int i=0; i<count; ++i) {
        buffers[i] = static_cast<uint16_t *>(calloc(W*H,sizeof(uint16_t)));
        if (!buffers[i]) abort();
        strips[i] = lv_canvas_create(lv_scr_act());
        lv_canvas_set_buffer(strips[i], buffers[i], W,H,LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_size(strips[i], W,H);
        lv_obj_set_pos(strips[i],0,i*H);
    }
    lv_obj_update_layout(lv_scr_act());
    lv_obj_invalidate(lv_scr_act());
    showGame(Game{});
    firstFrame = false;
    Serial.printf("LVGL pixels=%lu transitions=%lu BL=%d RST=%d CS=%d\n",
                  bootPixels, bootChanges, digitalRead(TFT_BL), digitalRead(TFT_RST), digitalRead(TFT_CS));
}

// Update each canvas in place and invalidate the smallest changed rectangle in it.
void showGame(const Game &game) {
    for (int i=0; i<count; ++i) {
        Scene scene{graphics,scratch,i*H};
        scene.draw(game);
        int left=W, right=-1, first=H, last=-1;
        for (int y=0; y<H; ++y) {
            uint16_t *old = buffers[i]+y*W, *line = scratch+y*W;
            if (!memcmp(old,line,W*2)) continue;
            int x=0, end=W-1;
            while (old[x]==line[x]) ++x;
            while (old[end]==line[end]) --end;
            if (x<left) left=x;
            if (end>right) right=end;
            if (first==H) first=y;
            last=y;
            memcpy(old+x,line+x,(end-x+1)*2);
        }
        if (last<0) continue;
        lv_area_t rect{lv_coord_t(left),lv_coord_t(i*H+first),
                       lv_coord_t(right),lv_coord_t(i*H+last)};
        lv_obj_invalidate_area(strips[i],&rect);
    }
    lv_refr_now(nullptr);
}
