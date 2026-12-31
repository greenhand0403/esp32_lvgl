//!se版本
#pragma once
#include <my_lvgl.h> //! 含arduino  main.h 硬件管脚  tft配置

void my_key_init(void);
int16_t my_key_get(void);//!编码器和按键统一定稿版本
uint8_t my_key_pressed(void);
