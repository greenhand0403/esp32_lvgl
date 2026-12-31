//! se版本
#include <my_lvgl.h>    //! 含arduino  main.h 硬件管脚  tft配置
#include <my_ui_init.h> //! squerline ui的外面再套一层,主要是为了设置group

void setup()
{
  pinMode(LCD_BL_PIN, OUTPUT);
  digitalWrite(LCD_BL_PIN, HIGH);

  myLvglInit(); //! LVGL初始化(含显示硬件和物理按键)
  my_ui_run();  //! ui界面加载
}
void loop()
{
  lv_timer_handler(); /*lvgl刷新*/
}