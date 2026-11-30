/*
 * OLED 中文显示 —— 对外接口
 *
 * 用 GB2312 一级汉字 12×12 点阵（chinese_font.h，约 98 KB）在 SSD1306 上
 * 显示 UTF-8 中文；ASCII 仍走 Adafruit 自带 5×7 字库。用法见 main.cpp 的
 * drawCnText()。本模块不 include 任何模板头，编译快。
 */
#ifndef OLED_CN_H
#define OLED_CN_H

#include <Arduino.h>
#include <Adafruit_GFX.h>

namespace OledCn {

// 在指定位置画一段 UTF-8 文本：中文=12×12 点阵，ASCII=5×7（Adafruit）。
// 返回绘制后的 x 坐标；超过 maxX 停笔并返回一个大于 maxX 的值表示被截断。
// y 是字框顶部，中文高 12px，ASCII 高 7px 底部对齐到 y+12。
int drawText(Adafruit_GFX &g, int x, int y, const String &text, int maxX);

// 估算 UTF-8 文本像素宽度（中文 12px / ASCII 6px），用于居中/截断判断。
int textWidth(const String &text);

// 从 start 字节起，返回宽度不超过 maxWidth 像素所能容纳的字节数（按完整字符切分），
// 用于把长曲名按屏幕宽度分成多行。返回 0 表示 start 处一个字符都放不下。
int bytesForWidth(const String &text, int start, int maxWidth);

}  // namespace OledCn

#endif  // OLED_CN_H
