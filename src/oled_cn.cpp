/*
 * OLED 中文显示 —— 实现
 *
 * UTF-8 逐字符解码 -> Unicode 码点 -> 在 chinese_font.h 的有序表里二分查找
 * -> 取出 12×12 点阵（每字 24 字节，位序 MSB 在左）用 drawBitmap 画到 SSD1306。
 * ASCII 字符仍用 Adafruit 自带 5×7 字体，保证英文/数字清晰且省空间。
 * 字库未收录的汉字画一个空心方框，不会乱码成方块堆叠。
 */
#include "oled_cn.h"
#include "chinese_font.h"

// SSD1306 单色屏：WHITE=1（点亮）、BLACK=0（熄灭）。
// 不 include Adafruit_SSD1306.h 以避免把该重头模板带进本模块，直接用数值。
static const uint16_t CN_WHITE = 1;
static const uint16_t CN_BLACK = 0;

namespace OledCn {

// UTF-8 解码：返回码点，并把 pos 推进到下一个字符起点。
// 非法序列返回 0xFFFD 并至少推进 1 字节，避免死循环。
static uint32_t utf8Next(const char *s, int len, int &pos) {
  uint8_t c = (uint8_t)s[pos];
  if (c < 0x80) { pos += 1; return c; }
  if ((c & 0xE0) == 0xC0 && pos + 1 < len) {
    uint32_t cp = ((uint32_t)(c & 0x1F) << 6) | ((uint8_t)s[pos + 1] & 0x3F);
    pos += 2; return cp >= 0x80 ? cp : 0xFFFD;
  }
  if ((c & 0xF0) == 0xE0 && pos + 2 < len) {
    uint32_t cp = ((uint32_t)(c & 0x0F) << 12) |
                  ((uint32_t)((uint8_t)s[pos + 1] & 0x3F) << 6) |
                  ((uint8_t)s[pos + 2] & 0x3F);
    pos += 3; return cp >= 0x800 ? cp : 0xFFFD;
  }
  if ((c & 0xF8) == 0xF0 && pos + 3 < len) {
    uint32_t cp = ((uint32_t)(c & 0x07) << 18) |
                  ((uint32_t)((uint8_t)s[pos + 1] & 0x3F) << 12) |
                  ((uint32_t)((uint8_t)s[pos + 2] & 0x3F) << 6) |
                  ((uint8_t)s[pos + 3] & 0x3F);
    pos += 4; return cp >= 0x10000 ? cp : 0xFFFD;
  }
  pos += 1; return 0xFFFD;
}

// 二分查找 Unicode 在点阵表中的下标，找不到返回 -1。
static int findGlyph(uint32_t cp) {
  if (cp > 0xFFFF) return -1;
  uint16_t target = (uint16_t)cp;
  int lo = 0, hi = CN_COUNT - 1;
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    uint16_t v = CN_UNICODE[mid];
    if (v == target) return mid;
    if (v < target) lo = mid + 1; else hi = mid - 1;
  }
  return -1;
}

int textWidth(const String &text) {
  int w = 0, pos = 0, len = text.length();
  const char *s = text.c_str();
  while (pos < len) {
    uint32_t cp = utf8Next(s, len, pos);
    w += (cp < 0x80) ? 6 : 12;
  }
  return w;
}

int bytesForWidth(const String &text, int start, int maxWidth) {
  int pos = start, len = text.length(), w = 0;
  const char *s = text.c_str();
  while (pos < len) {
    int before = pos;
    uint32_t cp = utf8Next(s, len, pos);
    int cw = (cp < 0x80) ? 6 : 12;
    if (w + cw > maxWidth) { pos = before; break; }  // 回退到该字符起点
    w += cw;
  }
  return pos - start;
}

int drawText(Adafruit_GFX &g, int x, int y, const String &text, int maxX) {
  int pos = 0, len = text.length();
  const char *s = text.c_str();
  while (pos < len) {
    uint32_t cp = utf8Next(s, len, pos);
    int w = (cp < 0x80) ? 6 : 12;
    if (x + w > maxX) break;  // 超出右边界，截断
    if (cp < 0x80) {
      // ASCII：Adafruit 5×7，底部对齐到 y+12 基线附近
      g.drawChar(x, y + 5, (char)cp, CN_WHITE, CN_BLACK, 1);
    } else {
      int idx = findGlyph(cp);
      if (idx >= 0) {
        g.drawBitmap(x, y, (const uint8_t *)CN_BITS + (size_t)idx * 24, 12, 12, CN_WHITE);
      } else {
        // 未收录：画空心框提示，避免乱码
        g.drawRect(x, y, 12, 12, CN_WHITE);
      }
    }
    x += w;
  }
  return x;
}

}  // namespace OledCn
