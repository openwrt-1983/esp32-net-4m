/*
 * ===========================================================================
 * 实施规划（IMPLEMENTATION PLANNING）—— 打开本源码前必须先读完并记住
 * ===========================================================================
 *
 * 【强制阅读规则】任何 AI 每次阅读、分析、修改本工程任何源码或文档之前，
 * 必须先完整阅读仓库根目录的 IMPLEMENTATION_PLAN.md 以及本注释块，并把下面
 * 的「定制规矩」当作硬约束执行。修改完成后若状态变化，必须同步更新那份规划。
 * 禁止删除本规划、禁止挪到源码末尾、禁止用简写架空它。
 *
 * ---------------------------------------------------------------------------
 * 一、定制规矩（硬约束）
 *  1. 全部内容由 AI 生成或辅助完成；不得出现任何具体 AI 产品、服务商或模型名称。
 *  2. 不得声称从零编写；播放链路取自 arduino-audio-tools 官方 ICY 示例，
 *     依赖库与参考项目的来源、许可必须逐项写清。
 *  3. 仓库精简：只留能直接编译烧录的最小文件集；不留调研文档、脚本、临时分支。
 *  4. 仅 main 分支、单次根提交（无父提交），force push 覆盖旧历史。
 *  5. 接线图只要 PNG / JPG；不要 SVG；不要「矢量 / 无限放大」说法。
 *  6. 优先复用现成项目改造，不从零造轮子；放弃的方案也要如实记录。
 *  7. 任何改动完成后必须同步推送 github.com/openwrt-1983/esp32-net。
 *  8. PlatformIO + Arduino；依赖版本锁定；WiFiManager 锁定 2.0.17。
 *  9. 硬件固定：ESP32-WROOM-32（无 PSRAM）、SSD1306 0.96 寸 128×64、EC11、
 *     MAX98357（I2S 数字功放，2026-11-30 按 Ka-Radio32 电路图改，原 PAM8403 作废）；蓝板不接。
 * 10. 禁用 PSRAM：只用片内 SRAM，不启用 FLAC / AAC SBR；M3U8/HLS 仅启用 AAC-LC 基础解码。
 * 11. 音频保护：MAX98357 走 I2S 数字信号、无模拟分压；音量上限 0.60；
 *     单声道 BTL，喇叭接 OUT+/OUT-，OUT- 绝不接 GND。
 * 12. 阶段定位：当前是面包板测试版本，不是焊接成品；源码页与接线图都要说明。
 * 13. 供电方式：整机只从 ESP32 板子 USB Type-C 口取电，不画独立电源；OLED→3V3、功放→VIN、全板共地。
 * 14. 实物图素材：接线图用真实产品照片（OLED 0.96 寸；EC11 用户提供；功放改 MAX98357，旧 HW-012 图作废）。
 * 15. 全量固件交付（复制，不是输出）：编译产物在 .pio/build/esp32dev/ 生成，
 *     在该目录内用 esptool merge_bin 合成单个全量固件 firmware-full.bin（从 0x0 烧录）；
 *     /mnt/sdc1/xz/4m 只是把成品复制过去的交付目录，不是编译输出目录，
 *     不得在其中生成/组装固件、不放分散 bin，交付目录里只保留这一个全量固件。
 * 16. 增量编译优先：无大问题就复用缓存增量编译；异常或大改时才清缓存全量重编，自行判断。
 * 17. 依赖自包含：所有用到的第三方库源码随仓库放在 lib/，platformio.ini 不依赖注册表下载。
 * 18. 第三方库原样保留：不删示例、不改源码/注释、不删作者自带声明与致谢；
 *     AI 署名声明只覆盖本项目自行撰写的内容，说明文件如实写明来源与许可。
 *
 * ---------------------------------------------------------------------------
 * 二、已修改的东西（相对上游示例）
 *  内置 DAC GPIO25/26 -> I2S 数字功放 MAX98357（WS25/BCK26/DIN22）；写死 WiFi -> WiFiManager 配网；
 *  无按键 -> EC11 四状态查表 + 短按/长按；无显示 -> OLED UI（0.96 寸 128×64，8 行）；
 *  中文乱码 -> 12×12 中文点阵字库（GB2312 一级，UTF-8 直显）；断流卡死 -> 20 秒自动换台；
 *  播放偶发卡顿 -> ICY 后台预取缓冲 + I2S DMA 缓冲加倍 + OLED I2C 400 kHz（R192）；
 *  M3U8 不支持 -> HLSStream + TS 解复用 + AAC 软解，与 MP3 双链路按 URL 自动切换；
 *  无音量保护 -> 0.60 上限 + 分压；参数散落 -> 集中 config.h；
 *  .ino -> PlatformIO；无接线图 -> 两张 PNG；缺命名空间 -> using audio_tools；
 *  无指定电台 -> 中国之声/厦门音乐置顶 + AP 90 秒；WiFiManager 锁 2.0.17；
 *  删旧分支/脚本/调研文档 -> 单根 main 提交；删 SVG -> 只留 PNG；
 *  YoRadio 无 PSRAM 分支已按要求删除；
 *  新增 OLED UI（0.96 寸 128×64，8 行）；删独立电源改板子 C 口取电；
 *  关掉连 AP 自动弹浏览器（强制门户重定向 + 联网探测 204）；配网网页全中文。
 *
 * ---------------------------------------------------------------------------
 * 三、讨论过的话题
 *  硬件识别（32U/OLED/EC11/PAM8403/蓝板不用）；无解码芯片 -> 软件解码；
 *  找现成项目改造而非从零写；调研 yoradio 与 prilchen；
 *  中国之声 m3u8 -> 2026-11-30 已原生支持 HLS，内置列表第 1 台换回官方源；
 *  AP 90 秒无连接关闭再连；接线图只要 PNG + 追加实物照片图；
 *  仓库推倒重来、全新姿态、精简到最小；接线图改用真实产品照片；
 *  面包板测试版 + ESP32 Type-C 口取电，删独立电源。
 *
 * ---------------------------------------------------------------------------
 * 四、需要解决的问题（待办）
 *  1. 实机播放尚未实测：本地编译已成功，需在真板烧录后回传播放/配网现象。
 *  2. 公开直播流地址可能失效，需定期实测替换。
 *  3. 中国之声原生 HLS —— 2026-11-30 已支持（AAC-LC TS 分片），待实机验证。
 *  4. HTTPS 流不支持。
 *  5. 中文曲名不显示 —— 2026-11-30 已解决（GB2312 12×12 点阵 + UTF-8 直显）。
 *  6. 蓝色板型号未确认、未接入。
 *  7. VS1053 硬件解码升级已留说明但未实现。
 *  8. 软件解码 CPU 占用待实机评估。
 *
 * ---------------------------------------------------------------------------
 * 五、已经解决的问题
 *  软解替代硬件解码；分压防削波；音量上限；喇叭 BTL 规则；全板共地；
 *  WiFiManager 配网；AP 90 秒超时 + 主动重连；锁版本避开 API 不兼容；
 *  EC11 抗抖动三态交互；OLED 0x3C/0x3D 兼容；中文过滤；20 秒断流换台；
 *  using namespace 编译错误；参数集中；SVG 删除改 PNG；仓库精简为单根提交；
 *  屏幕 128×32→128×64 并重排 UI（0.96 寸屏）；音频改 I2S 驱动 MAX98357；删独立电源改板子 C 口取电；
 *  本地编译成功（huge_app 分区解决 1.37MB 固件超容）；音频库下架改本地库，并把全部 6 个依赖随仓库提供；
 *  生成 4MB 全量固件：构建目录内合成后复制到交付目录，该目录不是编译输出目录；
 *  配网 AP 不再自动弹浏览器，网页文案全部汉化（参考 ats-mini-cn-net 中文网页风格）。
 *
 * 完整版与变更记录见仓库根目录 IMPLEMENTATION_PLAN.md。
 * ===========================================================================
 *
 * ESP32 网络收音机
 * ---------------------------------------------------------------------------
 * 硬件：ESP32-WROOM-32 + SSD1306 OLED(0.96 寸 128×64) + EC11 编码器
 *       + MAX98357 I2S 数字功放 + 喇叭（接线依据 docs/ka-radio32-schematic.jpg）
 * 原理：ESP32 连 WiFi，用 libhelix 软件解码网络 MP3，
 *       经 I2S(WS25/BCK26/DIN22) 输出数字音频给 MAX98357 放大。
 *
 * 基于开源项目改造：
 *   - 网络流/播放器框架：pschatzmann/arduino-audio-tools
 *     (例子 examples-communication/http-client/player-url_icy-i2s)
 *   - 交互思路参考：prilchen/esp32_webradio_v3 (MIT)
 * ---------------------------------------------------------------------------
 */

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <WiFiManager.h>
#include <Adafruit_GFX.h>
#ifdef OLED_128x32
#include <Adafruit_SSD1306.h>
#else
#include <Adafruit_SH1106.h>
#endif

// 音频解码已拆到独立模块 audio_player.cpp（该模块 include 慢编译的模板头文件）。
// 本文件只 include 轻量接口 audio_player.h，改网页/显示时不会重编音频模块。
#include "audio_player.h"
// R199：编码器三根线 + 上拉/下拉模式改成网页可切换、存 NVS（排查"没反应"）
#include "encoder_pins.h"

// 电台列表（SPIFFS /playlist.txt，网页可编辑）与控制网页门户
#include "stations.h"
#include "web_portal.h"
#include "config.h"
#include "oled_cn.h"
#include "app_log.h"

#include <SPIFFS.h>

// ---------- 对象 ----------
#ifdef OLED_128x32
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);  // 0.91 寸 SSD1306：128×32
#else
Adafruit_SH1106 display(-1);  // 0.96 寸 SH1106 OLED：128×64（I2C，reset=-1）
#endif
WiFiManager wifiManager;

// ---------- 状态 ----------
volatile int encPos = 0;
volatile uint8_t encState = 0;
// R199：运行时编码器引脚（开机从 NVS 读回，网页 /encoder 可切换后重启）
static EncPins encPins = {PIN_ENC_A, PIN_ENC_B, PIN_ENC_SW, true};
int volumePct = DEFAULT_VOLUME;
unsigned long lastDrawMs = 0;
volatile bool needRedraw = true;  // R192：曲名回调来自网络预取后台任务

// ---- R195：OLED 网络播放菜单（模仿参考项目 ats-mini-cn-net 的 11 行来源桌面）----
// 本机是 128×64 单色 OLED，参考项目的 TFT 双栏放不下，改为「单栏 4 行窗口 + 滚动」。
// 11 行顺序与参考项目一致（NI 用户 2026-11-25 定：最近播放排第一）。
enum UiMode { UI_NETMENU = 0, UI_PLAYING, UI_STATIONS, UI_INFO };
static UiMode uiMode = UI_NETMENU;   // 开机先进网络播放菜单，一眼看到挪过来的界面
static int menuIdx = 0;              // 菜单光标 0..10
static int stationIdx = 0;           // 电台列表光标
static int infoFrom = 0;             // 从哪个菜单项进的说明页（返回用）

static const char *const NET_MENU_ITEMS[] = {
    "最近播放", "我的收藏", "电台搜索", "网络收音机", "蜻蜓FM",
    "播客",     "Samba",   "WebDAV",   "Subsonic",  "网络电视",
    "提示",
};
static const int NET_MENU_COUNT = (int)(sizeof(NET_MENU_ITEMS) / sizeof(NET_MENU_ITEMS[0]));
#define NET_RADIO_ROW 3   // 网络收音机：唯一有后端的真实功能（进电台列表选台播放）

// 曲名就绪回调：音频模块在元数据变化时通知界面重绘（UTF-8 中文已保留）
static void onTrackTitleChanged() {
  needRedraw = true;
  AppLog::logf("[title] %s", RadioAudio::streamTitle().c_str());
}

// EC11 四状态查表法，抗抖动比 if/else 稳。
// R197：实机反馈编码器完全无反应（旋转+按键都不动），改为**纯主循环轮询**，
// 弃用中断方案——中断与轮询并发写 encPos 会双重计数，且中断不触发时轮询
// 又执行不到。主循环 delay(1) 每毫秒一轮，EC11 抖动期约 5ms，轮询足够且
// 无并发问题。查表解码保持四状态抗抖动。
static const int8_t ENC_DIR_TABLE[16] = {
      0, -1,  1,  0,
      1,  0,  0, -1,
     -1,  0,  0,  1,
      0,  1, -1,  0
};

// 主循环里调用一次：读 A/B 做四状态解码，累加到 encPos（R199：用运行时引脚）
static void pollEncoder() {
  uint8_t a = digitalRead(encPins.a) ? 1 : 0;
  uint8_t b = digitalRead(encPins.b) ? 1 : 0;
  uint8_t cur = (uint8_t)((a << 1) | b);
  uint8_t idx = (uint8_t)((encState << 2) | cur);
  encPos += ENC_DIR_TABLE[idx & 0x0F];
  encState = cur;
}

// R199：按键是否按下。上拉模式公共端接 GND，按下=LOW；下拉模式公共端接 3V3，按下=HIGH。
static bool encButtonPressed() {
  int lv = digitalRead(encPins.sw);
  return encPins.pullup ? (lv == LOW) : (lv == HIGH);
}

void applyVolume() {
  RadioAudio::setVolume(volumePct);
}

// 2026-11-30：OLED 已接入 GB2312 一级 12×12 中文点阵（oled_cn.cpp），
// UTF-8 中文台名/曲名可正常显示；ASCII 仍走 Adafruit 5×7 字库。
void showSplash(const char *l1, const char *l2) {
  // 128×64：两行中文放中部 y=20 / y=36；128×32：y=4 / y=18
#ifdef OLED_128x32
  int y1 = 4, y2 = 18;
#else
  int y1 = 20, y2 = 36;
#endif
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  OledCn::drawText(display, 0, y1, String(l1), OLED_WIDTH);
  OledCn::drawText(display, 0, y2, String(l2), OLED_WIDTH);
  display.display();
}

// ---- R195：网络播放菜单绘制（128×64，3 行窗口 + 滚动）----
// R196 审查修正：原 4 行窗口的第 4 行(y=52..63)与底部状态行重叠、下划线画到
// y=64 出界（屏幕仅 0..63）。改为 3 行(y=15/27/39)，底部 y=52..63 独占状态行。
static void drawNetMenu() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  OledCn::drawText(display, 0, 0, "网络播放", OLED_WIDTH);
  display.drawLine(0, 13, 127, 13, WHITE);

  // 128×64：3 行窗口(y=15/27/39) + 底部状态行 y=54；128×32：2 行窗口(y=12/24) + 状态 y=28
#ifdef OLED_128x32
  const int rows = 2, rowY0 = 12, statusY = 28;
#else
  const int rows = 3, rowY0 = 15, statusY = 54;
#endif
  int first = menuIdx - (rows - 1);
  if (first < 0) first = 0;
  if (first > NET_MENU_COUNT - rows) first = NET_MENU_COUNT - rows;
  for (int i = 0; i < rows; i++) {
    int item = first + i;
    int y = rowY0 + i * 12;
    if (item == menuIdx) {
      display.setCursor(2, y + 4);
      display.print(">");
      OledCn::drawText(display, 14, y, NET_MENU_ITEMS[item], OLED_WIDTH - 16);
      display.drawLine(14, y + 12, 14 + OledCn::textWidth(NET_MENU_ITEMS[item]), y + 12, WHITE);
    } else {
      OledCn::drawText(display, 14, y, NET_MENU_ITEMS[item], OLED_WIDTH - 16);
    }
  }
  display.setCursor(2, statusY);
  display.print(menuIdx + 1); display.print("/"); display.print(NET_MENU_COUNT);
  // R197 诊断：右侧显示编码器原始计数(E)与按键电平(S)。
  // 转编码器 E 应变化、按下 S 应从 1 变 0；都不变=接线/硬件问题，
  // E 变但光标不动=软件分派问题。排查完可去掉这两行恢复原提示。
  display.setCursor(58, statusY);
  display.print("E"); display.print(encPos);
  display.print(" S"); display.print(digitalRead(encPins.sw) ? 1 : 0);
  display.display();
}

// 电台列表：网络收音机进入，旋转选台、短按播放、长按返回
static void drawStationList() {
  int n = Stations::count();
  if (stationIdx >= n) stationIdx = n - 1;
  if (stationIdx < 0) stationIdx = 0;
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  OledCn::drawText(display, 0, 0, "网络收音机", OLED_WIDTH);
  display.setCursor(92, 5);
  display.print(stationIdx + 1); display.print("/"); display.print(n);
  display.drawLine(0, 13, 127, 13, WHITE);
#ifdef OLED_128x32
  const int rows = 2, rowY0 = 12, hintY = 28;
#else
  const int rows = 3, rowY0 = 15, hintY = 52;
#endif
  int first = stationIdx - (rows - 1);
  if (first < 0) first = 0;
  // R196：台数少于 3 时 n-3 为负，会把 first 算成负数导致列表错位/空行。
  if (n > rows && first > n - rows) first = n - rows;
  for (int i = 0; i < rows && first + i < n; i++) {
    int item = first + i;
    int y = rowY0 + i * 12;
    if (item == stationIdx) {
      display.setCursor(2, y + 4);
      display.print(">");
      String nm = Stations::name(item);
      OledCn::drawText(display, 14, y, nm, OLED_WIDTH - 16);
      display.drawLine(14, y + 12, 14 + OledCn::textWidth(nm), y + 12, WHITE);
    } else {
      OledCn::drawText(display, 14, y, Stations::name(item), OLED_WIDTH - 16);
    }
  }
  // R196：中文用中文字库绘制，不能用 display.print()
  OledCn::drawText(display, 2, hintY, String("按播放 长按返回"), 128);
  display.display();
}

// 说明页：不支持的来源 / 操作提示 / 当前播放状态
static void drawInfo() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  OledCn::drawText(display, 0, 0, NET_MENU_ITEMS[infoFrom], OLED_WIDTH);
  display.drawLine(0, 13, 127, 13, WHITE);
#ifdef OLED_128x32
  // 128×32：标题下只放两行 y=12 / y=24
  if (infoFrom == 10) {  // 提示：操作说明
    OledCn::drawText(display, 0, 12, "长按回播放/进菜单", OLED_WIDTH);
    OledCn::drawText(display, 0, 24, "播放:转=音量 按=下一台", OLED_WIDTH);
  } else if (infoFrom == 0) {  // 最近播放：显示当前台
    OledCn::drawText(display, 0, 12, "当前:", OLED_WIDTH);
    OledCn::drawText(display, 0, 24, Stations::name(RadioAudio::currentIndex()), OLED_WIDTH);
  } else {
    OledCn::drawText(display, 0, 12, "本固件暂不支持", OLED_WIDTH);
    OledCn::drawText(display, 0, 24, "仅网络收音机可用", OLED_WIDTH);
  }
#else
  if (infoFrom == 10) {  // 提示：操作说明
    OledCn::drawText(display, 0, 18, "长按回播放/进菜单", OLED_WIDTH);
    OledCn::drawText(display, 0, 32, "播放:转=音量 按=下一台", OLED_WIDTH);
    OledCn::drawText(display, 0, 46, "菜单:转=选 按=进入", OLED_WIDTH);
  } else if (infoFrom == 0) {  // 最近播放：显示当前台
    OledCn::drawText(display, 0, 18, "当前:", OLED_WIDTH);
    OledCn::drawText(display, 0, 32, Stations::name(RadioAudio::currentIndex()), OLED_WIDTH);
    OledCn::drawText(display, 0, 48, "按=回播放界面", OLED_WIDTH);
  } else {
    OledCn::drawText(display, 0, 20, "本固件暂不支持", OLED_WIDTH);
    OledCn::drawText(display, 0, 36, "仅网络收音机可用", OLED_WIDTH);
    OledCn::drawText(display, 0, 52, "按/长按返回", OLED_WIDTH);
  }
#endif
  display.display();
}

void drawUI() {
  int stationTotal = Stations::count();
  int idx = RadioAudio::currentIndex();
  if (idx < 0) idx = 0;
  if (idx >= stationTotal) idx = stationTotal - 1;

  // 0.96 寸屏 128×64，中文 12px 高，重排如下：
  //   y=0..11   台名（UTF-8 中文）+ RSSI
  //   y=13      分隔线
  //   y=16/28/40 曲名三行（每行最多 128px，中文 10 字 / ASCII 21 字符）
  //   y=53      分隔线
  //   y=56..63  音量条 + 播放状态
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);

  // 台名：UTF-8 中文，右侧给 RSSI 留 18px
  String name = Stations::name(idx);
  OledCn::drawText(display, 0, 0, name, OLED_WIDTH - 20);
  display.setCursor(108, 5);
  display.print(WiFi.RSSI());

  display.drawLine(0, 13, 127, 13, WHITE);

  // 曲名：按屏幕像素宽度切行，UTF-8 中文不再被 asciiOnly 丢掉
  // 128×64 切三行(y=16/28/40)；128×32 只切两行(y=12/24)
#ifdef OLED_128x32
  const int titleRows = 2, titleY0 = 12;
#else
  const int titleRows = 3, titleY0 = 16;
#endif
  String title = RadioAudio::streamTitle();
  int pos = 0;
  for (int row = 0; row < titleRows; row++) {
    int n = OledCn::bytesForWidth(title, pos, OLED_WIDTH);
    if (n <= 0) break;
    OledCn::drawText(display, 0, titleY0 + row * 12, title.substring(pos, pos + n), OLED_WIDTH);
    pos += n;
    if (pos >= title.length()) break;
  }

#ifdef OLED_128x32
  // 128×32：底部直接音量条 + 状态（y=26）
  OledCn::drawText(display, 0, 26, String("V"), 10);
  display.drawRect(10, 27, 84, 6, WHITE);
  display.fillRect(11, 28, (82 * volumePct) / 100, 4, WHITE);
  display.setCursor(98, 26);
  display.print(RadioAudio::isActive() ? "PLAY" : "CONN");
#else
  display.drawLine(0, 53, 127, 53, WHITE);

  // 音量条（右侧留给播放状态）
  OledCn::drawText(display, 0, 56, String("V"), 10);
  display.drawRect(10, 57, 84, 6, WHITE);
  display.fillRect(11, 58, (82 * volumePct) / 100, 4, WHITE);
  display.setCursor(98, 56);
  display.print(RadioAudio::isActive() ? "PLAY" : "CONN");
#endif

  display.display();
}

// ---------- setup ----------
void setup() {
  Serial.begin(115200);

  // R202：关闭 core 0 的 IDLE 任务看门狗。音频任务钉在 core 0（见 R200），
  // HLS 同步拉流/解码长期占用该核，IDLE0(优先级0) 拿不到 CPU 喂狗，
  // 默认 CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=1 + PANIC=1 会在 5 秒后
  // 触发重启——表现就是「每隔几秒就重启」。WiFi 任务优先级远高于音频，
  // 不受影响；core 1 的 loop（网页/编码器/屏幕）完全独立照常运行。
  // 这是 Arduino 官方 API，AsyncWebServer 等库也用同样方式规避误重启。
  disableCore0WDT();

  // SPIFFS：存自定义电台列表 /playlist.txt（不存在则首次开机时格式化创建）
  SPIFFS.begin(true);
  bool customList = Stations::load();
  AppLog::logf("[boot] 固件 %s，电台列表 %s（%d 台）", FW_VERSION,
               customList ? "自定义" : "内置", Stations::count());

  // 读回上次记忆的音量（网页设置页保存过就有；否则用默认值）
  volumePct = WebPortal::loadVolume(DEFAULT_VOLUME);

  // R199：开机从 NVS 读回编码器引脚与模式（网页 /encoder 可切换后重启）。
  encPins = EncoderCfg::current();
  // 先把所有候选 GPIO 设为输入上拉，供 /encoder 实时电平表诊断：浮空脚读数乱跳，
  // 上拉后稳定为高，接了编码器/按键的脚才会被拉低，一眼看出实际接在哪几个脚。
  // 排除当前 I2S 三脚免得干扰音频输出（候选白名单已避开默认 I2S 22/25/26）。
  I2SPins ipins = RadioAudio::currentPins();
  for (int i = 0; i < EncoderCfg::GPIO_CANDIDATE_COUNT; i++) {
    uint8_t p = EncoderCfg::GPIO_CANDIDATES[i];
    if (p == ipins.ws || p == ipins.bck || p == ipins.din) continue;
    pinMode(p, INPUT_PULLUP);
  }
  // 再按配置模式设置编码器三脚（可能与上面重复设，后者覆盖）
  int encMode = encPins.pullup ? INPUT_PULLUP : INPUT_PULLDOWN;
  pinMode(encPins.a, encMode);
  pinMode(encPins.b, encMode);
  pinMode(encPins.sw, encMode);
  // 三按键模拟编码器：上拉，按下为低电平
  pinMode(PIN_BTN_CCW, INPUT_PULLUP);
  pinMode(PIN_BTN_CW, INPUT_PULLUP);
  pinMode(PIN_BTN_PRESS, INPUT_PULLUP);
  AppLog::logf("[enc] 引脚 A=%d B=%d SW=%d 模式=%s",
               encPins.a, encPins.b, encPins.sw, EncoderCfg::modeName(encPins.pullup));
  // R197：弃用中断，改主循环轮询 pollEncoder()（见 loop 开头）。
  // 原 attachInterrupt(16/17, onEncoderISR, CHANGE) 已移除。

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  // R192：SSD1306 支持 400 kHz。默认 100 kHz 刷一屏 128×64 要 ~80 ms，
  // 比 I2S DMA 的缓冲还长，是偶发卡顿的重要来源；400 kHz 降到 ~20 ms。
  Wire.setClock(400000);
#ifdef OLED_128x32
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    display.begin(SSD1306_SWITCHCAPVCC, 0x3D);  // 少数屏地址是 0x3D
#else
  if (!display.begin(SH1106_SWITCHCAPVCC, OLED_ADDR)) {
    display.begin(SH1106_SWITCHCAPVCC, 0x3D);  // 少数屏地址是 0x3D
#endif
  }
  showSplash("BOOTING", "ESP32 WEBRADIO");

  // 开机按住编码器按键 2 秒 -> 强制进配网页面（改 WiFi 时用）。
  // R201：网页保存配置后自动重启会打 skipPortal 标记——那种重启不是用户
  // 真按住按键，且新编码器 SW 脚电平可能恰好是"按下"，老逻辑会误判进 SETUP
  // MODE（用户点个网页按钮就跳配网页）。有标记则跳过按键检测；手动断电/
  // 按复位键开机无标记，仍保留"按住 2 秒进配网"。
  bool skipPortal = WebPortal::consumeIntentionalRestart();
  bool forcePortal = false;
  if (!skipPortal) {
    unsigned long holdStart = millis();
    while (encButtonPressed() && millis() - holdStart < 2000) {
      delay(10);
    }
    forcePortal = (millis() - holdStart >= 2000);
  }
  AppLog::logf("[boot] skipPortal=%d forcePortal=%d", skipPortal ? 1 : 0,
               forcePortal ? 1 : 0);

  // WiFiManager 内部流程：
  //   1) 先用已保存的凭据尝试连接；
  //   2) 连不上才开 AP 热点 esp32-net 等待手机配网；
  //   3) setConfigPortalTimeout(90) => AP 在无设备连接时 90 秒后自动关闭。
  // WiFiManager 关闭 AP 时会在需要时触发底层 WiFi.reconnect() 重连已保存网络；
  // 这里不依赖新版才有的回调 API，只用稳定版都支持的超时 + 状态判断。
  // 自动弹浏览器已关闭：配网页全中文，需手动打开 http://192.168.4.1。
  // （网页路由注册 / 状态页 / 电台列表页 / 设置页都在 WebPortal::init 里）
  WebPortal::init(wifiManager);
  wifiManager.setConfigPortalTimeout(AP_PORTAL_TIMEOUT_S);
  if (forcePortal) {
    showSplash("SETUP MODE", "AP: " AP_SSID);
    wifiManager.startConfigPortal(AP_SSID);
  } else {
    wifiManager.autoConnect(AP_SSID);
  }

  // AP 已关闭但还没连上：主动发起一次重连并给 8 秒完成握手，
  // 实现"90 秒关 AP -> 打开连接（用已保存 WiFi）"。
  if (WiFi.status() != WL_CONNECTED) {
    showSplash("RECONNECTING", "saved WiFi...");
    WiFi.reconnect();
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
      delay(100);
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    // 重连仍失败：显示提示并重启，重启后会再开 AP 等待配网
    showSplash("WIFI FAILED", "AP 90s TIMEOUT");
    delay(2000);
    ESP.restart();
  }

  String ip = WiFi.localIP().toString();
  showSplash("WIFI CONNECTED", ip.c_str());
  AppLog::logf("[wifi] 已连接，IP=%s RSSI=%d dBm", ip.c_str(), WiFi.RSSI());

  // 连上路由器后也开启配置网页：浏览器打开上面显示的 IP 即可进入
  // 状态首页，点「设置」进入配网（与 AP 配网是同一套页面）。
  // startWebPortal() 只启动 WebServer，不会开热点，不影响正常连网播放。
  wifiManager.startWebPortal();
  AppLog::logf("[web] 控制页 http://%s/  日志 http://%s/log", ip.c_str(), ip.c_str());

  RadioAudio::setMetadataCallback(onTrackTitleChanged);
  RadioAudio::begin();
  applyVolume();

  // SPIFFS 里有自定义电台列表 -> 替换内置列表。autoStart=false：只换列表
  // 不建流，首次选台统一放到 loop() 里做，避免 setup() 被网络阻塞。
  if (!Stations::builtin()) {
    RadioAudio::setStationList(Stations::urlArray(), Stations::count(), false);
  }

  // R195：首次选台异步化——建流丢到后台任务，立即返回。
  // 开机直接进网络播放菜单（uiMode 默认 UI_NETMENU），菜单里显示「连接中」，
  // 用户能立刻看到挪过来的界面，也不会再定格在 splash / CONNECTING。
  RadioAudio::startPlayback();
  needRedraw = true;
}

// ---------- 三按键模拟编码器（点/逆时针/顺时针）----------
// 复用 EC11 的旋转/短按分派逻辑，按键按下时触发一次对应动作。
static void applyRotateDelta(int delta) {
  if (delta == 0) return;
  if (uiMode == UI_NETMENU) {
    menuIdx += delta;
    while (menuIdx < 0) menuIdx += NET_MENU_COUNT;
    while (menuIdx >= NET_MENU_COUNT) menuIdx -= NET_MENU_COUNT;
  } else if (uiMode == UI_STATIONS) {
    int n = Stations::count();
    stationIdx += delta;
    if (stationIdx < 0) stationIdx = 0;
    if (stationIdx >= n) stationIdx = n - 1;
  } else if (uiMode == UI_PLAYING) {
    volumePct += delta * VOLUME_STEP;
    if (volumePct < 0) volumePct = 0;
    if (volumePct > 100) volumePct = 100;
    applyVolume();
    AppLog::logf("[btn] 音量 %d%%", volumePct);
  }
  needRedraw = true;
}

static void handleEncoderShortPress() {
  if (uiMode == UI_NETMENU) {
    infoFrom = menuIdx;
    if (menuIdx == NET_RADIO_ROW) {
      stationIdx = RadioAudio::currentIndex();
      uiMode = UI_STATIONS;
    } else {
      uiMode = UI_INFO;
    }
  } else if (uiMode == UI_STATIONS) {
    RadioAudio::playAsync(stationIdx);
    AppLog::logf("[btn] 播放 %s", Stations::name(stationIdx));
    uiMode = UI_PLAYING;
  } else if (uiMode == UI_INFO) {
    uiMode = infoFrom == NET_RADIO_ROW ? UI_STATIONS : UI_NETMENU;
  } else {  // UI_PLAYING
    RadioAudio::next();
    AppLog::logf("[btn] 下一台 -> %s", Stations::name(RadioAudio::currentIndex()));
  }
  needRedraw = true;
}

// ---------- loop ----------
void loop() {
  // R197：编码器改用纯轮询，放最前面——先采样 A/B，再处理音频/网页/按键。
  //      这样即使后面某处偶发阻塞，本轮编码器状态也已采到。
  pollEncoder();

  // 三按键模拟编码器：点/逆时针/顺时针（按下触发一次动作）
  static unsigned long lastBtnMs = 0;
  static bool cwLast = false, ccwLast = false, pressLast = false;
  unsigned long nowMs = millis();
  bool cwDown  = (digitalRead(PIN_BTN_CW)   == LOW);
  bool ccwDown = (digitalRead(PIN_BTN_CCW) == LOW);
  bool prsDown = (digitalRead(PIN_BTN_PRESS) == LOW);
  if (cwDown && !cwLast && nowMs - lastBtnMs >= BTN_DEBOUNCE_MS) {
    applyRotateDelta(1);   // 顺时针：菜单/列表下移、播放界面音量加
    lastBtnMs = nowMs;
  }
  if (ccwDown && !ccwLast && nowMs - lastBtnMs >= BTN_DEBOUNCE_MS) {
    applyRotateDelta(-1);  // 逆时针：菜单/列表上移、播放界面音量减
    lastBtnMs = nowMs;
  }
  if (prsDown && !pressLast && nowMs - lastBtnMs >= BTN_DEBOUNCE_MS) {
    handleEncoderShortPress();  // 点：短按 SW 行为
    lastBtnMs = nowMs;
  }
  cwLast = cwDown; ccwLast = ccwDown; pressLast = prsDown;

  // 0) R198：音频已整体移入后台 audioTask（建流+解码+断流换台），
  //    主循环只调这个空函数保留兼容。HLS 拉分片再慢也不会堵住编码器/按键/屏幕。
  RadioAudio::loop();

  // 1) 处理配置网页请求（连上路由器后通过局域网 IP 访问）
  //    webPortal 未启动时 process() 直接返回 false，无副作用。
  wifiManager.process();

  // 2) EC11 旋转：菜单/列表里移动光标，播放界面里调音量
  static int lastEnc = 0;
  int curEnc = encPos;
  applyRotateDelta(curEnc - lastEnc);
  lastEnc = curEnc;

  // 3) EC11 按键：短按 / 长按 1.2 秒，按当前界面分派（R199：兼容上拉/下拉两种接法）
  static bool btnLast = false;
  static unsigned long pressStart = 0;
  static bool longFired = false;
  bool btn = encButtonPressed();  // true=按下，已按上拉/下拉模式换算
  if (btn && !btnLast) {
    pressStart = millis();
    longFired = false;
  }
  if (btn && !longFired && millis() - pressStart > 1200) {
    longFired = true;
    // 长按：菜单/列表/说明 -> 回播放界面；播放界面 -> 回网络播放菜单
    if (uiMode == UI_PLAYING) {
      uiMode = UI_NETMENU;
      AppLog::logf("[enc] 长按 -> 网络播放菜单");
    } else {
      uiMode = UI_PLAYING;
      AppLog::logf("[enc] 长按 -> 播放界面");
    }
    needRedraw = true;
  }
  if (!btn && btnLast && !longFired) {
    handleEncoderShortPress();
  }
  btnLast = btn;

  // 4) 刷新屏幕：按当前界面分派绘制（不用每次都刷，省 CPU）
  if (needRedraw || millis() - lastDrawMs > 500) {
    switch (uiMode) {
      case UI_NETMENU:   drawNetMenu();     break;
      case UI_STATIONS:  drawStationList(); break;
      case UI_INFO:      drawInfo();        break;
      case UI_PLAYING:   drawUI();          break;
    }
    lastDrawMs = millis();
    needRedraw = false;
  }

  delay(1);
}
