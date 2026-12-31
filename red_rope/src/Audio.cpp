#include <Arduino.h>
#include <driver/dac_continuous.h>
#include "Audio.h"

extern const uint8_t pcm[] asm("_binary_assets_audio_bin_start");
static dac_continuous_handle_t dac;
static QueueHandle_t commands;

enum Sound { Full, Solo, Hit, Bad, Stop };
static void mix(void *) {
    unsigned music = art::audioEnd[0], effect = 0, end = 0;
    uint8_t samples[128];
    for (;;) {
        Sound cmd;
        while (xQueueReceive(commands, &cmd, 0)) {
            if (cmd == Full || cmd == Solo) {
                music = cmd == Solo ? 22050u*155/4 : 0; // 38.75 s
                effect = end = 0;
            } else {
                if (cmd == Stop) music = art::audioEnd[0];
                effect = art::audioEnd[cmd == Hit ? 0 : 1];
                end = art::audioEnd[cmd == Hit ? 1 : 2];
            }
        }
        for (auto &sample : samples) {
            int m = music < art::audioEnd[0] ? pcm[music++]-128 : 0;
            int s = effect < end ? pcm[effect++]-128 : 0;
            int value = 128 + (m + s)*cfg::volume/100;
            sample = constrain(value, 0, 255);
        }
        ESP_ERROR_CHECK(dac_continuous_write(dac, samples, sizeof(samples), nullptr, -1));
    }
}

void initSound() {
    static_assert(cfg::dacPin == 25 || cfg::dacPin == 26);
    static_assert(cfg::volume >= 0 && cfg::volume <= 100);
    dac_continuous_config_t config{};
    config.chan_mask = cfg::dacPin == 25 ? DAC_CHANNEL_MASK_CH0 : DAC_CHANNEL_MASK_CH1;
    config.desc_num = 4;
    config.buf_size = 256;
    config.freq_hz = 22050;
    config.clk_src = DAC_DIGI_CLK_SRC_APLL;
    config.chan_mode = DAC_CHANNEL_MODE_SIMUL;
    ESP_ERROR_CHECK(dac_continuous_new_channels(&config, &dac));
    ESP_ERROR_CHECK(dac_continuous_enable(dac));
    commands = xQueueCreate(4, sizeof(Sound));
    if (!commands || xTaskCreatePinnedToCore(mix, "dac", 4096, nullptr, 4, nullptr, 0) != pdPASS)
        abort();
}

void playMusic(bool practice) {
    Sound cmd = practice ? Solo : Full;
    xQueueSend(commands, &cmd, 0);
}

void playEffect(Grade grade, bool fatal) {
    Sound cmd = fatal ? Stop : grade == Miss ? Bad : Hit;
    xQueueSend(commands, &cmd, 0);
}
