/*
 * 编码器引脚配置模块 —— 对外接口（R199）
 *
 * 背景：实机反馈编码器旋转/按键始终没反应，且用户「接线不确定」。R198 已把音频
 * 整体移入后台任务、排除主循环被 HLS 阻塞的可能，故剩下最可能是接线脚位或
 * 上拉/下拉方式与代码不符。参照 I2S 引脚切换的做法，把编码器三根线 + 上拉/下拉
 * 模式做成网页可切换、存 NVS、点一下自动重启，方便实机逐个组合试出来。
 *
 * 本模块不 include 任何音频模板头，编译快。
 */
#pragma once
#include <Arduino.h>

struct EncPins {
  uint8_t a;      // EC11 CLK / A 相
  uint8_t b;      // EC11 DT  / B 相
  uint8_t sw;     // EC11 按键
  bool pullup;    // true=INPUT_PULLUP(公共端接 GND)；false=INPUT_PULLDOWN(公共端接 3V3)
};

namespace EncoderCfg {

// 可用于编码器的安全 GPIO（避开 flash 6-11、OLED 13/14、I2S 22/25/26、
// 串口 1/3、启动 strap 0/2/15、输入专用 34+）。也用于网页实时电平诊断表。
extern const uint8_t GPIO_CANDIDATES[];
extern const int GPIO_CANDIDATE_COUNT;

// 预设组合：默认 + 同脚换上拉/下拉 + 其它常见接法，覆盖「公共端接 GND/3V3」两种。
extern const EncPins PRESETS[];
extern const int PRESET_COUNT;

EncPins current();                   // 开机读回（NVS "enc"），非法则用默认
void savePins(const EncPins &pins);  // 写 NVS
bool pinsValid(const EncPins &pins); // 候选脚白名单 + 三脚互不相同
const char *modeName(bool pullup);   // "上拉(公共端接GND)" / "下拉(公共端接3V3)"

}  // namespace EncoderCfg
