/*
 * 电台列表模块 —— 实现
 *
 * 不 include 任何 AudioTools 模板头文件，编译很快；只有 audio_player.cpp
 * 才是慢编译单元。SPIFFS 文件 + 内存双份，网页保存后内存立即生效。
 */
#include "stations.h"
#include "config.h"

#include <SPIFFS.h>
#include <vector>

static const char *PLAYLIST_PATH = "/playlist.txt";
static const int MAX_STATIONS = 200;  // 200 台约 20KB 文本，SRAM/堆都够

static std::vector<String> names;
static std::vector<String> urls;
static std::vector<const char *> urlPtrs;  // 与 urls 同步的指针表
static String rawText;                     // 编辑框原文（自定义时含注释/空行）
static bool isBuiltin = false;

static void rebuildPtrs() {
  urlPtrs.clear();
  for (size_t i = 0; i < urls.size(); i++) {
    urlPtrs.push_back(urls[i].c_str());
  }
}

// 回落到内置列表（config.h 的 STATION_NAMES / STREAM_URLS）
static void useBuiltin() {
  names.clear();
  urls.clear();
  rawText = "";
  for (int i = 0; i < STATION_COUNT; i++) {
    names.push_back(STATION_NAMES[i]);
    urls.push_back(STREAM_URLS[i]);
    rawText += STATION_NAMES[i];
    rawText += ",";
    rawText += STREAM_URLS[i];
    rawText += "\n";
  }
  isBuiltin = true;
  rebuildPtrs();
}

// 解析文本：返回有效台数（0 = 全无效）。仅解析，不写内存。
static int parseText(const String &text, std::vector<String> &outNames,
                     std::vector<String> &outUrls) {
  int start = 0;
  int len = (int)text.length();
  while (start < len) {
    int nl = text.indexOf('\n', start);
    String line = (nl < 0) ? text.substring(start) : text.substring(start, nl);
    start = (nl < 0) ? len : nl + 1;
    line.trim();
    if (line.length() == 0 || line[0] == '#') continue;            // 空行/注释
    if (line[0] == '[' && line.endsWith("]")) continue;            // [分组] 行忽略
    int comma = line.indexOf(',');
    if (comma <= 0) continue;                                      // 没有名称或没有逗号
    String n = line.substring(0, comma);
    String u = line.substring(comma + 1);
    n.trim();
    u.trim();
    if (n.length() == 0 || u.length() == 0) continue;
    if (!u.startsWith("http://") && !u.startsWith("https://")) continue;  // 必须 http(s) 直链
    if ((int)outUrls.size() >= MAX_STATIONS) break;                // 超上限截断
    outNames.push_back(n);
    outUrls.push_back(u);
  }
  return (int)outUrls.size();
}

bool Stations::load() {
  useBuiltin();
  if (!SPIFFS.exists(PLAYLIST_PATH)) return false;
  File f = SPIFFS.open(PLAYLIST_PATH, "r");
  if (!f) return false;
  String t = f.readString();
  f.close();

  std::vector<String> n, u;
  if (parseText(t, n, u) <= 0) return false;  // 文件里没有有效台 -> 用内置
  names = n;
  urls = u;
  rawText = t;
  isBuiltin = false;
  rebuildPtrs();
  return true;
}

int Stations::count() { return (int)urls.size(); }

const char *Stations::name(int idx) {
  if (idx < 0 || idx >= (int)names.size()) return "";
  return names[idx].c_str();
}

const char *Stations::url(int idx) {
  if (idx < 0 || idx >= (int)urls.size()) return "";
  return urls[idx].c_str();
}

const char **Stations::urlArray() { return urlPtrs.data(); }

String Stations::text() { return rawText; }

bool Stations::builtin() { return isBuiltin; }

int Stations::saveFromText(const String &text) {
  std::vector<String> n, u;
  int cnt = parseText(text, n, u);
  if (cnt <= 0) return 0;  // 没有有效台：不保存，保持原状

  File f = SPIFFS.open(PLAYLIST_PATH, "w");
  if (!f) return 0;        // 写不进 SPIFFS：不保存
  f.print(text);
  f.close();

  names = n;
  urls = u;
  rawText = text;
  isBuiltin = false;
  rebuildPtrs();
  return cnt;
}
