#pragma once
#include "main.h"
#include <TFT_eSPI.h>
#include <lvgl.h>
#include <my_key.h>//编码器和按键驱动


void myLvglInit();
extern TFT_eSPI tft;/*主动暴露__定义的tft屏幕 */
