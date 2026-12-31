#pragma once
#include <Arduino.h>
//! eSPI用的是远程依赖所以必须在 platformio.ini中设置相关参数
//! 开发板硬件其他连接本地设置才能生效  例如背光引脚

#define LED_PIN 2   // 电源开LED引脚

#define LED_OFF LOW // 关闭LED灯所需要电平
#define LED_ON HIGH // 同上
#define LCD_BL_PIN 23 //LED背光

#define ENCODER_CLK 14
#define ENCODER_DT 12
#define ENCODER_SW 13




