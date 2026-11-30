/*
 * 配网/控制网页门户 —— 实现
 *
 * 页面模板风格取自参考仓库 ats-mini-cn-net 的 PageCommon.h / PageStatus.h /
 * PageNetRadio.h：768px 内容列、表格布局、顶部「文字 | 文字」导航、手机窄屏
 * 自适应（box-sizing、overflow-wrap、输入框限宽）。按本工程删减后的页面：
 *
 *   /         状态（IP/MAC/固件版本/运行时间/信号/电台/曲名/音量/内存）
 *   /netradio 网络播放（12 分节表单，模仿 ATS-Mini 参考项目；落地列表/引脚/音量）
 *   /stations 电台列表（GET 显示编辑框 / POST 保存并立即生效）
 *   /audio    音频接线（6 组预设按钮 + 手动输入 I2S 三根线，存 NVS 后自动重启）
 *   /encoder  编码器引脚（预设组合 + 上拉/下拉 + 实时电平表，存 NVS 后自动重启）
 *   /config   设置（音量 + 内嵌编码器引脚测试面板，R200；音量改完立即生效并存记忆）
 *   /backup   配置导入 / 导出（刷机前导出纯文本 txt，电台一行一个；刷机后导入免配网）
 *   /log      运行日志（最近事件，按设备 IP 访问；?plain=1 纯文本 / ?clear=1 清空）
 *   /wifi     Wi-Fi 配置（沿用 WiFiManager 的中文页面，不自己实现）
 *
 * 联网探测路径回 204：手机连上热点不再自动弹浏览器（需手动打开地址）。
 */
#include "web_portal.h"
#include "web_portal_pages.h"

#include "stations.h"
#include "audio_player.h"
#include "encoder_pins.h"
#include "config_backup.h"
#include "config.h"
#include "app_log.h"

#include <Preferences.h>
#include <SPIFFS.h>
#include <WiFi.h>

// ---- 引用主程序的全局状态与动作（main.cpp 里定义，非 static，可跨文件链接） ----
extern int volumePct;
void applyVolume();

static WiFiManager *wmPtr = nullptr;
static Preferences prefs;

// ---------- 工具 ----------
static String escapeHtml(const String &in) {
  String out;
  out.reserve(in.length() + 16);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    switch (c) {
      case '&': out += F("&amp;"); break;
      case '<': out += F("&lt;"); break;
      case '>': out += F("&gt;"); break;
      case '"': out += F("&quot;"); break;
      case '\'': out += F("&#39;"); break;
      default: out += c; break;
    }
  }
  return out;
}

static String uptimeText() {
  unsigned long s = millis() / 1000;
  unsigned long d = s / 86400;
  unsigned long h = (s % 86400) / 3600;
  unsigned long m = (s % 3600) / 60;
  unsigned long sec = s % 60;
  String out;
  if (d > 0) {
    out += String(d) + F(" 天 ");
  }
  if (h < 10) out += '0';
  out += String(h) + ':';
  if (m < 10) out += '0';
  out += String(m) + ':';
  if (sec < 10) out += '0';
  out += String(sec);
  return out;
}

// 编译器 __DATE__ 是英文月份（如 "Nov 29 2026"），网页状态页转成中文日期
static String compileDateZh() {
  static const char *monEn[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  static const char *monZh[] = {"1月", "2月", "3月", "4月", "5月",  "6月",
                                "7月", "8月", "9月", "10月", "11月", "12月"};
  String s = F(__DATE__);
  int m = -1;
  for (int i = 0; i < 12; i++) {
    if (s.startsWith(monEn[i])) { m = i; break; }
  }
  int sp1 = s.indexOf(' ');
  int sp2 = s.indexOf(' ', sp1 + 1);
  String day = s.substring(sp1 + 1, sp2);
  String year = s.substring(sp2 + 1);
  day.trim();
  year.trim();
  String out = year + F("年");
  if (m >= 0) out += monZh[m];
  out += day + F("日 ") + F(__TIME__);
  return out;
}

static void sendHtml(const String &page) {
  wmPtr->server->send(200, "text/html; charset=utf-8", page);
}

// 页脚（堆内存占位符替换后追加）
static void appendFoot(String &page) {
  String foot = FPSTR(PAGE_FOOT);
  foot.replace(F("{{heap_used}}"), String((ESP.getHeapSize() - ESP.getFreeHeap()) / 1024));
  foot.replace(F("{{heap_free}}"), String(ESP.getFreeHeap() / 1024));
  page += foot;
}

// ---------- 页面：状态 ----------
static void handleStatus() {
  String page;
  page.reserve(4096);
  page += F(PAGE_HEAD);
  page += F("<h1>ESP32 网络收音机</h1>");
  page += navHtml("/");
  page += F("<table>");
  page += rowHtml(F("IP 地址"),
                  WiFi.status() == WL_CONNECTED
                      ? String(F("<a href='http://")) + WiFi.localIP().toString() + F("'>") +
                            WiFi.localIP().toString() + F("</a> (") + escapeHtml(WiFi.SSID()) + F(")")
                      : String(F("未连接")));
  page += rowHtml(F("MAC 地址"), WiFi.macAddress());
  page += rowHtml(F("固件版本"), String(F(FW_VERSION " (")) + compileDateZh() + F(")"));
  page += rowHtml(F("本次启动"), uptimeText());
  page += rowHtml(F("信号强度"),
                  WiFi.status() == WL_CONNECTED ? String(WiFi.RSSI()) + F(" dBm") : String(F("—")));
  int idx = RadioAudio::currentIndex();
  if (idx < 0) idx = 0;
  if (idx >= Stations::count()) idx = Stations::count() - 1;
  page += rowHtml(F("当前电台"), String(F("[")) + String(idx + 1) + F("/") +
                               String(Stations::count()) + F("] ") +
                               escapeHtml(Stations::name(idx)));
  String title = RadioAudio::streamTitle();
  page += rowHtml(F("曲名"), title.length() > 0 ? escapeHtml(title) : String(F("—")));
  page += rowHtml(F("音量"), String(volumePct) + F("%"));
  I2SPins pins = RadioAudio::currentPins();
  page += rowHtml(F("I2S 引脚"),
                  String(F("WS=")) + String((int)pins.ws) + F(" BCLK=") +
                  String((int)pins.bck) + F(" DIN=") + String((int)pins.din));
  page += rowHtml(F("播放状态"),
                  String(RadioAudio::isActive() ? F("播放中") : F("连接中")));
  page += rowHtml(F("空闲内存"), String(ESP.getFreeHeap() / 1024) + F(" KiB"));
  page += rowHtml(F("列表存储"),
                  Stations::builtin() ? String(F("内置列表")) : String(F("自定义列表")));
  page += rowHtml(F("配网热点"), String(F(AP_SSID)));
  page += F("</table>");
  appendFoot(page);
  sendHtml(page);
}

// ---------- 页面：电台列表 ----------
static void handleStationsGet() {
  String page;
  page += F(PAGE_HEAD);
  page += F("<h1>电台列表</h1>");
  page += navHtml("/stations");
  page += F("<small>"
            "每行一台电台，格式 <code>名称,URL</code>（英文逗号分隔）。"
            "以 <code>#</code> 开头的行是注释；<code>[分组名]</code> 行会被忽略（列表平铺）。"
            "URL 支持 mp3/aac 直播流直链，也支持 .m3u8（HLS，AAC-LC 的 TS 分片）。"
            "最多 200 台。保存后立即生效并断电重启不丢（存 SPIFFS）。"
            "</small>");
  page += F("<form action='/stations' method='POST'>");
  page += F("<textarea name='playlist' rows='16'>");
  page += escapeHtml(Stations::text());
  page += F("</textarea>");
  page += F("<small class='count' id='st-count'></small>");
  page += F("<div class='btn'><input type='submit' value='保存'></div>");
  page += F("</form>");
  page += F("<script>"
            "function stCount(){"
            "var t=document.querySelector('TEXTAREA[name=playlist]');"
            "var el=document.getElementById('st-count');"
            "if(!t||!el)return;"
            "var lines=t.value.split(/\\r?\\n/),n=0;"
            "for(var i=0;i<lines.length;i++){"
            "var s=lines[i].replace(/^\\s+|\\s+$/g,'');"
            "if(!s||s.charAt(0)==='#'||(s.charAt(0)==='['&&s.charAt(s.length-1)===']'))continue;"
            "if(s.indexOf(',')<=0)continue;n++;"
            "}"
            "el.textContent='当前 '+n+' 台 / 最多 200 台'+(n>200?'（已超限，不会保存）':'');"
            "el.style.color=n>200?'#C00000':'';}"
            "var t=document.querySelector('TEXTAREA[name=playlist]');"
            "if(t){t.addEventListener('input',stCount);stCount();}"
            "</script>");
  appendFoot(page);
  sendHtml(page);
}

static void handleStationsPost() {
  String body = wmPtr->server->arg("playlist");
  int cnt = Stations::saveFromText(body);
  String page;
  page += F(PAGE_HEAD);
  page += navHtml("/stations");
  if (cnt > 0) {
    RadioAudio::setStationList(Stations::urlArray(), Stations::count());
    page += F("<h1>已保存并生效</h1>");
    page += F("<p>电台列表已写入 <code>playlist.txt</code>，共 ");
    page += String(cnt) + F(" 台。正在播放第 1 台，回到");
    page += F("<a href='/'>状态页</a>可看播放情况。</p>");
  } else {
    page += F("<h1>没有保存</h1>");
    page += F("<p>提交内容里没有找到有效的电台行（格式：<code>名称,URL</code>，"
              "URL 以 http:// 或 https:// 开头）。原列表未改动。</p>");
  }
  page += F("<p class='center'><a href='/stations'>返回电台列表</a></p>");
  appendFoot(page);
  sendHtml(page);
}

// ---------- 页面：网络播放（模仿参考仓库 ats-mini-cn-net 的 /netradio 单页） ----------
// 版式/分节/前端 JS 见 web_portal_pages.h 的 PAGE_NETRADIO_FORM。
// 本固件落地的字段：playlist（Stations）、bclk/lrc/din（I2S 引脚）、volume（音量）；
// 其余在模板里已 disabled 并注明不支持，POST 侧也不读取，避免误保存。
static void handleNetRadioGet() {
  I2SPins cur = RadioAudio::currentPins();
  String page;
  page.reserve(12288);
  page += F(PAGE_HEAD);
  String form = FPSTR(PAGE_NETRADIO_FORM);
  form.replace(F("{{playlist}}"), escapeHtml(Stations::text()));
  form.replace(F("{{bclk}}"), String((int)cur.bck));
  form.replace(F("{{lrc}}"), String((int)cur.ws));
  form.replace(F("{{din}}"), String((int)cur.din));
  form.replace(F("{{volume}}"), String(volumePct));
  page += form;
  appendFoot(page);
  sendHtml(page);
}

static void handleNetRadioPost() {
  int stationCount = 0;
  bool listChanged = false;

  // 1) 播放列表：与 /stations 同一套 Stations 模块，保存后立即生效
  if (wmPtr->server->hasArg("playlist")) {
    String body = wmPtr->server->arg("playlist");
    int cnt = Stations::saveFromText(body);
    if (cnt > 0) {
      stationCount = cnt;
      listChanged = true;
      RadioAudio::setStationList(Stations::urlArray(), Stations::count());
    }
  }

  // 2) I2S 引脚：与 /audio 同一套 RadioAudio::savePins；变了才重启
  I2SPins p;
  p.bck = (uint8_t)wmPtr->server->arg("bclk").toInt();
  p.ws  = (uint8_t)wmPtr->server->arg("lrc").toInt();
  p.din = (uint8_t)wmPtr->server->arg("din").toInt();
  I2SPins cur = RadioAudio::currentPins();
  bool pinsChanged = (p.bck != cur.bck || p.ws != cur.ws || p.din != cur.din);
  bool pinsValid = RadioAudio::pinsValid(p);
  if (pinsChanged && pinsValid) RadioAudio::savePins(p);

  // 3) 音量：与 /config 同一个全局变量，立即生效并记忆
  int v = wmPtr->server->arg("volume").toInt();
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  volumePct = v;
  WebPortal::saveVolume(v);
  applyVolume();

  String page;
  page.reserve(4096);
  page += F(PAGE_HEAD);
  page += navHtml("/netradio");
  page += F("<h1>网络播放设置已处理</h1>");
  page += F("<table>");
  page += rowHtml(F("播放列表"), listChanged
                  ? String(F("已保存 ")) + String(stationCount) + F(" 台并生效")
                  : String(F("未改动（没有有效电台行）")));
  page += rowHtml(F("音量"), String(F("已设为 ")) + String(v) + F("%"));
  if (pinsChanged) {
    page += rowHtml(F("I2S 引脚"), pinsValid
                    ? String(F("已保存，正在重启生效"))
                    : String(F("不合法，未保存（保持原样）")));
  } else {
    page += rowHtml(F("I2S 引脚"), F("未改动"));
  }
  page += rowHtml(F("其它分节"), F("收藏 / 蜻蜓FM / 播客 / 亮度 / 主题 / 循环 / 定时 / 网络共享：本固件暂不支持，已忽略"));
  page += F("</table>");
  page += F("<p class='center'><a href='/netradio'>返回网络播放</a> | <a href='/'>状态页</a></p>");
  appendFoot(page);
  sendHtml(page);

  AppLog::logf("[web] 网络播放保存：列表=%d 台 音量=%d%% 引脚变更=%d 合法=%d",
               stationCount, v, pinsChanged ? 1 : 0, pinsValid ? 1 : 0);

  if (pinsChanged && pinsValid) {
    WebPortal::markIntentionalRestart();  // R201：网页重启，跳过开机按键检测
    delay(300);
    ESP.restart();
  }
}

// 编码器测试面板（定义在下方 handleEncoderGet 附近），设置页也要内嵌一份
static void appendEncoderPanel(String &page, const EncPins &cur);

// ---------- 页面：设置（音量 + 编码器引脚测试） ----------
static void handleConfigGet() {
  EncPins cur = EncoderCfg::current();
  String page;
  page += F(PAGE_HEAD);
  page += F("<h1>设置</h1>");
  page += navHtml("/config");
  page += F("<form action='/config' method='POST'>");
  page += F("<table>");
  page += F("<tr><td class='k'>音量</td><td>"
            "<input type='number' name='volume' min='0' max='100' step='1' value='");
  page += String(volumePct);
  page += F("'> / 100");
  page += F("<small><br>网页与编码器旋钮是同一个音量；保存后立即生效并存记忆，"
            "断电重启不再丢。软件音量上限 60%（配合 10k+1k 分压防破音）。</small>"
            "</td></tr>");
  page += F("</table>");
  page += F("<div class='btn'><input type='submit' value='保存'></div>");
  page += F("</form>");
  // R200：把编码器测试面板直接内嵌到设置页，避免用户进「设置」找不到入口
  page += F("<hr><h2>编码器引脚测试</h2>"
            "<small>旋钮/按键没反应时，转旋钮、按按键看下面实时电平哪几行在跳；"
            "再点对应预设「试这组」保存并重启，或到 <a href='/encoder'>独立测试页</a> 手动指定。</small>");
  appendEncoderPanel(page, cur);
  appendFoot(page);
  sendHtml(page);
}

static void handleConfigPost() {
  int v = wmPtr->server->arg("volume").toInt();
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  volumePct = v;
  WebPortal::saveVolume(v);
  applyVolume();

  String page;
  page += F(PAGE_HEAD);
  page += navHtml("/config");
  page += F("<h1>设置已保存</h1>");
  page += F("<p>音量已设为 ");
  page += String(v);
  page += F("%，立即生效，并已存记忆。</p>");
  page += F("<p class='center'><a href='/config'>返回设置</a> | <a href='/'>状态页</a></p>");
  appendFoot(page);
  sendHtml(page);
}

// ---------- 页面：音频接线（I2S 三根线切换，排查无声） ----------
// 模仿参考项目 ats-mini-cn-net 的「三条线可在网页改、存配置后自动重启」思路：
// 6 个预设按钮覆盖默认 + 三根线换序 + 其它安全 GPIO，另给手动输入兜底。
// 点一下 -> 写 NVS -> 自动重启 -> audio_player 开机读回并初始化 I2S。
static void handleAudioGet() {
  I2SPins cur = RadioAudio::currentPins();
  String page;
  page.reserve(4096);
  page += F(PAGE_HEAD);
  page += F("<h1>音频接线（I2S 三根线）</h1>");
  page += navHtml("/audio");
  page += F("<small>当前生效：WS/LRCK=");
  page += String((int)cur.ws);
  page += F(" &nbsp; BCLK=");
  page += String((int)cur.bck);
  page += F(" &nbsp; DIN=");
  page += String((int)cur.din);
  page += F("<br>MAX98357 无声音时，逐个点下面按钮试——每点一次会保存并自动重启，"
            "用浏览器重新打开本页看是否出声。找到能出声的那组后固定用那组接线。");
  page += F("<br>接线只需三根信号线 + 共地 + 供电：OUT- 绝不接 GND。</small>");

  // 6 个预设按钮，每个一个 POST 表单
  page += F("<table><tr><th class='heading'>按钮</th><th class='heading'>WS/LRCK</th>"
            "<th class='heading'>BCLK</th><th class='heading'>DIN</th><th class='heading'>选择</th></tr>");
  for (int i = 0; i < RadioAudio::I2S_PRESET_COUNT; i++) {
    const I2SPins &p = RadioAudio::I2S_PRESETS[i];
    bool active = (p.ws == cur.ws && p.bck == cur.bck && p.din == cur.din);
    page += F("<tr><td>预设 ");
    page += String(i + 1);
    if (i == 0) page += F("（默认，实测有声）");
    page += active ? F("（当前）") : F("");
    page += F("</td><td>");
    page += String((int)p.ws);
    page += F("</td><td>");
    page += String((int)p.bck);
    page += F("</td><td>");
    page += String((int)p.din);
    page += F("</td><td><form action='/audio' method='POST' style='margin:0'>"
              "<input type='hidden' name='ws' value='");
    page += String((int)p.ws);
    page += F("'><input type='hidden' name='bck' value='");
    page += String((int)p.bck);
    page += F("'><input type='hidden' name='din' value='");
    page += String((int)p.din);
    page += F("'><input type='submit' value='");
    page += active ? F("重启应用") : F("试这组");
    page += F("'></form></td></tr>");
  }
  page += F("</table>");

  // 手动输入兜底
  page += F("<h3>手动指定引脚</h3>");
  page += F("<form action='/audio' method='POST'><table>");
  page += F("<tr><td class='k'>WS/LRCK</td><td><input type='number' name='ws' min='0' max='33' value='");
  page += String((int)cur.ws);
  page += F("'></td></tr>");
  page += F("<tr><td class='k'>BCLK</td><td><input type='number' name='bck' min='0' max='33' value='");
  page += String((int)cur.bck);
  page += F("'></td></tr>");
  page += F("<tr><td class='k'>DIN</td><td><input type='number' name='din' min='0' max='33' value='");
  page += String((int)cur.din);
  page += F("'></td></tr>");
  page += F("</table><small>可用 GPIO：4/12/15/18/19/20/21/22/23/25/26/27/32/33。"
            "已避开 flash(6–11)、OLED(13/14)、编码器(16/17/5)、串口(1/3)、输入脚(34+)、"
            "启动 strap(0/2)。三根线必须互不相同。</small>");
  page += F("<div class='btn'><input type='submit' value='保存并重启'></div></form>");
  appendFoot(page);
  sendHtml(page);
}

static void handleAudioPost() {
  I2SPins p;
  p.ws  = (uint8_t)wmPtr->server->arg("ws").toInt();
  p.bck = (uint8_t)wmPtr->server->arg("bck").toInt();
  p.din = (uint8_t)wmPtr->server->arg("din").toInt();

  String page;
  page += F(PAGE_HEAD);
  page += navHtml("/audio");
  if (!RadioAudio::pinsValid(p)) {
    page += F("<h1>引脚不合法</h1><p>三个脚号必须互不相同，且不能用 "
              "flash(6–11)、OLED(13/14)、编码器(16/17/5)、串口(1/3)、"
              "启动 strap(0/2)、输入脚(34+) 或 33 以上的脚。请返回重填。</p>");
    page += F("<p class='center'><a href='/audio'>返回音频接线</a></p>");
    appendFoot(page);
    sendHtml(page);
    return;
  }

  RadioAudio::savePins(p);
  page += F("<h1>正在保存并重启</h1><p>I2S 引脚已设为 WS=");
  page += String((int)p.ws);
  page += F(" &nbsp; BCLK=");
  page += String((int)p.bck);
  page += F(" &nbsp; DIN=");
  page += String((int)p.din);
  page += F("，接收机几秒后自动重启使引脚生效。重启后请重新打开本页，"
            "回到状态页看是否播放，并听喇叭是否出声。</p>");
  page += F("<p class='center'><a href='/audio'>返回音频接线</a> | <a href='/'>状态页</a></p>");
  appendFoot(page);
  sendHtml(page);

  // 给浏览器时间把响应发出去，再重启
  WebPortal::markIntentionalRestart();  // R201：网页重启，跳过开机按键检测
  delay(300);
  ESP.restart();
}

// ---------- 页面：编码器引脚测试（R199，排查"没反应"） ----------
// 参照 /audio 音频接线页：多组预设按钮 + 手动输入，点一下写 NVS 并自动重启。
// 另加「实时电平表」：JS 定时拉 /encoder/levels，转编码器/按键时看哪个 GPIO 在跳，
// 不用盲试就知道实际接线。上拉/下拉两种模式都可切换（公共端接 GND / 接 3V3）。
static void handleEncoderLevels() {
  String json = F("[");
  EncPins cur = EncoderCfg::current();
  for (int i = 0; i < EncoderCfg::GPIO_CANDIDATE_COUNT; i++) {
    uint8_t p = EncoderCfg::GPIO_CANDIDATES[i];
    if (i) json += F(",");
    json += F("{\"pin\":");
    json += String((int)p);
    json += F(",\"lv\":");
    json += digitalRead(p) ? F("1") : F("0");
    json += F(",\"role\":");
    if (p == cur.a) json += F("\"A\"");
    else if (p == cur.b) json += F("\"B\"");
    else if (p == cur.sw) json += F("\"SW\"");
    else json += F("\"\"");
    json += F("}");
  }
  json += F("]");
  wmPtr->server->send(200, "application/json; charset=utf-8", json);
}

// 编码器测试面板 HTML（设置页 /config 与独立页 /encoder 共用）
static void appendEncoderPanel(String &page, const EncPins &cur) {
  page += F("<small>当前生效：<b>A=");
  page += String((int)cur.a);
  page += F(" &nbsp; B=");
  page += String((int)cur.b);
  page += F(" &nbsp; SW=");
  page += String((int)cur.sw);
  page += F(" &nbsp; 模式=");
  page += EncoderCfg::modeName(cur.pullup);
  page += F("</b><br>编码器旋转/按键都没反应时，先看下面的<b>实时电平表</b>："
            "用手转旋钮或按下按键，哪个 GPIO 的数字在 0/1 之间跳，编码器实际就接在那几个脚。"
            "再选对应的一组点「试这组」，会保存并自动重启。找到能用的组合后固定下来。</small>");

  // 实时电平表（JS 每 300ms 刷新一次）
  page += F("<h3>实时电平（转动旋钮 / 按键时观察）</h3>");
  page += F("<table><tr><th class='heading'>GPIO</th><th class='heading'>当前电平</th>"
            "<th class='heading'>角色</th></tr><tbody id='lvbody'>");
  page += F("</tbody></table>");
  page += F("<small>电平一直 1（上拉）说明该脚没被接通；转动时变 0 说明接到了编码器。"
            "若全部脚都不跳，多半是接线/编码器本身问题（公共端要接 GND，模式选「上拉」）。</small>");

  // 预设组合按钮
  page += F("<h3>预设组合（点一下保存并重启）</h3>");
  page += F("<table><tr><th class='heading'>组</th><th class='heading'>A</th>"
            "<th class='heading'>B</th><th class='heading'>SW</th>"
            "<th class='heading'>模式</th><th class='heading'>选择</th></tr>");
  for (int i = 0; i < EncoderCfg::PRESET_COUNT; i++) {
    const EncPins &p = EncoderCfg::PRESETS[i];
    bool active = (p.a == cur.a && p.b == cur.b && p.sw == cur.sw && p.pullup == cur.pullup);
    page += F("<tr><td>");
    page += String(i + 1);
    if (i == 0) page += F("（默认）");
    page += active ? F("（当前）") : F("");
    page += F("</td><td>");
    page += String((int)p.a);
    page += F("</td><td>");
    page += String((int)p.b);
    page += F("</td><td>");
    page += String((int)p.sw);
    page += F("</td><td>");
    page += EncoderCfg::modeName(p.pullup);
    page += F("</td><td><form action='/encoder' method='POST' style='margin:0'>"
              "<input type='hidden' name='a' value='");
    page += String((int)p.a);
    page += F("'><input type='hidden' name='b' value='");
    page += String((int)p.b);
    page += F("'><input type='hidden' name='sw' value='");
    page += String((int)p.sw);
    page += F("'><input type='hidden' name='pu' value='");
    page += p.pullup ? F("1") : F("0");
    page += F("'><input type='submit' value='");
    page += active ? F("重启应用") : F("试这组");
    page += F("'></form></td></tr>");
  }
  page += F("</table>");

  // 手动输入
  page += F("<h3>手动指定引脚</h3>");
  page += F("<form action='/encoder' method='POST'><table>");
  page += F("<tr><td class='k'>A / CLK</td><td><input type='number' name='a' min='0' max='33' value='");
  page += String((int)cur.a);
  page += F("'></td></tr>");
  page += F("<tr><td class='k'>B / DT</td><td><input type='number' name='b' min='0' max='33' value='");
  page += String((int)cur.b);
  page += F("'></td></tr>");
  page += F("<tr><td class='k'>SW / 按键</td><td><input type='number' name='sw' min='0' max='33' value='");
  page += String((int)cur.sw);
  page += F("'></td></tr>");
  page += F("<tr><td class='k'>模式</td><td><select name='pu'>"
            "<option value='1'");
  page += cur.pullup ? F(" selected") : F("");
  page += F(">上拉（公共端接 GND，最常用）</option><option value='0'");
  page += cur.pullup ? F("") : F(" selected");
  page += F(">下拉（公共端接 3V3）</option></select></td></tr>");
  page += F("</table><small>可用 GPIO：4/5/12/16/17/18/19/21/23/27/32/33。"
            "已避开 flash(6–11)、OLED(13/14)、I2S(22/25/26)、串口(1/3)、启动 strap(0/2)。"
            "三脚必须互不相同；若网页把 I2S 改到了候选脚，电平表那几行会失真。</small>");
  page += F("<div class='btn'><input type='submit' value='保存并重启'></div></form>");

  // 电平表刷新脚本
  page += F("<script>"
            "function updLevels(){"
            "fetch('/encoder/levels').then(function(r){return r.json();}).then(function(a){"
            "var h='';for(var i=0;i<a.length;i++){"
            "var x=a[i];h+='<tr><td>'+x.pin+'</td><td>'+x.lv+'</td><td>'+(x.role||'—')+'</td></tr>';}"
            "document.getElementById('lvbody').innerHTML=h;"
            "}).catch(function(e){});}"
            "updLevels();setInterval(updLevels,300);"
            "</script>");
}

static void handleEncoderGet() {
  EncPins cur = EncoderCfg::current();
  String page;
  page.reserve(8192);
  page += F(PAGE_HEAD);
  page += F("<h1>编码器引脚测试</h1>");
  page += navHtml("/encoder");
  appendEncoderPanel(page, cur);
  appendFoot(page);
  sendHtml(page);
}

static void handleEncoderPost() {
  EncPins p;
  p.a = (uint8_t)wmPtr->server->arg("a").toInt();
  p.b = (uint8_t)wmPtr->server->arg("b").toInt();
  p.sw = (uint8_t)wmPtr->server->arg("sw").toInt();
  p.pullup = (wmPtr->server->arg("pu") != "0");

  String page;
  page += F(PAGE_HEAD);
  page += navHtml("/encoder");
  if (!EncoderCfg::pinsValid(p)) {
    page += F("<h1>引脚不合法</h1><p>三脚号必须互不相同，且只能用 "
              "4/5/12/16/17/18/19/21/23/27/32/33。请返回重填。</p>");
    page += F("<p class='center'><a href='/encoder'>返回编码器测试</a></p>");
    appendFoot(page);
    sendHtml(page);
    return;
  }

  EncoderCfg::savePins(p);
  page += F("<h1>正在保存并重启</h1><p>编码器引脚已设为 A=");
  page += String((int)p.a);
  page += F(" &nbsp; B=");
  page += String((int)p.b);
  page += F(" &nbsp; SW=");
  page += String((int)p.sw);
  page += F(" &nbsp; 模式=");
  page += EncoderCfg::modeName(p.pullup);
  page += F("，几秒后自动重启生效。重启后回到本页，转动旋钮看 E 值是否在变、"
            "按下看 S 是否从 1 变 0（上拉模式）。</p>");
  page += F("<p class='center'><a href='/encoder'>返回编码器测试</a> | <a href='/'>状态页</a></p>");
  appendFoot(page);
  sendHtml(page);
  AppLog::logf("[web] 编码器引脚改为 A=%d B=%d SW=%d mode=%d，重启",
               p.a, p.b, p.sw, p.pullup ? 1 : 0);
  WebPortal::markIntentionalRestart();  // R201：网页重启，跳过开机按键检测
  delay(300);
  ESP.restart();
}

// ---------- 页面：配置备份与恢复（刷机免配网） ----------
// 刷机前导出纯文本 txt 存电脑；刷机后连 AP 上传，恢复 WiFi / 音量 / 引脚 / 电台列表。
static void handleBackupGet() {
  String page;
  page.reserve(4096);
  page += F(PAGE_HEAD);
  page += F("<h1>配置备份与恢复</h1>");
  page += navHtml("/backup");
  page += F("<small>刷机前点下面的「下载配置文件」，把 txt 存到电脑（可直接用记事本打开、"
            "电台一行一个）；刷机后连上热点 " AP_SSID "，打开本页上传那个文件，"
            "设备会自动恢复 WiFi 并重启，不用再手动配网。"
            "<br><b>注意：配置文件里含 WiFi 密码，别发到公开场合。</b></small>");

  page += F("<h3>1. 导出配置</h3>");
  page += F("<p>当前网络：");
  String curSsid = WiFi.SSID();
  page += curSsid.length() > 0 ? escapeHtml(curSsid) : String(F("未读取到（设备还没连过 WiFi）"));
  page += F("</p>");
  page += F("<div class='btn'><a href='/backup/export'>下载配置文件（esp32-net-config.txt）</a></div>");

  page += F("<h3>2. 导入配置文件</h3>");
  page += F("<form action='/backup/import' method='POST' enctype='multipart/form-data'>");
  page += F("<p>选择文件：<input type='file' name='file' accept='.txt,.json,text/plain,application/json'></p>");
  page += F("<div class='btn'><input type='submit' value='导入并重启'></div></form>");

  page += F("<h3>或者粘贴配置文本</h3>");
  page += F("<form action='/backup/import' method='POST'>");
  page += F("<textarea name='text' rows='8' placeholder='把配置文件内容原样粘贴到这里（旧版 JSON 也支持）'></textarea>");
  page += F("<div class='btn'><input type='submit' value='导入并重启'></div></form>");
  appendFoot(page);
  sendHtml(page);
}

static void handleBackupExport() {
  String cfg = ConfigBackup::exportText();
  wmPtr->server->sendHeader("Content-Disposition",
                            "attachment; filename=\"esp32-net-config.txt\"");
  wmPtr->server->send(200, "text/plain; charset=utf-8", cfg);
}

// ESP32 的 WebServer 对 multipart 文件上传走流式回调，arg("file") 取不到
// 文件内容（Parsing.cpp 里文件字段只会触发 upload()），所以必须自己接。
static String uploadedConfig;
static bool uploadHappened = false;

static void handleBackupUpload() {
  HTTPUpload &up = wmPtr->server->upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadedConfig = "";
    uploadHappened = true;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadedConfig.length() + up.currentSize <= 120000) {
      uploadedConfig += String((const char *)up.buf, up.currentSize);
    }
  }
  // UPLOAD_FILE_END / ABORTED：内容已经攒在 uploadedConfig 里
}

static void handleBackupImport() {
  // 上传文件走流式回调；纯文本粘贴走普通表单参数 arg("text")
  String body = uploadHappened ? uploadedConfig : wmPtr->server->arg("text");
  uploadHappened = false;
  uploadedConfig = "";  // 及时释放，body 已是独立副本
  body.trim();

  String page;
  page += F(PAGE_HEAD);
  page += navHtml("/backup");
  if (body.length() == 0 || body.length() > 120000) {
    page += F("<h1>没有读到配置文件</h1><p>请选择一个 txt 配置文件（旧版 JSON 也行），"
              "或把内容粘贴到文本框。文件不能超过 120 KB（电台列表最多 200 台）。</p>");
    page += F("<p class='center'><a href='/backup'>返回配置备份</a></p>");
    appendFoot(page);
    sendHtml(page);
    return;
  }

  ConfigBackup::ImportResult res = ConfigBackup::importText(body);
  if (!res.ok) {
    page += F("<h1>导入失败</h1><p>");
    page += escapeHtml(res.message);
    page += F("</p><p class='center'><a href='/backup'>返回配置备份</a></p>");
    appendFoot(page);
    sendHtml(page);
    return;
  }

  page += F("<h1>配置已导入，正在重启</h1><p>");
  page += escapeHtml(res.message);
  page += F("</p><p>设备几秒后会自动重启并用原来的 WiFi 联网，"
            "之后用新的 IP 打开状态页即可；不用再重新配网。</p>");
  page += F("<p class='center'><a href='/'>状态页</a></p>");
  appendFoot(page);
  sendHtml(page);

  AppLog::logf("[web] 配置导入成功：wifi=%d vol=%d pins=%d stations=%d",
               res.wifiSet ? 1 : 0, res.volumeSet ? 1 : 0,
               res.pinsSet ? 1 : 0, res.stationCount);
  WebPortal::markIntentionalRestart();  // R201：网页重启，跳过开机按键检测
  delay(500);
  ESP.restart();
}

// ---------- 页面：运行日志（按设备 IP 访问） ----------
static void handleLog() {
  AppLog::logf("[web] 日志页被访问");

  // ?clear=1：清空缓冲后重定向回日志页
  if (wmPtr->server->hasArg("clear") && wmPtr->server->arg("clear") == "1") {
    AppLog::clear();
    AppLog::logf("[web] 日志已清空");
    wmPtr->server->sendHeader("Location", "/log", true);
    wmPtr->server->send(302, "text/plain", "");
    return;
  }

  String logs = AppLog::dump();
  // ?plain=1：纯文本，方便复制/日志采集
  if (wmPtr->server->hasArg("plain") && wmPtr->server->arg("plain") == "1") {
    wmPtr->server->send(200, "text/plain; charset=UTF-8", logs);
    return;
  }

  String page;
  page.reserve(logs.length() + 1200);
  page += F(PAGE_HEAD);
  page += navHtml("/log");
  page += F("<h1>运行日志</h1>");
  page += F("<small>只保留最近约 8 KB（断电即失）；点「刷新」看最新。"
            "地址 <b>http://");
  page += WiFi.localIP().toString();
  page += F("/log</b>，加 <b>?plain=1</b> 得纯文本。</small>");
  page += F("<div class='btn'><a href='/log'>刷新</a> | "
            "<a href='/log?plain=1'>纯文本</a> | "
            "<a href='/log?clear=1'>清空</a></div>");
  page += F("<pre style='white-space:pre-wrap;overflow-wrap:anywhere;background:#f4f4f4;"
            "padding:8px;font-size:12px;line-height:1.5'>");
  page += escapeHtml(logs);
  page += F("</pre>");
  appendFoot(page);
  sendHtml(page);
}

// ---------- WiFiManager 回调：注册路由 ----------
static void registerRoutes() {
  if (wmPtr == nullptr || wmPtr->server == nullptr) return;

  // 首页先注册，优先命中 WiFiManager 自己的根路由
  wmPtr->server->on("/", HTTP_GET, handleStatus);
  wmPtr->server->on("/netradio", HTTP_GET, handleNetRadioGet);
  wmPtr->server->on("/netradio", HTTP_POST, handleNetRadioPost);
  wmPtr->server->on("/stations", HTTP_GET, handleStationsGet);
  wmPtr->server->on("/stations", HTTP_POST, handleStationsPost);
  wmPtr->server->on("/audio", HTTP_GET, handleAudioGet);
  wmPtr->server->on("/audio", HTTP_POST, handleAudioPost);
  wmPtr->server->on("/encoder", HTTP_GET, handleEncoderGet);
  wmPtr->server->on("/encoder", HTTP_POST, handleEncoderPost);
  wmPtr->server->on("/encoder/levels", HTTP_GET, handleEncoderLevels);
  wmPtr->server->on("/config", HTTP_GET, handleConfigGet);
  wmPtr->server->on("/config", HTTP_POST, handleConfigPost);
  wmPtr->server->on("/backup", HTTP_GET, handleBackupGet);
  wmPtr->server->on("/backup/export", HTTP_GET, handleBackupExport);
  // 第 4 个参数是文件上传回调，不注册的话上传内容会被 WebServer 丢弃
  wmPtr->server->on("/backup/import", HTTP_POST, handleBackupImport, handleBackupUpload);
  wmPtr->server->on("/log", HTTP_GET, handleLog);

  // 手机/电脑联网探测路径回 204：系统判定"已联网"，不自动弹配网页
  static const char *probePaths[] = {
      "/generate_204", "/gen_204", "/connectivitycheck/generate_204",
      "/hotspot-detect.html", "/success.html", "/library/test/success.html",
      "/ncsi.txt", "/fwlink", "/redirect"};
  for (const char *path : probePaths) {
    wmPtr->server->on(path, HTTP_GET, []() {
      wmPtr->server->send(204, "text/plain", "");
    });
  }
}

void WebPortal::init(WiFiManager &wm) {
  wmPtr = &wm;
  prefs.begin("radio", false);
  // 关闭强制门户：不把任意域名 302 到配网页，用户手动打开地址进入
  wm.setCaptivePortalEnable(false);
  wm.setWebServerCallback(registerRoutes);
}

int WebPortal::loadVolume(int defaultValue) {
  return prefs.getInt("vol", defaultValue);
}

void WebPortal::saveVolume(int volumePctValue) {
  prefs.putInt("vol", volumePctValue);
}

void WebPortal::markIntentionalRestart() {
  // 网页触发重启时 init() 已 begin 过，但用独立实例更稳（不依赖调用顺序）
  Preferences p;
  p.begin("radio", false);
  p.putBool("skipPortal", true);
  p.end();
}

bool WebPortal::consumeIntentionalRestart() {
  // 开机 setup 早期调用（init() 之前），必须自己 begin/end
  Preferences p;
  if (!p.begin("radio", false)) return false;
  bool v = p.getBool("skipPortal", false);
  if (v) p.putBool("skipPortal", false);  // 一次性：读过即清
  p.end();
  return v;
}
