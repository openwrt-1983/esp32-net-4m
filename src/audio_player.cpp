/*
 * 音频播放模块 —— 实现（慢编译单元，独立隔离）
 *
 * 这里集中 include 了 arduino-audio-tools 的模板头文件。这些模板编译很慢，
 * 但只在本文件里展开一次；主程序 main.cpp 不再 include 它们，改网页/显示时
 * 不会重编本文件，从而大幅缩短日常编译时间。
 *
 * 逻辑全部来自原 main.cpp，逐行等价搬迁：ICYStream / AudioSourceURL /
 * MP3DecoderHelix / AudioPlayer、ASCII 过滤、元数据回调、输出初始化、
 * 换台、音量、解码驱动。第三方库源码未改动。
 *
 * 2026-11-30 改版：音频输出由 AnalogAudioStream（内置 DAC 25/26 + 分压 +
 * PAM8403）改为 I2SStream（MAX98357 数字功放），引脚按用户 Ka-Radio32
 * 电路图：WS/LRCK=GPIO25、BCLK=GPIO26、DATA/DIN=GPIO22。
 * 同日再改：I2S 三根线引脚可由网页 /audio 改并存 NVS，重启生效——方便排查
 * 「接线对不对、哪组能出声」，无需反复改代码重烧。用户实测预设 1（25/26/22）
 * 有声音后，默认已固定为预设 1（开机默认与预设 1 共用 I2S_PRESETS[0]）；
 * 网页六组按钮与手动输入全部保留，随时可再调试。
 * 2026-11-30 11:45 再改：新增原生 M3U8/HLS 支持。URL 以 .m3u8 结尾的台走
 * HLSStream → MTSDecoder(TS 解复用) → AACDecoderHelix → I2S；其余仍走原 MP3 链路。
 * 两条链路各自独立 AudioPlayer，按当前台 URL 自动切换，共用同一个 I2SStream。
 */
#include "audio_player.h"
#include "config.h"
#include "app_log.h"

#include "AudioTools.h"
#include "AudioTools/AudioCodecs/CodecMP3Helix.h"
#include "AudioTools/AudioCodecs/CodecMTS.h"
#include "AudioTools/AudioCodecs/CodecAACHelix.h"
#include "AudioTools/Disk/AudioSourceURL.h"
#include "AudioTools/Communication/AudioHttp.h"
#include "AudioTools/Communication/HLSStream.h"
#include "AudioTools/CoreAudio/AudioI2S/I2SStream.h"
#include <Preferences.h>
#include <string.h>  // strlcpy / strncpy（currentTitle 临界区拷贝）

using namespace audio_tools;

// ---------- I2S 引脚配置（网页切换，存 NVS "i2s"） ----------
// 6 组预设：默认 25/26/22；2~4 组三根线换序；5~6 组其它安全 GPIO。
const I2SPins RadioAudio::I2S_PRESETS[6] = {
    {25, 26, 22},  // 1 Ka-Radio32 默认
    {26, 25, 22},  // 2 WS/BCK 对调
    {22, 26, 25},  // 3 WS/DIN 对调
    {25, 22, 26},  // 4 BCK/DIN 对调
    {21, 19, 18},  // 5 另一组安全 GPIO
    {27, 26, 25},  // 6 另一组安全 GPIO
};
const int RadioAudio::I2S_PRESET_COUNT = 6;

// 默认引脚 = 预设 1。用户 2026-11-30 实测预设 1（25/26/22）有声音，
// 故把「开机默认」与「预设 1」统一为同一份数据，避免两处各写一遍日后不一致。
static I2SPins loadedPins = RadioAudio::I2S_PRESETS[0];

// 校验：只允许开发板实际引出、且未被占用的 GPIO（白名单，与网页/README 提示一致）。
// 排除 flash(6..11)、OLED(13/14)、编码器(16/17/5)、串口(1/3)、启动 strap(0/2)、
// 输入专用(34+)，以及板上未引出的 24/28..31。三根线还必须互不相同。
static bool isPinAllowed(uint8_t p) {
  switch (p) {
    case 4: case 12: case 15: case 18: case 19: case 20:
    case 21: case 22: case 23: case 25: case 26: case 27:
    case 32: case 33:
      return true;
    default:
      return false;
  }
}

bool RadioAudio::pinsValid(const I2SPins &pins) {
  return isPinAllowed(pins.ws) && isPinAllowed(pins.bck) && isPinAllowed(pins.din) &&
         pins.ws != pins.bck && pins.ws != pins.din && pins.bck != pins.din;
}

I2SPins RadioAudio::currentPins() {
  return loadedPins;
}

void RadioAudio::savePins(const I2SPins &pins) {
  Preferences prefs;
  prefs.begin("i2s", false);
  prefs.putUChar("ws", pins.ws);
  prefs.putUChar("bck", pins.bck);
  prefs.putUChar("din", pins.din);
  prefs.end();
  loadedPins = pins;
}

// 开机读回：没存过（或读到非法值）就用默认 = 预设 1（25/26/22，实测有声）。
static I2SPins loadPins() {
  I2SPins def = RadioAudio::I2S_PRESETS[0];
  Preferences prefs;
  if (!prefs.begin("i2s", true)) return def;
  I2SPins p;
  p.ws  = prefs.getUChar("ws", def.ws);
  p.bck = prefs.getUChar("bck", def.bck);
  p.din = prefs.getUChar("din", def.din);
  prefs.end();
  return RadioAudio::pinsValid(p) ? p : def;
}

// ---------- 音频对象（从 main.cpp 迁入） ----------
// R192：MP3 电台改用带后台预取任务的 ICYStreamBuffered。原先 ICYStream 在
// player.copy() 里同步读 socket，网络一抖动主循环就跟着卡；现在由后台任务
// 在 core 0（优先级 2）预取进环形缓冲，主循环只从缓冲取数。
static ICYStreamBuffered icyStream;  // 自动剥离 ICY 元数据 + 后台预取
static I2SStream i2s;          // MAX98357 I2S 数字功放（替代原内置 DAC）
static MP3DecoderHelix decoder;  // 软件 MP3 解码

// 可整体替换 URL 列表的音源（网页保存播放列表后不重启即可生效）。
// urlArray / max / pos 是基类的 protected 成员，子类内可直接改。
class SwappableURLSource : public AudioSourceURL {
 public:
  template <typename T, size_t N>
  SwappableURLSource(AbstractURLStream &urlStream, T (&urlArrayParam)[N],
                     const char *mime)
      : AudioSourceURL(urlStream, urlArrayParam, mime) {}

  void swapList(const char **newUrls, int count) {
    urlArray = newUrls;
    max = count;
    pos = -1;  // 下一次 setIndex(0) 从第 1 台开始
  }
};

static SwappableURLSource source(icyStream, STREAM_URLS, "audio/mpeg");
static AudioPlayer player(source, i2s, decoder);

// ---------- HLS / M3U8 链路（独立于 MP3，按需切换） ----------
// 链路：hlsSource → HLSStream(解析 m3u8 并逐段取 .ts) → MTSDecoder(TS 解复用出 AAC)
//       → AACDecoderHelix(AAC 软解) → i2s（与 MP3 链路共用同一个 I2S 输出）
// HLSStream 用普通 URLStream（WiFiClient），避开 HLSStreamESP32.h 里不存在的 include；
// 中国之声 m3u8 与 .ts 均为 http 明文，无需 TLS 证书。
static HLSStream hlsStream;
static AACDecoderHelix aacDecoder;
static MTSDecoder mtsDecoder(aacDecoder);
// HLS 音源同样包装整个电台列表（与 MP3 source 用同一份数组）。切到 m3u8 台时
// 用 swapList 同步列表，再调用 hlsPlayer.begin(idx) 走标准初始化（copier 才会建立）。
static SwappableURLSource hlsSource(hlsStream, STREAM_URLS, "audio/aac");
static AudioPlayer hlsPlayer(hlsSource, i2s, mtsDecoder);

// 当前生效的链路：true = HLS（m3u8），false = MP3
static bool usingHls = false;
static int hlsStationIndex = 0;  // 当前选中的 HLS 台在总列表中的索引

// 判断 URL 是不是 HLS（忽略大小写与查询串里的参数）
static bool isHlsUrl(const char *url) {
  if (url == nullptr) return false;
  String u(url);
  u.toLowerCase();
  int q = u.indexOf('?');
  if (q > 0) u = u.substring(0, q);
  return u.endsWith(".m3u8");
}

// ---------- 状态 ----------
// R192：ICY 元数据回调现在跑在预取任务里，currentTitle 由两个线程访问，
// 用临界区保护，避免读写交叉导致乱码或崩溃。
// 用定长 char 数组而不是 String：临界区内不做任何堆分配。
static char currentTitle[384] = "";
static portMUX_TYPE titleMux = portMUX_INITIALIZER_UNLOCKED;
static void (*metadataCb)() = nullptr;

// ---------- 工具：清洗曲名（保留 UTF-8 中文，OLED 已支持中文点阵） ----------
// 2026-11-30：原先这里只留 ASCII 字节，中文曲名被整段丢掉；现改为保留所有
// 可打印 UTF-8 字节（>=0x20 且非 DEL），只剔除控制字符，中文由 oled_cn 绘制。
static String asciiOnly(const char *src, int len) {
  String out;
  if (src == nullptr || len <= 0) return out;
  out.reserve(len);
  for (int i = 0; i < len; i++) {
    uint8_t c = (uint8_t)src[i];
    if (c == 0) break;
    if (c >= 32 && c != 127) out += (char)c;
  }
  return out;
}

// ---------- 元数据回调 ----------
static void onMetadata(MetaDataType type, const char *str, int len) {
  (void)type;
  String s = asciiOnly(str, len);
  if (s.length() == 0) return;
  bool changed = false;
  portENTER_CRITICAL(&titleMux);
  if (strncmp(currentTitle, s.c_str(), sizeof(currentTitle) - 1) != 0) {
    strlcpy(currentTitle, s.c_str(), sizeof(currentTitle));
    changed = true;
  }
  portEXIT_CRITICAL(&titleMux);
  // 回调里会再读 currentTitle（streamTitle），所以必须在锁外调用
  if (changed && metadataCb != nullptr) metadataCb();
}

// 当前列表里的 URL（优先用 stations 模块的整体列表，内部保存一份指针）
static const char **activeUrls = STREAM_URLS;
static int activeCount = (int)(sizeof(STREAM_URLS) / sizeof(STREAM_URLS[0]));

// 断流检测计时（任一链路连续无音频数据就换下一台；库内建 autonext 已关闭）。
// 20 秒是历史约定；HLS 首次加载较慢，用 25 秒避免误判。
static const uint32_t STALL_MS = 20000;
static const uint32_t STALL_MS_HLS = 25000;
static uint32_t lastDataMs = 0;

// R198：音频全任务化 —— 根治「编码器/按键没反应」。
// 根因：首台是中国之声 HLS，hlsPlayer.copy() 会同步拉 m3u8 + TS 分片；网络慢时
// 主循环被堵住几十秒，编码器轮询、按键、OLED 全部跟着停摆（用户实机反馈）。
// 方案：建流(player.begin) 与解码搬运(player.copy) 都放进同一个常驻后台任务，
// 主循环彻底不碰网络 I/O。两者在同一任务里串行，天然互斥，无并发竞态。
static volatile bool connecting = false;    // 供 UI 显示「正在连接」
static volatile bool playRequest = false;   // 主循环 -> 音频任务：换台请求
static volatile int  playRequestIdx = 0;
static volatile bool audioReady = false;    // 首次建流完成前不 copy

// 前向声明：audioTask 在 selectStation 定义之前调用它
static void selectStation(int idx);

// 常驻音频任务：处理换台请求 + 解码搬运 + 断流换台，全部串行执行
static void audioTask(void *arg) {
  for (;;) {
    if (playRequest) {
      int idx = playRequestIdx;
      playRequest = false;
      connecting = true;
      selectStation(idx);
      connecting = false;
      audioReady = true;
      continue;
    }
    if (!audioReady) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }

    size_t n = 0;
    if (usingHls) n = hlsPlayer.copy();
    else n = player.copy();
    if (n > 0) {
      lastDataMs = millis();
    } else {
      uint32_t base = lastDataMs == 0 ? millis() : lastDataMs;
      if (millis() - base > (usingHls ? STALL_MS_HLS : STALL_MS)) {
        AppLog::logf("[audio] 断流 %lu ms，自动换下一台", millis() - base);
        lastDataMs = millis();
        int idx = RadioAudio::currentIndex() + 1;
        if (idx >= activeCount) idx = 0;
        playRequestIdx = idx;
        playRequest = true;
      }
    }
    vTaskDelay(1);
  }
}

// 请求播放指定台：只置标志，立即返回；实际建流在 audioTask 里做
static void requestPlay(int idx) {
  if (activeCount <= 0) return;
  if (idx < 0) idx = 0;
  if (idx >= activeCount) idx = 0;
  playRequestIdx = idx;
  playRequest = true;
}

// 切换链路并选中总列表里的第 idx 台。整个工程的换台都走这里，保证两条链路互斥。
static void selectStation(int idx) {
  if (activeCount <= 0) return;
  if (idx < 0) idx = 0;
  if (idx >= activeCount) idx = 0;
  const char *url = activeUrls[idx];
  bool wantHls = isHlsUrl(url);

  // 停掉当前链路，避免两个 player 同时往 i2s 写
  if (usingHls) {
    hlsPlayer.stop();
  } else {
    player.stop();
  }

  if (wantHls) {
    // HLS：同步列表后用标准 begin(idx) 初始化（copier / decoder 都由库正确建立）
    hlsStationIndex = idx;
    hlsSource.swapList(activeUrls, activeCount);
    bool ok = hlsPlayer.begin(idx);
    usingHls = true;  // 无论成败都标记，让 loop 驱动 HLS player（断流由它自动换台）
    AppLog::logf("[audio] HLS 台 %d %s: %s", idx, ok ? "OK" : "FAIL", url);
  } else {
    // MP3：走原 AudioSourceURL 索引方式
    usingHls = false;
    bool ok = player.begin(idx);
    AppLog::logf("[audio] MP3 台 %d %s", idx, ok ? "OK" : "FAIL");
  }
  portENTER_CRITICAL(&titleMux);
  currentTitle[0] = '\0';
  portEXIT_CRITICAL(&titleMux);
  lastDataMs = millis();  // 换台重新计时，避免刚切到 HLS（首包慢）就误判断流
}

// ---------- 对外接口 ----------
void RadioAudio::begin() {
  AudioToolsLogger.begin(Serial, AudioToolsLogLevel::Warning);

  loadedPins = loadPins();

  // MAX98357：I2S 主机模式，标准 I2S 格式。
  // 引脚默认按 Ka-Radio32 电路图（25/26/22），可被网页 /audio 改并存 NVS。
  // MAX98357 是单声道 BTL，只取 I2S 的一个声道，channels=2 送立体声即可。
  auto cfg = i2s.defaultConfig(TX_MODE);
  cfg.pin_ws = loadedPins.ws;       // LRCK / WS
  cfg.pin_bck = loadedPins.bck;     // BCLK
  cfg.pin_data = loadedPins.din;    // DATA / DIN
  // R192：I2S DMA 缓冲从默认 6×512 帧（约 70 ms）加到 12×512 帧（约 140 ms）。
  // 单描述符 512 帧×2ch×2B=2048B，未超 IDF 4092B 上限；加个数不加长度。
  // 这样 OLED 刷新 / 网页请求短暂占用 CPU 时，DMA 仍有音频可播。
  // 内存紧张时回调到 6×512（原默认），给 HLS AAC 的 SBR 解码器腾内存。
  cfg.buffer_count = 6;
  cfg.sample_rate = 44100;
  cfg.bits_per_sample = 16;
  cfg.channels = 2;
  i2s.begin(cfg);
  AppLog::logf("[audio] I2S pins: WS=%d BCK=%d DIN=%d",
               loadedPins.ws, loadedPins.bck, loadedPins.din);

  player.setMetadataCallback(onMetadata);
  hlsPlayer.setMetadataCallback(onMetadata);

  // R192 抗卡顿缓冲（全部用片内 SRAM，符合禁用 PSRAM 约束）：
  //  - MP3：后台预取 4×2048 = 8 KB，吸收网络抖动；
  //  - HLS：分片缓冲 2048×2 = 4 KB；
  //  - 软件搬运缓冲：1024 → 2048 B，减少 copy() 次数。
  // 内存紧张时调小，给 HLS AAC 的 SBR 解码器（约 50KB）腾出连续内存。
  icyStream.setBufferSize(2048, 4);
  hlsStream.setBufferSize(2048, 2);
  player.setBufferSize(2048);
  hlsPlayer.setBufferSize(2048);
  AppLog::logf("[audio] 抗卡顿缓冲: MP3预取8KB HLS4KB I2S-DMA6");

  // 说明：这两个 setTimeout 实际只写 Arduino Stream 的 _timeout，库的
  // readBytes() 不走它；真实网络超时由库内部和下面的断流换台负责。
  // 保留原值不改，避免影响既有行为，但不要再把它当成 socket 超时。
  source.setTimeout(5000);
  hlsSource.setTimeout(8000);

  // 关掉库内建 autonext：它会绕过 selectStation 直接调内部 next()，
  // 在 HLS/MP3 混合列表里会导致链路标志与当前台不同步。改由 loop() 统一断流换台。
  player.setAutoNext(false);
  hlsPlayer.setAutoNext(false);

  // 注意：这里不调用 selectStation(0)！建流统一由 startPlayback()/playAsync()
  // 发请求，在 audioTask 里执行，setup() 永不被网络阻塞。
  lastDataMs = 0;  // 首次选台前不计时断流

  // R200：启动常驻音频任务，钉在 core 0（主循环 loopTask 在 core 1）。
  // 栈 30000 字节（本框架 usStackDepth 单位是字节）。
  // 根因：R198 用 xTaskCreate 让音频任务跟着主循环跑在 core 1 且优先级 2，
  // 高于 loop(1)；HLS 同步拉流/解码长期占用该核，把主循环饿死——
  // wifiManager.process()->handleClient()（网页服务）和编码器轮询都不执行，
  // 表现就是「局域网 IP 打不开设置页 + 编码器没反应」。
  // 修复：xTaskCreatePinnedToCore 钉到 core 0 + 优先级 1，与主循环物理隔离。
  // 即便音频在 core 0 同步阻塞，core 1 的网页/按键/屏幕照常实时。
  // 注意 WiFi 协议栈也在 core 0，但优先级远高于 1，音频抢不到它，安全。
  // R202：栈 30000→50000。HLS playlist 解析 + TS 分片解码递归较深，
  // 30000 在慢网/大分片时有溢出风险（溢出也会触发重启）。当前空闲 RAM ~250KB，
  // 加到 50000 安全。
  BaseType_t rc = xTaskCreatePinnedToCore(audioTask, "audio", 50000, nullptr,
                                          1, nullptr, 0);
  if (rc != pdPASS) {
    AppLog::logf("[audio] 音频任务创建失败(%d)，将无音频输出", (int)rc);
  }
}

void RadioAudio::playAsync(int idx) {
  requestPlay(idx);
}

bool RadioAudio::isBusy() {
  return connecting;
}

void RadioAudio::startPlayback() {
  requestPlay(0);
}

void RadioAudio::loop() {
  // R198：解码/建流/断流换台全部移入后台 audioTask，主循环不再碰音频 I/O。
  // 本函数保留只为兼容旧调用点，函数体故意留空 —— HLS 拉分片时主循环不再被堵，
  // 编码器轮询、按键、OLED 刷新、网页服务都能实时响应。
}

void RadioAudio::setVolume(int volumePct) {
  // MAX98357 自带增益（典型 12dB），软件音量封顶 60% 留余量防削波
  float v = ((float)volumePct / 100.0f) * MAX_VOLUME_FACTOR;
  player.setVolume(v);
  hlsPlayer.setVolume(v);  // 两条链路都设，切换后音量一致
}

void RadioAudio::next() {
  int idx = currentIndex() + 1;
  if (idx >= activeCount) idx = 0;
  requestPlay(idx);
}

void RadioAudio::previous() {
  int idx = currentIndex() - 1;
  if (idx < 0) idx = activeCount - 1;
  requestPlay(idx);
}

void RadioAudio::setStationList(const char **urls, int count, bool autoStart) {
  if (urls == nullptr || count <= 0) return;
  activeUrls = urls;
  activeCount = count;
  source.swapList(urls, count);
  portENTER_CRITICAL(&titleMux);
  currentTitle[0] = '\0';
  portEXIT_CRITICAL(&titleMux);
  // autoStart=false 用于开机：只换列表，不在这里建流。
  // 网页保存列表时是默认 true：异步建流，不堵处理网页请求的主循环。
  if (autoStart) requestPlay(0);
}

int RadioAudio::currentIndex() {
  return usingHls ? hlsStationIndex : source.index();
}

bool RadioAudio::isActive() {
  return usingHls ? hlsPlayer.isActive() : player.isActive();
}

String RadioAudio::streamTitle() {
  char tmp[sizeof(currentTitle)];
  portENTER_CRITICAL(&titleMux);
  strlcpy(tmp, currentTitle, sizeof(tmp));
  portEXIT_CRITICAL(&titleMux);
  return String(tmp);  // 堆分配放在锁外
}

void RadioAudio::setMetadataCallback(void (*cb)()) {
  metadataCb = cb;
}
