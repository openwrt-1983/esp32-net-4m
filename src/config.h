/*
 * 【必读】打开本文件前，先读仓库根目录的 IMPLEMENTATION_PLAN.md，
 * 以及 src/main.cpp 顶部的「实施规划」摘要：那是本工程的最高优先级约束，
 * 任何改动都必须遵守，并在状态变化后同步更新规划文件。
 */
#pragma once

/*
 * ============================================================================
 * ESP32 网络收音机 —— 接线表（请按这个接，错了最容易没声音/烧板子）
 * ============================================================================
 *
 * 【1】ESP32-WROOM-32 开发板
 *     注意：你这块是 32（板载 PCB 天线版），天线已集成在模组上，无需外接 U.FL 天线。
 *     只支持 2.4GHz，不支持 5GHz。
 *
 * 【2】0.96 寸 OLED（SSD1306，128×64，I2C，4 针）—— 2026-11-30 改版
 *     OLED GND  -> ESP32 GND
 *     OLED VCC  -> ESP32 3V3
 *     OLED SCL  -> ESP32 GPIO14
 *     OLED SDA  -> ESP32 GPIO13
 *     （如果屏幕不亮，把 main.cpp 里的地址 0x3C 改成 0x3D）
 *
 * 【3】EC11 旋转编码器（带按键）—— 引脚与 Ka-Radio32 电路图一致，未变
 *     EC11 公共脚 A/B 的公共端 -> ESP32 GND
 *     EC11 CLK(A) -> ESP32 GPIO16
 *     EC11 DT (B) -> ESP32 GPIO17
 *     EC11 SW (按下) -> ESP32 GPIO5
 *     代码里三路都用了 INPUT_PULLUP，所以模块有没有上拉电阻都能用。
 *     操作：旋转 = 音量；短按 = 下一个台；长按 1.2 秒 = 上一个台；
 *           开机时按住 2 秒 = 强制进入配网页面。
 *
 * 【4】MAX98357 I2S 数字功放 —— 2026-11-30 按 Ka-Radio32 电路图改版
 *     原 PAM8403 模拟方案作废：不再用 ESP32 内置 DAC，也不再需要 10k+1k 分压。
 *     ESP32 直接输出 I2S 数字音频给 MAX98357，由它内部 DAC + D 类放大推喇叭。
 *       MAX98357 LRCK (LRC) -> ESP32 GPIO25
 *       MAX98357 BCLK (BCK) -> ESP32 GPIO26
 *       MAX98357 DIN  (DATA)-> ESP32 GPIO22
 *       MAX98357 GND        -> 与 ESP32 共地（必须！）
 *       MAX98357 VIN        -> ESP32 VIN（板子 5V）
 *       MAX98357 GAIN       -> 按模块默认（悬空＝12dB 典型）
 *       MAX98357 OUT+ / OUT- -> 一只 4Ω 3W 喇叭两端（单声道 BTL 输出）
 *     ⚠ OUT- 是 BTL 输出负端，绝对不要接 GND！只接一只喇叭。
 *     供电（面包板测试版）：整机只从 ESP32 板子的 USB Type-C 口取电，无需独立电源
 *       - ESP32 板子：USB-C 口接 5V 供电
 *       - OLED VCC  -> ESP32 3V3
 *       - MAX98357 VIN -> ESP32 VIN（板子 5V）
 *
 * 【5】蓝色那块也是显示屏，本工程暂不使用（不知道它的驱动芯片型号）。
 *
 * 接线依据：docs/ka-radio32-schematic.jpg（用户提供的 Ka-Radio32 电路图）。
 * ============================================================================
 * 音量：代码里最大只给到 60%，给 MAX98357 的增益留余量，避免削波破音。
 * ============================================================================
 */

// ---------- 引脚 ----------
// OLED（0.96 寸 128×64，按 Ka-Radio32 电路图 SDA=13 / SCL=14）
#define PIN_OLED_SDA      13
#define PIN_OLED_SCL      14
#define PIN_ENC_A         16
#define PIN_ENC_B         17
#define PIN_ENC_SW        5

// ---------- 三按键（模拟 EC11 编码器：点/逆时针/顺时针）----------
// 独立按键按下时分别触发一次对应动作，替代旋转编码器。
// 引脚选安全普通 GPIO（避开启动 strapping 脚 0/2/12/15 与 flash 6-11）：
// 逆时针=GPIO4、顺时针=GPIO18、点=GPIO19（与 OLED/I2S/编码器不冲突）。
#define PIN_BTN_CCW       4    // 逆时针：菜单/列表上移、播放界面音量减
#define PIN_BTN_CW        18   // 顺时针：菜单/列表下移、播放界面音量加
#define PIN_BTN_PRESS     19   // 点：短按 SW 行为（播放下一台 / 进入界面）
#define BTN_DEBOUNCE_MS   60   // 按键防抖最小间隔，防止按住时连续触发太快

// I2S 数字音频（MAX98357）硬件默认引脚，按 Ka-Radio32 电路图：
//   LRCK/WS = GPIO25，BCLK = GPIO26，DATA/DIN = GPIO22
// 用户 2026-11-30 实测这组（= 网页 /audio 的预设 1）有声音，已固定为默认。
// 实际「开机默认」直接引用 audio_player.cpp 的 I2S_PRESETS[0]（预设 1），
// 这三个宏仅作硬件接线文档锚点保留；开机若 NVS 存过网页改的引脚则以 NVS 为准，
// 改引脚不用重烧固件，见网页「音频接线」页（六组按钮 + 手动输入均保留）。
#define PIN_I2S_WS        25
#define PIN_I2S_BCK       26
#define PIN_I2S_DIN       22

// OLED 分辨率：默认 0.96 寸 128×64；编译加 -DOLED_128x32 则切 0.91 寸 128×32
#ifdef OLED_128x32
#define OLED_WIDTH        128
#define OLED_HEIGHT       32
#else
#define OLED_WIDTH        128
#define OLED_HEIGHT       64
#endif

// ---------- 电台列表 ----------
// 全部是实测可访问的 http MP3 流（不需要 HTTPS，ESP32 不吃 TLS 的亏）
// 换台时按顺序循环。想加台就按同样格式往后面加，名字不要超过 21 个 ASCII 字符。
//
// 2026-11-30 11:45 起支持原生 M3U8/HLS：URL 以 .m3u8 结尾的台走
// HLSStream(M3U8 解析) → MTSDecoder(TS 解复用) → AACDecoderHelix(AAC 软解) → I2S；
// 其余 .mp3 / 直流台仍走原来的 ICYStream + MP3DecoderHelix。两种自动识别，
// 网页 /stations 里直接填 m3u8 地址即可，不用改代码。
// 中国之声已换回用户提供的官方 HLS 源；原 MP3 直流等效地址留注释备查。
//     http://lhttp.qingting.fm/live/15318317/64k.mp3  （MP3 直流，等效备用）
static const char *STREAM_URLS[] = {
    "http://ngcdn001.cnr.cn/live/zgzs/index.m3u8",  // 中国之声（官方 HLS，AAC）
    "http://lhttp.qingting.fm/live/1739/64k.mp3",      // 厦门音乐广播
    "http://lhttp.qtfm.cn/live/274/64k.mp3",       // 上海动感101
    "http://lhttp.qtfm.cn/live/273/64k.mp3",       // Love Radio
    "http://lhttp.qtfm.cn/live/4915/64k.mp3",      // 清晨音乐
    "http://lhttp.qtfm.cn/live/1223/64k.mp3",      // 怀旧好声音
    "http://lhttp.qtfm.cn/live/4938/64k.mp3",      // 江苏经典
    "http://lhttp.qtfm.cn/live/1260/64k.mp3",      // 广东音乐
    "http://ice1.somafm.com/groovesalad-128-mp3",  // SomaFM Chill
    "http://ice1.somafm.com/secretagent-128-mp3",  // SomaFM Spy
    "http://stream.radioparadise.com/mp3-128",     // Radio Paradise
    "http://icecast.omroep.nl/radio4-bb-mp3",      // NPO Classical
};

// 与上面一一对应的显示名（OLED 用 ASCII 字体，中文会乱码，所以用拼音/英文）
static const char *STATION_NAMES[] = {
    "CNR News",
    "Xiamen Music",
    "Shanghai 101",
    "Love Radio",
    "Morning Music",
    "Oldies",
    "Jiangsu Classic",
    "Guangdong Music",
    "SomaFM Chill",
    "SomaFM Spy",
    "Radio Paradise",
    "NPO Classical",
};

static const int STATION_COUNT =
    sizeof(STREAM_URLS) / sizeof(STREAM_URLS[0]);

// ---------- 以后想升级音质 ----------
// 如果买一块 VS1053B 解码板（十几块），可以把解码工作交给硬件，
// ESP32 CPU 占用更低、音质更好，也不用 10k+1k 分压。
// 那时接线改为：VS1053 CS->GPIO5, DCS->GPIO16, DREQ->GPIO4,
//              MOSI->GPIO23, MISO->GPIO19, SCK->GPIO18，
//              编码器 SW 挪到 GPIO27 避免和 CS 冲突；
//              VS1053 线路输出 -> PAM8403 L/R IN。
// 开源参考：https://github.com/prilchen/esp32_webradio_v3 (MIT)
// 需要的话告诉我，我直接给你切一版 VS1053 的工程。

// ---------- 默认设置 ----------
#define DEFAULT_VOLUME      25     // 0..100
#define VOLUME_STEP         3      // 每格转动变化量
#define MAX_VOLUME_FACTOR   0.60f  // 给 MAX98357 增益留余量，别超过 0.6
#define OLED_ADDR           0x3C
#define STALL_TIMEOUT_MS    20000  // 20 秒没数据就自动换台

// 首次烧录/连不上网时开启配网 AP（esp32-net）。
// 90 秒内没有任何设备连接 => AP 自动关闭，WiFiManager 转用已保存的 WiFi 连接。
#define AP_PORTAL_TIMEOUT_S 90

// 配网热点名（SSID）。只在这里改一处，全工程生效。
#define AP_SSID             "esp32-net"

// 固件版本（网页状态页显示；编译日期由网页端自动拼 __DATE__/__TIME__）
#define FW_VERSION          "esp32-net-4m"
