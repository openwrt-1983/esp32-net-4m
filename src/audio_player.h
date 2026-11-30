/*
 * 音频播放模块 —— 对外接口
 *
 * 【为什么单独拆出来】
 * arduino-audio-tools 是纯头文件模板库（AudioTools.h / CodecMP3Helix.h /
 * AudioSourceURL.h / AudioHttp.h）。这些模板在编译期展开几万行，导致包含它们的
 * .cpp 编译要好几分钟。把音频部分单独放一个 .cpp 后：
 *   - 改网页 / 显示 / 按键等 main.cpp 逻辑：只重编 main.cpp（秒级）
 *   - 只有改音频参数时才重编这个慢模块
 * 第三方库源码一个字不改，只是把"包含模板头文件的编译单元"隔离出来。
 *
 * 本头文件不含任何 AudioTools 模板声明，主程序 include 它不会触发模板展开。
 */
#pragma once
#include <Arduino.h>

// I2S 三根线的引脚组合（网页 /audio 的预设与手动输入都用它）
struct I2SPins {
  uint8_t ws;   // LRCK / WS
  uint8_t bck;  // BCLK
  uint8_t din;  // DATA / DIN
};

namespace RadioAudio {

// 初始化 I2S / 播放器参数 / 元数据回调。在 WiFi 连上之后调用。
// 注意：只做本地初始化，不建立网络流——首台是 HLS，建流要同步拉 playlist
// 和 TS 分片，放 setup() 里一旦源慢就会卡死开机流程、屏幕停在 splash。
void begin();

// 请求播放指定台（异步）：R198 起建流 + 解码 + 断流换台全部在同一个 FreeRTOS
// 后台任务里串行执行，主循环彻底不碰网络 I/O，屏幕/编码器/按键始终流畅。
void playAsync(int idx);

// 是否正在后台建流（供 OLED 显示「正在连接」状态）
bool isBusy();

// 兼容旧调用：异步播放第 1 台
void startPlayback();

// R198 起为空函数（解码已移入后台任务），保留只为兼容旧调用点。
void loop();

// 音量百分比 0..100（内部会乘 MAX_VOLUME_FACTOR 并调用 player.setVolume）
void setVolume(int volumePct);

// 换台：下一台 / 上一台
void next();
void previous();

// 整体替换电台 URL 列表（网页保存列表后调用）。
// urls 指针数组由 stations 模块维护，本模块只借用，不复制。
// autoStart=true（默认）：换列表后立即播放第 1 台（网页场景，在 loop 里调用）；
// autoStart=false：只换列表不建流（开机场景，避免 setup 里同步阻塞）。
void setStationList(const char **urls, int count, bool autoStart = true);

// 当前电台索引（供 OLED / 网页显示用）
int currentIndex();

// 是否正在播放（供状态显示用）
bool isActive();

// 当前曲名（ASCII 过滤后的字符串；中文会被过滤，OLED 字库不支持）
String streamTitle();

// 曲名变化时的回调（主程序用它触发 OLED 立即重绘）；传 nullptr 取消
void setMetadataCallback(void (*cb)());

// ---- I2S 三根线引脚配置（网页 /audio 切换，存 NVS，重启生效） ----
// 6 组预设：第 1 组 Ka-Radio32 默认，2~4 组三根线换序，5~6 组其它安全 GPIO。
// 选脚避开 flash(6..11)、OLED(13/14)、编码器(16/17/5)、串口(1/3)、输入脚(34..39)。
extern const I2SPins I2S_PRESETS[6];
extern const int I2S_PRESET_COUNT;

// 当前生效的引脚：开机从 NVS 读，没存过用 config.h 默认值。
I2SPins currentPins();
void savePins(const I2SPins &pins);   // 写 NVS（网页点按钮/手动提交时调用）
bool pinsValid(const I2SPins &pins);  // 校验脚号合法且互不冲突

}  // namespace RadioAudio
