/*
 * Adafruit_SH1106 —— SH1106 128x64 单色 OLED 驱动（兼容 Adafruit_GFX 接口）
 *
 * 与 SSD1306 的关键差异：SH1106 显存为 column addressing（逐列连续），
 * 而 SSD1306 为 page addressing（逐页）。本驱动 buffer 仍按 page 组织
 * （buffer[(y/8)*WIDTH + x]），与 Adafruit_SSD1306 一致，这样上层
 * drawPixel/drawBitmap/drawLine/print 等 GFX 绘制代码完全不用改；
 * 仅在 display() 传输时按 SH1106 的 column addressing 逐页发送数据。
 *
 * I2C 接口。地址常见 0x3C / 0x3D，由 begin(addr) 指定。
 */
#ifndef ADAFRUIT_SH1106_H
#define ADAFRUIT_SH1106_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>

#define SH1106_LCDWIDTH   128
#define SH1106_LCDHEIGHT  64

// 命令
#define SH1106_DISPLAYOFF             0xAE
#define SH1106_DISPLAYON              0xAF
#define SH1106_SETDISPLAYOFFSET       0xD3
#define SH1106_SETMULTIPLEX           0xA8
#define SH1106_SETDISPLAYCLOCKDIV     0xD5
#define SH1106_SETPRECHARGE           0xD9
#define SH1106_SETVCOMDETECT          0xDB
#define SH1106_SETCONTRAST            0x81
#define SH1106_MEMORYMODE             0x20
#define SH1106_SEGREMAP               0xA0
#define SH1106_COMSCANDEC             0xC8
#define SH1106_SETCOMPINS             0xDA
#define SH1106_SETSTARTLINE           0x40
#define SH1106_CHARGEPUMP             0x8D
#define SH1106_NORMALDISPLAY          0xA6
#define SH1106_DISPLAYALLON_RESUME    0xA4

#define SH1106_SWITCHCAPVCC           0x2
#define SH1106_EXTERNALVCC            0x1

// 颜色常量（与 Adafruit_SSD1306 保持一致）
#define WHITE   1
#define BLACK   0
#define INVERSE 2

class Adafruit_SH1106 : public Adafruit_GFX {
public:
  // I2C 构造：仅 reset 引脚传 -1
  Adafruit_SH1106(int8_t reset);
  bool begin(uint8_t vccstate = SH1106_SWITCHCAPVCC,
            uint8_t i2caddr = 0x3C, bool reset = true);
  void clearDisplay(void);
  void display(void);
  void invertDisplay(uint8_t i);
  void drawPixel(int16_t x, int16_t y, uint16_t color);

  // 供上层调用的命令/数据发送（oled_cn 等如需直接操作时可用）
  void sh1106_command(uint8_t c);
  void sh1106_data(uint8_t c);

private:
  int8_t _i2caddr;
  uint8_t _vccstate;
  uint8_t buffer[SH1106_LCDHEIGHT * SH1106_LCDWIDTH / 8];
  void writeCommand(uint8_t c);
  void writeData(const uint8_t *data, size_t len);
};

#endif