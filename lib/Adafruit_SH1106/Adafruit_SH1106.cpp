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
#include "Adafruit_SH1106.h"

Adafruit_SH1106::Adafruit_SH1106(int8_t reset)
    : Adafruit_GFX(SH1106_LCDWIDTH, SH1106_LCDHEIGHT) {
  _i2caddr = 0x3C;
  _vccstate = SH1106_SWITCHCAPVCC;
}

bool Adafruit_SH1106::begin(uint8_t vccstate, uint8_t i2caddr, bool reset) {
  _vccstate = vccstate;
  _i2caddr = i2caddr;

  Wire.begin();

  if (reset) {
    // I2C 模式下无复位引脚时跳过硬件复位（reset=-1 时 pinMode 会失败）
  }

  // 128x64 初始化序列（参照 SH1106 datasheet / 常用驱动）
  sh1106_command(SH1106_DISPLAYOFF);            // 0xAE
  sh1106_command(SH1106_SETDISPLAYCLOCKDIV);    // 0xD5
  sh1106_command(0x80);
  sh1106_command(SH1106_SETMULTIPLEX);          // 0xA8
  sh1106_command(0x3F);                         // 64 行
  sh1106_command(SH1106_SETDISPLAYOFFSET);      // 0xD3
  sh1106_command(0x00);
  sh1106_command(SH1106_SETSTARTLINE | 0x00);   // 0x40 起始行 0
  sh1106_command(SH1106_CHARGEPUMP);            // 0x8D
  sh1106_command(_vccstate == SH1106_EXTERNALVCC ? 0x10 : 0x14);
  sh1106_command(SH1106_MEMORYMODE);            // 0x20
  sh1106_command(0x00);                         // column addressing
  sh1106_command(SH1106_SEGREMAP | 0x01);       // 段重映射
  sh1106_command(SH1106_COMSCANDEC);            // COM 扫描方向
  sh1106_command(SH1106_SETCOMPINS);            // 0xDA
  sh1106_command(0x12);
  sh1106_command(SH1106_SETCONTRAST);           // 0x81
  sh1106_command(0x96);                        // 对比度 150/255
  sh1106_command(SH1106_SETPRECHARGE);          // 0xD9
  sh1106_command(_vccstate == SH1106_EXTERNALVCC ? 0x22 : 0xF1);
  sh1106_command(SH1106_SETVCOMDETECT);         // 0xDB
  sh1106_command(0x40);
  sh1106_command(SH1106_DISPLAYALLON_RESUME);  // 0xA4
  sh1106_command(SH1106_NORMALDISPLAY);         // 0xA6
  sh1106_command(SH1106_DISPLAYON);             // 0xAF
  return true;
}

void Adafruit_SH1106::sh1106_command(uint8_t c) {
  Wire.beginTransmission(_i2caddr);
  Wire.write(0x00);  // Co=0, D/C=0 -> 命令
  Wire.write(c);
  Wire.endTransmission();
}

void Adafruit_SH1106::sh1106_data(uint8_t c) {
  Wire.beginTransmission(_i2caddr);
  Wire.write(0x40);  // Co=0, D/C=1 -> 数据
  Wire.write(c);
  Wire.endTransmission();
}

void Adafruit_SH1106::writeData(const uint8_t *data, size_t len) {
  Wire.beginTransmission(_i2caddr);
  Wire.write(0x40);
  Wire.write(data, len);
  Wire.endTransmission();
}

// 单像素：buffer 按 page 组织，与 Adafruit_SSD1306 一致
void Adafruit_SH1106::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if ((x < 0) || (x >= SH1106_LCDWIDTH) || (y < 0) || (y >= SH1106_LCDHEIGHT))
    return;

  switch (getRotation()) {
  case 1: { int16_t t = x; x = y; y = SH1106_LCDWIDTH - 1 - t; break; }
  case 2: x = SH1106_LCDWIDTH - 1 - x; y = SH1106_LCDHEIGHT - 1 - y; break;
  case 3: { int16_t t = x; x = y; y = SH1106_LCDHEIGHT - 1 - t; break; }
  }

  uint8_t *p = &buffer[(y / 8) * SH1106_LCDWIDTH + x];
  switch (color) {
  case WHITE:   *p |=  (1 << (y & 7)); break;
  case BLACK:   *p &= ~(1 << (y & 7)); break;
  case INVERSE: *p ^=  (1 << (y & 7)); break;
  }
}

void Adafruit_SH1106::clearDisplay(void) {
  memset(buffer, 0, sizeof(buffer));
}

void Adafruit_SH1106::invertDisplay(uint8_t i) {
  sh1106_command(i ? 0xA7 : 0xA6);
}

// SH1106 column addressing 传输：按页发送，每页设置 page + 起始列地址，
// 连续发送 128 字节（列地址自动递增覆盖整行）。
void Adafruit_SH1106::display(void) {
  const uint8_t colStart = 2;  // SH1106 128 显示区在 132 列中间的常见偏移
  for (uint8_t page = 0; page < 8; page++) {
    sh1106_command(0xB0 + page);               // 页地址
    sh1106_command(0x00 + (colStart & 0x0F));  // 列起始低 4 位
    sh1106_command(0x10 + (colStart >> 4));   // 列起始高 4 位
    writeData(&buffer[page * SH1106_LCDWIDTH], SH1106_LCDWIDTH);
  }
}