/*
 * 编码器引脚配置模块 —— 实现（R199）
 * NVS namespace "enc"：a / b / sw / pu。开机读回，网页切换后重启生效。
 */
#include "encoder_pins.h"
#include <Preferences.h>

// 安全 GPIO 白名单：与 I2S 网页说明一致，避开 flash/OLED/I2S/串口/strap/输入专用脚。
const uint8_t EncoderCfg::GPIO_CANDIDATES[] = {
    4, 5, 12, 16, 17, 18, 19, 21, 23, 27, 32, 33};
const int EncoderCfg::GPIO_CANDIDATE_COUNT =
    (int)(sizeof(EncoderCfg::GPIO_CANDIDATES) / sizeof(EncoderCfg::GPIO_CANDIDATES[0]));

// 预设组合：1=默认(Ka-Radio32)；2=同脚但公共端接 3V3(下拉)；3~8=其它常见接法。
// 每个都避开 OLED(13/14) 与 I2S(22/25/26)，防止和音频/显示抢脚。
const EncPins EncoderCfg::PRESETS[] = {
    {16, 17, 5,  true},   // 1 默认：A=16 B=17 SW=5，公共端接 GND（上拉）
    {16, 17, 5,  false},  // 2 同脚，公共端接 3V3（下拉）
    {18, 19, 21, true},   // 3
    {18, 19, 21, false},  // 4
    {32, 33, 4,  true},   // 5
    {4,  16, 17, true},   // 6
    {21, 23, 27, false},  // 7
    {12, 27, 32, true},   // 8
};
const int EncoderCfg::PRESET_COUNT =
    (int)(sizeof(EncoderCfg::PRESETS) / sizeof(EncoderCfg::PRESETS[0]));

static bool gpioAllowed(uint8_t p) {
  for (int i = 0; i < EncoderCfg::GPIO_CANDIDATE_COUNT; i++) {
    if (EncoderCfg::GPIO_CANDIDATES[i] == p) return true;
  }
  return false;
}

bool EncoderCfg::pinsValid(const EncPins &pins) {
  return gpioAllowed(pins.a) && gpioAllowed(pins.b) && gpioAllowed(pins.sw) &&
         pins.a != pins.b && pins.a != pins.sw && pins.b != pins.sw;
}

const char *EncoderCfg::modeName(bool pullup) {
  return pullup ? "上拉(公共端接GND)" : "下拉(公共端接3V3)";
}

EncPins EncoderCfg::current() {
  EncPins def = EncoderCfg::PRESETS[0];
  Preferences prefs;
  if (!prefs.begin("enc", true)) return def;  // 只读打开失败 -> 默认
  EncPins p;
  p.a = prefs.getUChar("a", def.a);
  p.b = prefs.getUChar("b", def.b);
  p.sw = prefs.getUChar("sw", def.sw);
  p.pullup = prefs.getBool("pu", def.pullup);
  prefs.end();
  return EncoderCfg::pinsValid(p) ? p : def;
}

void EncoderCfg::savePins(const EncPins &pins) {
  Preferences prefs;
  prefs.begin("enc", false);
  prefs.putUChar("a", pins.a);
  prefs.putUChar("b", pins.b);
  prefs.putUChar("sw", pins.sw);
  prefs.putBool("pu", pins.pullup);
  prefs.end();
}
