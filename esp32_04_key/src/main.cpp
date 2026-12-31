//! se版本
#include <my_lvgl.h>    //! 含arduino  main.h 硬件管脚  tft配置
#include <my_ui_init.h> //! squerline ui的外面再套一层,主要是为了设置group

//* 自主设置亮度  0到1023之间的PWM频率值  必须关闭eSPI的管脚控制 ini文件里面设置 -1
int16_t lcd_brightness = 128;
void setup()
{
  // Serial.begin(115200); /* prepare for possible serial debug */
  analogWrite(LCD_BL_PIN, lcd_brightness);

  pinMode(LCD_BL_PIN, OUTPUT);
  digitalWrite(LCD_BL_PIN, HIGH);
  
  myLvglInit(); //! LVGL初始化(含显示硬件和物理按键)
  my_ui_run();  //! ui界面加载
}
void loop()
{
  lv_timer_handler(); /*lvgl刷新*/
  delay(5);
}