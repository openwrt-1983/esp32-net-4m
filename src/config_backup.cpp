/*
 * 配置导入 / 导出模块 —— 实现
 *
 * 手写了一个够用的最小 JSON 读写器，不引入 ArduinoJson 之类的新依赖
 * （第 17 条：依赖自包含，全部第三方库随仓库提供）。
 * 只支持本模块导出的结构：对象、字符串、整数；字符串转义完整处理，
 * 所以 WiFi 密码里的引号、反斜杠、换行都能正确往返。
 */
#include "config_backup.h"
#include "config.h"
#include "audio_player.h"
#include "stations.h"
#include "web_portal.h"

#include <WiFi.h>
#include <esp_wifi.h>
#include <cstring>
#include <ctype.h>

// main.cpp 里的当前音量（旋钮调整后不一定写 NVS，导出以「当前生效值」为准）
extern int volumePct;

// ---------- JSON 字符串转义 ----------
static String jsonEscape(const String &in) {
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++) {
    unsigned char c = (unsigned char)in[i];
    switch (c) {
      case '"':  out += F("\\\""); break;
      case '\\': out += F("\\\\"); break;
      case '\b': out += F("\\b"); break;
      case '\f': out += F("\\f"); break;
      case '\n': out += F("\\n"); break;
      case '\r': out += F("\\r"); break;
      case '\t': out += F("\\t"); break;
      default:
        if (c < 0x20) {
          static const char hex[] = "0123456789abcdef";
          out += F("\\u00");
          out += hex[(c >> 4) & 0x0F];
          out += hex[c & 0x0F];
        } else {
          out += (char)c;  // UTF-8 多字节原样输出
        }
    }
  }
  return out;
}

// ---------- 最小 JSON 读取器 ----------
// 找到 "key" 后面冒号后的值起点，找不到返回 -1
static int valuePos(const String &json, const char *key) {
  String needle = F("\"");
  needle += key;
  needle += F("\"");
  int p = json.indexOf(needle);
  if (p < 0) return -1;
  p += needle.length();
  while (p < (int)json.length() && isspace((unsigned char)json[p])) p++;
  if (p >= (int)json.length() || json[p] != ':') return -1;
  p++;
  while (p < (int)json.length() && isspace((unsigned char)json[p])) p++;
  return p;
}

static void appendUtf8(String &out, unsigned int cp) {
  if (cp < 0x80) {
    out += (char)cp;
  } else if (cp < 0x800) {
    out += (char)(0xC0 | (cp >> 6));
    out += (char)(0x80 | (cp & 0x3F));
  } else {
    out += (char)(0xE0 | (cp >> 12));
    out += (char)(0x80 | ((cp >> 6) & 0x3F));
    out += (char)(0x80 | (cp & 0x3F));
  }
}

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// pos 指向开头引号；成功返回 true 并把解析出的字符串写入 out
static bool readJsonString(const String &json, int &pos, String &out) {
  out = "";
  if (pos >= (int)json.length() || json[pos] != '"') return false;
  pos++;
  while (pos < (int)json.length()) {
    char c = json[pos++];
    if (c == '"') return true;
    if (c != '\\') {
      out += c;
      continue;
    }
    if (pos >= (int)json.length()) return false;
    char e = json[pos++];
    switch (e) {
      case '"':  out += '"';  break;
      case '\\': out += '\\'; break;
      case '/':  out += '/';  break;
      case 'b':  out += '\b'; break;
      case 'f':  out += '\f'; break;
      case 'n':  out += '\n'; break;
      case 'r':  out += '\r'; break;
      case 't':  out += '\t'; break;
      case 'u': {
        if (pos + 4 > (int)json.length()) return false;
        unsigned int cp = 0;
        for (int i = 0; i < 4; i++) {
          int h = hexVal(json[pos + i]);
          if (h < 0) return false;
          cp = (cp << 4) | (unsigned int)h;
        }
        pos += 4;
        appendUtf8(out, cp);
        break;
      }
      default: out += e; break;  // 未知转义：保留转义后的字符
    }
  }
  return false;  // 字符串没有闭合
}

static bool readJsonInt(const String &json, int &pos, int &out) {
  if (pos >= (int)json.length()) return false;
  bool neg = false;
  if (json[pos] == '-') { neg = true; pos++; }
  if (pos >= (int)json.length() || !isdigit((unsigned char)json[pos])) return false;
  long v = 0;
  while (pos < (int)json.length() && isdigit((unsigned char)json[pos])) {
    v = v * 10 + (json[pos] - '0');
    if (v > 100000000L) return false;  // 防止溢出
    pos++;
  }
  out = (int)(neg ? -v : v);
  return true;
}

static String jsonString(const String &json, const char *key) {
  int p = valuePos(json, key);
  String out;
  if (p < 0 || !readJsonString(json, p, out)) return String();
  return out;
}

static bool jsonInt(const String &json, const char *key, int &out) {
  int p = valuePos(json, key);
  if (p < 0) return false;
  return readJsonInt(json, p, out);
}

// 取出一个嵌套对象的内容（含大括号）；懂得跳过字符串里的 { / }
static String subObject(const String &json, const char *key) {
  int p = valuePos(json, key);
  if (p < 0 || json[p] != '{') return String();
  int depth = 0;
  bool inStr = false, esc = false;
  for (int i = p; i < (int)json.length(); i++) {
    char c = json[i];
    if (inStr) {
      if (esc) esc = false;
      else if (c == '\\') esc = true;
      else if (c == '"') inStr = false;
      continue;
    }
    if (c == '"') inStr = true;
    else if (c == '{') depth++;
    else if (c == '}') {
      depth--;
      if (depth == 0) return json.substring(p, i + 1);
    }
  }
  return String();
}

// ---------- WiFi 凭据（与 WiFiManager 2.0.17 存放位置一致） ----------
static void readWifiCreds(String &ssid, String &pass) {
  ssid = "";
  pass = "";
  wifi_config_t conf;
  memset(&conf, 0, sizeof(conf));
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK) return;

  char s[33];
  memcpy(s, conf.sta.ssid, 32);
  s[32] = 0;
  char p[65];
  memcpy(p, conf.sta.password, 64);
  p[64] = 0;
  ssid = s;
  pass = p;
}

static bool writeWifiCreds(const String &ssid, const String &pass) {
  if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 64) return false;
  // 完全照 WiFiManager::wifiConnectNew() 的做法写进 ESP32 的 WiFi NVS，
  // 下次开机 autoConnect() 的 WiFi.begin() 就能直接读回来，不再弹配网页。
  WiFi.persistent(true);
  WiFi.begin(ssid.c_str(), pass.c_str());
  WiFi.persistent(false);
  return true;
}

// ---------- 对外接口 ----------
// 纯文本配置导出（参考 ats-mini-cn-net 的备份 txt 风格）：
//   # 注释分区 + key=value；电台列表在最后一段，一行一个「名称,URL」裸行，
//   直接用记事本打开就能改。电台原文可能含逗号/空格，原样写出、不转义。
String ConfigBackup::exportText() {
  String ssid, pass;
  readWifiCreds(ssid, pass);
  I2SPins pins = RadioAudio::currentPins();

  String out;
  out.reserve(512 + Stations::text().length());
  out += F("# esp32-net 配置文件\n");
  out += F("# 固件 ");
  out += F(FW_VERSION);
  out += F(" · 导出时间 ");
  out += F(__DATE__ " " __TIME__);
  out += F("\n#\n");
  out += F("# 恢复：浏览器打开 http://<收音机IP>/backup ，选本文件后点「导入并重启」，\n");
  out += F("#       设备会自动恢复 WiFi / 音量 / I2S 引脚 / 电台列表并重启。\n");
  out += F("# 注意：文件里含 Wi-Fi 密码，请勿外传。\n\n");

  out += F("format=1\n");
  out += F("device=esp32-net\n\n");

  out += F("# ---- WiFi ----\n");
  out += F("wifi.ssid=");
  out += ssid;
  out += F("\nwifi.password=");
  out += pass;
  out += F("\n\n");

  out += F("# ---- 音量与 I2S 引脚（WS/BCLK/DIN）----\n");
  out += F("volume=");
  out += String(volumePct < 0 ? 0 : (volumePct > 100 ? 100 : volumePct));
  out += F("\ni2s.ws=");
  out += String((int)pins.ws);
  out += F("\ni2s.bck=");
  out += String((int)pins.bck);
  out += F("\ni2s.din=");
  out += String((int)pins.din);
  out += F("\n\n");

  // 电台列表放最后、一行一个裸行：和 /stations 页的播放列表格式完全一致，
  // 用户可以手工增删行、调整顺序；导入端按「逗号在等号之前」判定为电台行。
  out += F("# ---- 电台列表（每行一台，格式 名称,URL；# 注释与 [分组] 行原样保留）----\n");
  out += Stations::text();
  if (out.length() == 0 || out[out.length() - 1] != '\n') out += F("\n");
  return out;
}

// 解析纯文本配置（新格式）。电台行与 key=value 行的区分沿用 ats 的做法：
// key=value 的 '=' 一定在 ',' 之前，所以「没有 '='」或「',' 在 '=' 之前」的行
// 就是电台裸行——这样 URL 里含 '='（query string）也不会被误判。
ConfigBackup::ImportResult ConfigBackup::importText(const String &content) {
  String body = content;
  body.trim();

  // 兼容旧版：用户此前导出的 JSON 文件仍能导入
  if (body.startsWith("{")) return importJson(body);

  ImportResult r;
  // 注意：文件开头是 # 注释头，format=1 在注释之后，不能用 startsWith 判定
  if (body.indexOf("format=1") < 0) {
    r.message = F("不是本工程导出的配置文件（缺少 format=1），未做任何改动。");
    return r;
  }

  String ssid, pass, playlist;
  int vol = -1, ws = -1, bck = -1, din = -1;
  bool haveWifi = false, haveI2s = false;
  bool inPlaylist = false;  // 遇到「电台列表」分区标题后置位

  int start = 0;
  while (start < (int)body.length()) {
    int eol = body.indexOf('\n', start);
    String line = (eol < 0) ? body.substring(start) : body.substring(start, eol);
    start = (eol < 0) ? body.length() : eol + 1;
    line.trim();
    if (line.length() == 0) continue;
    if (line[0] == '#') {
      // 分区标题切换状态：进入电台列表段后，下面每行都是一个电台
      if (line.indexOf("电台列表") >= 0) inPlaylist = true;
      continue;
    }

    if (inPlaylist) {
      // 电台裸行（名称,URL 或 [分组] 行）：原样攒起来交给 Stations 校验。
      // 不再看 '='，这样台名里含 '=' 也不会被误判成设置项。
      if (playlist.length() + line.length() + 1 <= 512000) {
        playlist += line;
        playlist += '\n';
      }
      continue;
    }

    int equals = line.indexOf('=');
    int comma = line.indexOf(',');
    if (equals < 0 || (comma > 0 && comma < equals)) {
      // 兼容没有分区标题的手写文件：逗号在等号前的行也算电台行
      if (playlist.length() + line.length() + 1 <= 512000) {
        playlist += line;
        playlist += '\n';
      }
      continue;
    }

    String key = line.substring(0, equals);
    String value = line.substring(equals + 1);
    key.trim();
    value.trim();
    if (key == F("format") || key == F("device")) continue;
    else if (key == F("wifi.ssid")) { ssid = value; haveWifi = true; }
    else if (key == F("wifi.password")) pass = value;
    else if (key == F("volume")) {
      long v = value.toInt();
      if (v >= 0 && v <= 100) vol = (int)v;
    } else if (key == F("i2s.ws")) ws = value.toInt();
    else if (key == F("i2s.bck")) bck = value.toInt();
    else if (key == F("i2s.din")) din = value.toInt();
  }

  if (haveWifi && ssid.length() > 0) r.wifiSet = writeWifiCreds(ssid, pass);
  if (vol >= 0) {
    WebPortal::saveVolume(vol);
    r.volumeSet = true;
  }
  if (ws >= 0 && bck >= 0 && din >= 0) {
    I2SPins p;
    p.ws = (uint8_t)ws;
    p.bck = (uint8_t)bck;
    p.din = (uint8_t)din;
    if (RadioAudio::pinsValid(p)) {
      RadioAudio::savePins(p);
      r.pinsSet = true;
    }
  }
  if (playlist.length() > 0) r.stationCount = Stations::saveFromText(playlist);

  r.ok = r.wifiSet || r.volumeSet || r.pinsSet || r.stationCount > 0;
  if (!r.ok) {
    r.message = F("配置文件能识别，但里面没有可恢复的内容（WiFi / 音量 / 引脚 / 电台列表都无效），设备未改动。");
    return r;
  }

  String msg = F("导入完成。");
  if (r.wifiSet) msg += F(" WiFi 凭据已写入，重启后会自动连原网络，不用再配网。");
  if (r.volumeSet) msg += F(" 音量已恢复。");
  if (r.pinsSet) msg += F(" I2S 引脚已恢复。");
  if (r.stationCount > 0) {
    msg += F(" 电台列表已恢复 ");
    msg += String(r.stationCount);
    msg += F(" 台。");
  }
  r.message = msg;
  return r;
}

ConfigBackup::ImportResult ConfigBackup::importJson(const String &json) {
  ImportResult r;

  int format = 0;
  if (!jsonInt(json, "format", format) || format != 1) {
    r.message = F("不是本工程导出的配置文件（format 不是 1），未做任何改动。");
    return r;
  }

  String wifi = subObject(json, "wifi");
  if (wifi.length() > 0) {
    String ssid = jsonString(wifi, "ssid");
    String pass = jsonString(wifi, "password");
    if (ssid.length() > 0) {
      r.wifiSet = writeWifiCreds(ssid, pass);
    }
  }

  int vol = -1;
  if (jsonInt(json, "volume", vol) && vol >= 0 && vol <= 100) {
    WebPortal::saveVolume(vol);
    r.volumeSet = true;
  }

  String i2s = subObject(json, "i2s");
  if (i2s.length() > 0) {
    int ws = -1, bck = -1, din = -1;
    if (jsonInt(i2s, "ws", ws) && jsonInt(i2s, "bck", bck) &&
        jsonInt(i2s, "din", din)) {
      I2SPins p;
      p.ws = (uint8_t)ws;
      p.bck = (uint8_t)bck;
      p.din = (uint8_t)din;
      if (RadioAudio::pinsValid(p)) {
        RadioAudio::savePins(p);
        r.pinsSet = true;
      }
    }
  }

  String playlist = jsonString(json, "playlist");
  if (playlist.length() > 0) {
    r.stationCount = Stations::saveFromText(playlist);
  }

  r.ok = r.wifiSet || r.volumeSet || r.pinsSet || r.stationCount > 0;
  if (!r.ok) {
    r.message = F("配置文件能识别，但里面没有可恢复的内容（WiFi / 音量 / 引脚 / 电台列表都无效），设备未改动。");
    return r;
  }

  // 注意：UTF-8 的「、」占 3 字节，不能用 remove() 只删一个字节，
  // 所以直接逐句拼完整句子，不搞「先拼接再删尾」。
  String msg = F("导入完成。");
  if (r.wifiSet) msg += F(" WiFi 凭据已写入，重启后会自动连原网络，不用再配网。");
  if (r.volumeSet) msg += F(" 音量已恢复。");
  if (r.pinsSet) msg += F(" I2S 引脚已恢复。");
  if (r.stationCount > 0) {
    msg += F(" 电台列表已恢复 ");
    msg += String(r.stationCount);
    msg += F(" 台。");
  }
  r.message = msg;
  return r;
}
