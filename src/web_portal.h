/*
 * 配网/控制网页门户 —— 对外接口
 *
 * 网页样式与页面结构参考 ats-mini-cn-net 项目的 Web 模块（表格布局 + 顶部
 * 文字导航），已按本工程删减：不搬 Samba/WebDAV/Subsonic/播客/蜻蜓FM/收藏、
 * 不搬补丁页 / EIBI 页 / OTA 升级页 / 主题 / 亮度定时等与本项目硬件无关的
 * 内容。保留：状态页、电台列表编辑页、音频接线页、编码器引脚测试页（实时电平表 +
 * 预设组合 + 上拉/下拉）、设置页（音量记忆）、配置备份页（导入 / 导出纯文本 txt，
 * 电台一行一个，刷机免配网）、日志页；Wi-Fi 页沿用 WiFiManager 的中文页面（第三方库原文不动）。
 *
 * 页面注册在 WiFiManager 的 WebServer 上（AP 配网模式与联网后局域网访问
 * 是同一套页面）。本模块不 include AudioTools 模板，编译快。
 */
#ifndef WEB_PORTAL_H
#define WEB_PORTAL_H

#include <WiFiManager.h>

namespace WebPortal {

// 在 autoConnect()/startConfigPortal() 之前调用：
// 关闭强制门户自动弹浏览器 + 注册自定义页面回调。
void init(WiFiManager &wm);

// 音量记忆（NVS namespace "radio"）：开机读回 / 网页保存
int loadVolume(int defaultValue);
void saveVolume(int volumePct);

// R201：网页保存配置后主动重启前打标；开机 setup 读取并清除。
// 目的：区分「网页触发的重启」与「用户手动按住按键开机」——
// 网页改了编码器引脚后 SW 脚电平可能恰好处于"按下"，若仍按老逻辑判定
// 会误进 SETUP MODE 配网页。打标后开机跳过按键检测，只在真正的手动
// 按住按键开机（无标记）时才强制进配网。
void markIntentionalRestart();
bool consumeIntentionalRestart();

}  // namespace WebPortal

#endif  // WEB_PORTAL_H
