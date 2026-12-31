#pragma once

namespace cfg {
constexpr int clk = 14, dt = 12, sw = 13;
constexpr bool reverseDial = false;
constexpr int holdMs = 180;     // 仅用于首页和结算页的长按
constexpr int debounceMs = 12;
constexpr int offsetMs = 0;     // 正数让整张谱面的判定点延后
constexpr int dacPin = 25;
constexpr int volume = 100;      // 音乐与音效总音量，0..100
}
