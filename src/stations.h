/*
 * 电台列表模块 —— 对外接口
 *
 * 电台列表存放在 SPIFFS 的 /playlist.txt（开机加载）。
 * 文件不存在 / 为空 / 没有任何有效台时，回落到 config.h 的内置列表。
 *
 * 文件格式（与网页编辑框一致）：
 *   - 每行一台电台：名称,URL（英文逗号分隔）
 *   - 以 # 开头的行是注释，忽略
 *   - [分组名] 行忽略（列表平铺，不分组的概念只为了兼容参考格式）
 *   - URL 必须以 http:// 或 https:// 开头
 */
#ifndef STATIONS_H
#define STATIONS_H

#include <Arduino.h>

namespace Stations {

// 开机调用一次（需先 SPIFFS.begin(true)）。返回 true 表示已加载自定义列表。
bool load();

// 当前台数
int count();

// 第 idx 台的名称 / URL（越界时返回空串）
const char *name(int idx);
const char *url(int idx);

// URL 指针数组（与内部存储同步重建），供音频模块整体换列表
const char **urlArray();

// 当前列表文本：自定义列表原样返回（保留注释/空行）；内置列表则序列化为 "名称,URL" 行
String text();

// 当前是否用的是内置列表（true = SPIFFS 里还没有可用列表）
bool builtin();

// 解析并保存网页提交的文本：
//   合法台数 >= 1 -> 写入 SPIFFS 并重建内存，返回台数；
//   合法台数 == 0 -> 不保存不改动，返回 0。
int saveFromText(const String &text);

}  // namespace Stations

#endif  // STATIONS_H
