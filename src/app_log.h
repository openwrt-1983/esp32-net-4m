/*
 * 运行日志环形缓冲 —— 对外接口
 *
 * 把关键事件（开机、配网、IP、换台、曲名、音量、引脚、错误）写进内存环形
 * 缓冲，同时照常输出到串口。网页 /log 按设备 IP 访问即可查看，方便没有
 * 接 USB 串口时排查。容量有限，只保留最近若干条；断电即失（非持久化）。
 */
#ifndef APP_LOG_H
#define APP_LOG_H

#include <Arduino.h>

namespace AppLog {

// 写一条日志（同时 Serial.println 与入环形缓冲）。
void logf(const char *fmt, ...);

// 获取全部日志（按时间从旧到新），供网页展示。
String dump();

// 清空缓冲。
void clear();

// 返回已用字节数（调试用）。
size_t used();

}  // namespace AppLog

#endif  // APP_LOG_H
