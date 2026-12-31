#include <Arduino.h>
#include "Audio.h"
#include "Display.h"

static QueueHandle_t frames;

// Only this task mutates the game. Slow SPI writes may drop frames, never input events.
static void controls(void *) {
    Input dial;
    Game game;
    TickType_t tick = xTaskGetTickCount();
    uint32_t next = 0;
    for (;;) {
        uint32_t now = millis();
        int ab = (digitalRead(cfg::clk) << 1) | digitalRead(cfg::dt);
        Mode previous = game.mode;
        int lastFeedback = game.feedbackAt;
        Key key = game.sample(dial, now, ab, !digitalRead(cfg::sw));
        if (previous != Playing && game.mode == Playing) playMusic(game.practice);
        if (game.grade != Waiting && game.feedbackAt != lastFeedback)
            playEffect(game.grade, game.fatal);
        if (int32_t(now-next) >= 0 || key || previous != game.mode) {
            xQueueOverwrite(frames, &game);
            next = now + (game.mode == Playing ? 16 : 50);
        }
        vTaskDelayUntil(&tick, pdMS_TO_TICKS(1));
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(cfg::clk, INPUT_PULLUP);
    pinMode(cfg::dt, INPUT_PULLUP);
    pinMode(cfg::sw, INPUT_PULLUP);
    initScreen();
    initSound();
    frames = xQueueCreate(1, sizeof(Game));
    if (!frames || xTaskCreatePinnedToCore(controls, "dial", 4096, nullptr, 5, nullptr, 0) != pdPASS)
        abort();
    Serial.printf("Red Rope v701 | free heap %lu | BL after DAC=%d\n", ESP.getFreeHeap(), digitalRead(TFT_BL));
}

void loop() {
    Game game;
    if (xQueueReceive(frames, &game, portMAX_DELAY)) showGame(game);
}
