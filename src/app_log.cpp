/*
 * 运行日志环形缓冲 —— 实现
 *
 * 固定 8 KB 字符缓冲（片内 SRAM，禁用 PSRAM），写满后从头覆盖。
 * 因为每条日志是完整一行且一次性写入，覆盖时用「整块回卷」策略：
 * 若尾部剩余空间不足，先丢弃开头最旧的一条，再写入，保证 dump() 出来的
 * 行始终是完整的、按时间从旧到新。
 */
#include "app_log.h"
#include <stdarg.h>
#include <string.h>

namespace AppLog {

static const size_t CAP = 8192;
static char buf[CAP];
static size_t head = 0;  // 已用字节数
// R192：网络预取任务会在后台线程写曲名日志，主循环/网页也在写，
// 用临界区保护环形缓冲，防止两条日志交错或覆盖计数错乱。
static portMUX_TYPE logMux = portMUX_INITIALIZER_UNLOCKED;

static void dropOldestLine() {
  // 丢掉缓冲开头到第一个 '\n'（含）为止
  size_t cut = 0;
  while (cut < head && buf[cut] != '\n') cut++;
  if (cut < head) cut++;  // 含换行
  if (cut == 0) cut = 1;
  if (cut >= head) { head = 0; return; }
  memmove(buf, buf + cut, head - cut);
  head -= cut;
}

void logf(const char *fmt, ...) {
  char line[384];
  va_list args;
  va_start(args, fmt);
  int n = vsnprintf(line, sizeof(line), fmt, args);
  va_end(args);
  if (n < 0) return;
  if (n >= (int)sizeof(line)) n = sizeof(line) - 1;
  line[n] = '\0';

  // 毫秒时间戳前缀
  char stamp[24];
  snprintf(stamp, sizeof(stamp), "[%8lu] ", (unsigned long)millis());

  size_t need = strlen(stamp) + strlen(line) + 1;  // +1 换行
  portENTER_CRITICAL(&logMux);
  // 需要时反复丢最旧行腾空间
  while (head + need > CAP && head > 0) dropOldestLine();
  if (head + need > CAP) {
    portEXIT_CRITICAL(&logMux);
    return;  // 单行比整块还大，丢弃
  }

  memcpy(buf + head, stamp, strlen(stamp)); head += strlen(stamp);
  memcpy(buf + head, line, strlen(line));   head += strlen(line);
  buf[head++] = '\n';
  buf[head] = '\0';
  portEXIT_CRITICAL(&logMux);

  Serial.println(line);
}

String dump() {
  String result;
  result.reserve(CAP);  // 先分配好，临界区内只做 memcpy
  portENTER_CRITICAL(&logMux);
  result.concat(buf, head);
  portEXIT_CRITICAL(&logMux);
  return result;
}

void clear() {
  portENTER_CRITICAL(&logMux);
  head = 0;
  buf[0] = '\0';
  portEXIT_CRITICAL(&logMux);
}

size_t used() {
  portENTER_CRITICAL(&logMux);
  size_t n = head;
  portEXIT_CRITICAL(&logMux);
  return n;
}

}  // namespace AppLog
