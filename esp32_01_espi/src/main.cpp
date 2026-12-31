#include <Arduino.h>
#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI(); // 库会读取你项目里的 User_Setup.h

void setup()
{
  Serial.begin(115200);
  delay(100);

  // 如果你使用背光脚，可以在这里初始化
  pinMode(23, OUTPUT);
  digitalWrite(23, HIGH);

  tft.init();
  tft.setRotation(1); // 0-3, 根据你的屏幕方向调整
  tft.fillScreen(TFT_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("8 ESP32 + ST7789", 10, 10);
}

void loop()
{
  // 演示绘图
  tft.fillRect(10, 40, 100, 60, TFT_RED);
  delay(800);
  tft.fillRect(10, 40, 100, 60, TFT_BLUE);
  delay(800);
}
