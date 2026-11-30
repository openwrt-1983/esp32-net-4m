/*
 * 配置导入 / 导出模块 —— 对外接口
 *
 * 用途：刷机前把整机配置导出成一个纯文本 txt 文件存电脑；刷机后（还没配网时）
 * 连上配网热点 esp32-net，打开控制页把这个文件传上去，设备自动恢复
 * WiFi 凭据 / 音量 / I2S 引脚 / 电台列表并重启，不用再手动配网。
 *
 * 备份内容：
 *   - WiFi 的 SSID 与密码（ESP32 的 WiFi NVS 凭据）
 *   - 网页保存的音量（NVS namespace "radio"）
 *   - I2S 三根线的引脚（NVS namespace "i2s"）
 *   - 自定义电台列表（SPIFFS /playlist.txt 的原文）
 *
 * 文件格式（参考 ats-mini-cn-net 的「配置备份」txt，2026-11-30 按用户要求改）：
 *   # 注释分区 + key=value Setting；电台列表在最后一段，一行一个「名称,URL」
 *   裸行，方便直接用记事本打开编辑。导入端同时兼容旧版 JSON（format=1）。
 *
 * 注意：导出的 txt 含 WiFi 密码，属于敏感文件，别随手发到公开场合。
 * 本模块不 include 任何 AudioTools 模板头文件，编译开销小。
 */
#ifndef CONFIG_BACKUP_H
#define CONFIG_BACKUP_H

#include <Arduino.h>

namespace ConfigBackup {

// 导入结果，网页据此显示每项是否成功
struct ImportResult {
  bool ok;             // 配置文件是否识别成功、是否至少写入一项
  String message;      // 给网页看的中文说明
  bool wifiSet;        // WiFi 凭据是否写入
  bool volumeSet;      // 音量是否写入
  bool pinsSet;        // I2S 引脚是否写入
  int stationCount;    // 恢复的电台数（0 = 未恢复 / 文件里列表无效）

  ImportResult()
      : ok(false), message(""), wifiSet(false), volumeSet(false),
        pinsSet(false), stationCount(0) {}
};

// 生成当前配置的纯文本 txt（key=value + 电台一行一个），文件名 esp32-net-config.txt
String exportText();

// 解析配置文本并写回设备：自动识别新 txt 与旧 JSON；不会自己重启，由调用方决定何时重启
ImportResult importText(const String &content);

// 旧接口保留：仅解析旧版 JSON（format=1），供 importText 分流兼容历史备份文件
ImportResult importJson(const String &json);

}  // namespace ConfigBackup

#endif  // CONFIG_BACKUP_H
