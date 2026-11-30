# ESP32 网络收音机（esp32-net）

> **内容声明（置顶）**
> 本项目的**全部内容**——源代码、代码注释、文档、接线图、配置文件、电台清单、编译与烧录说明——**均由 AI 生成或辅助完成**。
> 文中刻意**不出现任何具体 AI 产品、服务商或模型名称**，以避免商业广告嫌疑；本项目为免费开源作品，不含任何推广、引流或商业宣传意图。
> **本声明只覆盖本项目自行撰写的内容**：随仓库提供的第三方库按上游原样保留，库内作者自述（含其使用的辅助工具名称）属于上游作者自己的声明，本项目不删改、不代为声明、不替其背书。
> 同时说明：本项目**不是从零编写**，核心播放链路取自 `arduino-audio-tools` 官方 ICY 网络电台示例，解码、配网、显示均复用现成开源库，详见第 3 节。

> **实施规划（必读）**：[IMPLEMENTATION_PLAN.md](IMPLEMENTATION_PLAN.md) 是本工程最高优先级约束，汇总定制规矩、已做修改、讨论过的话题、待办与已解决问题。任何 AI 每次阅读或修改源码前都必须先看它；`src/main.cpp` 顶部也放了同名摘要，确保打开源码第一眼就能看到并记住。

用 **ESP32-WROOM-32 + 0.96 寸 SSD1306 OLED（128×64）+ EC11 编码器 + MAX98357 I2S 数字功放** 搭成的网络收音机。ESP32 连上 WiFi 后拉取 HTTP MP3 直播流，用芯片自身软件解码，经 I2S 输出数字音频给 MAX98357 放大推动喇叭。**不需要额外购买解码板**，全部零件就是手头这几块模块。

> **2026-11-30 改版说明**：按用户提供的 Ka-Radio32 电路图（`docs/ka-radio32-schematic.jpg`），音频输出由「内置 DAC + 10 kΩ/1 kΩ 分压 + PAM8403 模拟功放」改为 **MAX98357（I2S 数字功放，WS=25 / BCK=26 / DIN=22）**，屏幕由 0.91 寸 128×32 改为 **0.96 寸 128×64（I2C SDA=13 / SCL=14）**，编码器仍是 16/17/5。`docs/` 下两张旧接线图画的是 PAM8403 + 128×32，仅作历史参考，**实际接线以本说明与电路图为准**。

![ESP32 网络收音机详细接线图](docs/wiring-diagram.png)

> 上图为 5200×3920 高清 PNG 接线图（方框示意版），用图片查看器打开即可，可直接放大查看标注。

**引脚定位接线图**（ESP32 用引脚尺寸图，针脚代号已按本机板子校正）：

![ESP32 网络收音机引脚定位接线图](docs/wiring-diagram-photo.png)

> 第二张为 5600×4200 高清 PNG 接线图：中央 ESP32 用**30 针引脚尺寸图**（下排 `D16 / D17` 版本，与本机板子丝印逐字一致；这是尺寸图，不是实物外观照），用到 的针脚焊盘上画彩色圆点 + 引脚名 + 线号，其余模块（分压网络 / PAM8403 / 喇叭 / 供电说明 / EC11 / OLED）全部程序绘制，端子标同一线号。底部「接线速查表」按 ①～⑫ 列出每根线两端关系，**同编号即同一根线**，避免长距离连线穿过板子或相互交叉看不清。**注意：当前只是面包板测试版本**，用杜邦线临时搭接验证，不是焊接成品；整机从 ESP32 板子 Type-C 口取电。

---

## 0. 本次交付说明（2026-11-30）

| 项目 | 说明 |
| --- | --- |
| 推送姿态 | **相当于第一次推送**：仅 `main` 一个分支、**单次根提交（无父提交）**，force push 覆盖旧历史，仓库里不保留任何旧分支、旧提交或调研残留 |
| 源码 | 最后一次修改后的完整工程：`src/` 下全部 18 个文件（`config.h` / `main.cpp` / `audio_player.h/.cpp` / `app_log.h/.cpp` / `encoder_pins.h/.cpp` / `stations.h/.cpp` / `web_portal.h/.cpp` / `web_portal_pages.h` / `config_backup.h/.cpp` / `oled_cn.h/.cpp` / `chinese_font.h`）、`include/wm_strings_zh.h`、`platformio.ini`、`IMPLEMENTATION_PLAN.md` |
| 第三方库 | **所有用到的库全部随仓库上传**，放在 `lib/` 下共 6 个；`platformio.ini` 已清空 `lib_deps`，不再依赖库注册表在线拉取，见第 5 节 |
| 接线图 | 两张高清 PNG，见 `docs/` |
| 固件 | 5 个按烧录地址命名的 bin（`esp32-net-4m_bootloader_0x1000.bin` / `esp32-net-4m_partitions_0x8000.bin` / `esp32-net-4m_boot_app0_0xe000.bin` / `esp32-net-4m_firmware_0x10000.bin` / `esp32-net-4m_merged_0x0.bin` 全量固件），另打包固定名 `esp32-net-4m_firmware_bins.zip`，一并上传到本仓库 **Releases**，见第 8 节 |
| 编译状态 | 本地已全量编译成功；`src/config.h` 内部版本 `FW_VERSION = esp32-net-4m`。**真实板子上的播放、配网、编码器接线以用户实测为准**（编码器引脚/上拉方式可在网页 `/encoder` 实时电平表定位并切换） |
| 版本号（2026-11-30 重置） | Release/tag 版本号本次重置为 `esp32-net-4m`；**以后每次修改源码再更新，版本号依次递增为 `esp32-net-1`、`esp32-net-2`、`esp32-net-3`……** 版本号只用于 Release/tag 与交付记录；固件内部 `FW_VERSION` 与之同步。**固件与 zip 文件名固定、不随版本号变化**（见第 8 节） |

**关于交付目录的语义（重要，别弄反）**：编译产物一律由 PlatformIO 生成在工程内 `.pio/build/esp32dev/`，并在**该构建目录内**用 `esptool merge_bin` 合成单个全量固件。`/mnt/sdc1/xz/4m` 只是**把成品复制过去的交付目录**，**不是编译输出目录**：不把它当编译目标、不在里面生成或组装固件、不在里面放分散的 bin；只把最终那一个全量固件复制进去，交付目录里也只保留这一个文件。

---

## 1. 项目概览

### 1.0 当前支持的硬件（完整清单，2026-11-30 版）

> 本节集中列出**当前固件实际支持、并已接线**的全部硬件，以及**明确不支持 / 未使用**的硬件，方便按图采购与接线。当前为**面包板测试版**，不是焊接成品。

**一、已支持并接入的硬件（全部）：**

| # | 硬件 | 型号 / 规格 | 本项目用法与接线 | 备注 |
| --- | --- | --- | --- | --- |
| 1 | 主控开发板 | ESP32-WROOM-32（板载 PCB 天线，无 PSRAM，4 MB Flash） | 30 针 DevKit 外形，USB Type-C 口供电 / 下载；**板载 CP2102 USB 转串口芯片** | 板载 PCB 天线，无需外接 U.FL 天线；无 PSRAM，缓冲只用片内 SRAM；CP2102 负责 USB↔串口转换，烧录时电脑识别为 CP2102 串口 |
| 2 | OLED 显示屏 | SSD1306，0.96 寸，128×64 像素，I2C 接口，4 针 | VCC→3V3、GND→GND、SDA→GPIO13、SCL→GPIO14，地址 0x3C（兼容 0x3D） | 显示台名、三行曲名、音量条、播放状态、RSSI；内置 GB2312 一级 12×12 中文点阵，中文台名/曲名可正常显示 |
| 3 | 旋转编码器 | EC11，带按压开关 | A→GPIO16、B→GPIO17、SW→GPIO5、公共端→GND，均为 `INPUT_PULLUP` | 转动调音量、短按下一台、长按上一台、开机长按 2 秒强制配网 |
| 4 | I2S 数字功放 | MAX98357（内含 DAC + D 类放大，单声道 BTL，增益由 GAIN 脚决定，典型 12 dB） | LRCK→GPIO25、BCK→GPIO26、DIN→GPIO22、VIN→板子 VIN(5 V)、GND→共地 | OUT+ / OUT- 接一只喇叭，**OUT- 绝不接 GND**；电源不要接 3V3 |
| 5 | 喇叭 | 4 Ω 3 W，一只 | 接 MAX98357 的 OUT+ 与 OUT- | 单声道 BTL 输出，只接一只 |
| 6 | 供电 | 整机从 ESP32 板子 USB Type-C 口取 5 V | OLED 取 3V3、功放取 VIN(5 V)、全板共地 | 无独立电源模块 |
| 7 | 网络 / 音源 | 2.4 GHz WiFi（802.11 b/g/n）+ 公开 HTTP MP3 / ICY 直播流 + **M3U8/HLS（AAC 软解）** | WiFiManager 配网（热点 `esp32-net`），内置 12 台，网页可编辑列表；`.m3u8` 结尾的台自动走 HLS 链路 | 不支持 5 GHz、HTTPS（需证书）；HLS 仅支持 AAC 音频的 TS 分片 |

**二、明确不支持 / 未使用的硬件：**

| 硬件 | 状态 | 原因 |
| --- | --- | --- |
| PAM8403 模拟功放（绿色 HW-012 板） | 旧方案，已作废 | 2026-11-30 改为 MAX98357 I2S 数字功放；`docs/` 下旧接线图仅作历史参考 |
| 0.91 寸 SSD1306 OLED（128×32） | 旧方案，已作废 | 改为 0.96 寸 128×64；旧接线图仅作历史参考 |
| 10 kΩ + 1 kΩ 模拟分压网络 | 旧方案，已取消 | I2S 是数字信号，无模拟电平适配环节 |
| 蓝色显示屏（照片中，驱动芯片型号不明） | 未接入 | 型号不明，本工程不使用 |
| VS1053 / PCM5102 等硬件解码板 | 未实现 | 本工程用 ESP32 + Helix 软件解码；`config.h` 末尾仅预留接线说明 |
| PSRAM 扩展 | 禁用 | 遵循无 PSRAM 约束，全部缓冲用片内 SRAM |
| 独立 5 V / 2 A 电源模块 | 不使用 | 整机从 ESP32 Type-C 口取电 |

> 每根线的逐项接法见第 2.4 节与第 7 节；改版接线依据为用户提供的 Ka-Radio32 电路图 `docs/ka-radio32-schematic.jpg`。

| 项目 | 说明 |
| --- | --- |
| 主控 | ESP32-WROOM-32（板载 PCB 天线版本），30 针 DevKit 外形开发板 |
| 音频来源 | 公开 HTTP MP3 / ICY 直播流（12 个电台） |
| 解码方式 | ESP32 软件解码（Helix MP3 内核），**不是** VS1053 等硬件解码 |
| 音频输出 | ESP32 I2S 数字输出：WS/LRCK = GPIO25，BCLK = GPIO26，DATA/DIN = GPIO22 |
| 功放 | MAX98357（I2S 数字功放，内含 DAC + D 类放大），单声道 BTL 输出，增益由 GAIN 脚决定（典型 12 dB） |
| 显示 | 0.96 英寸 SSD1306 OLED，128×64，I2C SDA=13 / SCL=14，地址 0x3C（兼容 0x3D） |
| 人机交互 | EC11 旋转编码器：转动调音量，短按下一台，长按上一台 |
| 配网 | WiFiManager，首次开机开热点 `esp32-net`，90 秒无连接自动关闭；**不自动弹浏览器**，配网页全中文，需手动打开 `192.168.4.1` |
| 控制网页 | 参考 ats-mini-cn-net 网页版式（表格布局 + 文字导航，已删 Samba/WebDAV/Subsonic/播客/蜻蜓FM/补丁/EIBI/OTA 等无关功能）：状态 / 电台（SPIFFS 播放列表编辑）/ 音频（I2S 三线调试）/ 设置（音量记忆）/ 备份（配置 txt 导入导出，电台一行一个，刷机免配网）/ 日志（按 IP 查看运行日志）/ Wi-Fi |
| 工程形式 | PlatformIO + Arduino 框架，`huge_app.csv` 分区（app 3 MB） |
| 供电 | 整机只从 ESP32 板子 USB Type-C 口取电，无独立电源模块 |

### 1.1 当前阶段：面包板测试版 + 供电取电说明

> **重要**：本工程目前只是**面包板测试版本**——所有模块用杜邦线在面包板上临时搭接，用来验证接线与播放，并不是焊接好的成品板。

- **整机供电只从 ESP32 开发板的 USB Type-C 口取电**，不需要独立的 5 V / 2 A 电源模块：
  - ESP32 板子：USB-C 口接 5 V（手机充电器或电脑 USB 口均可）。
  - OLED：VCC 从板子的 **3V3** 引脚取。
  - MAX98357 功放：5 V 从板子的 **VIN（5 V）** 引脚取，**不要接 3V3**（3.3 V 带不动功放）。
  - 所有模块 GND 与 ESP32 板子共地。
- 接线图里已删除独立电源模块和对应连线，改为标注「板子取电」。

---

## 2. 硬件平台与 ESP32 型号资料

### 2.1 实际使用的零件

| 模块 | 识别结果 | 作用 | 关键接口 |
| --- | --- | --- | --- |
| ESP32 开发板 | ESP32-WROOM-32 模组，NodeMCU-32S 外形，板载 **CP2102** USB 转串口 | 主控、WiFi、MP3 软解、I2S 数字音频输出 | 板上丝印 `D21` 即 GPIO21，`D22` 即 GPIO22，以此类推 |
| OLED | 0.96″ SSD1306，128×64，4 针 | 显示台名、曲名、音量、信号强度 | GND / VCC / SCL(14) / SDA(13) |
| 编码器 | EC11，带按压开关 | 音量与换台 | A(16) / B(17) / SW(5) / 公共端 GND |
| MAX98357 功放板 | I2S 数字功放，内含 DAC + D 类放大 | 接收 I2S 数字音频并放大，**不解码** | LRCK(25) / BCLK(26) / DIN(22) / GAIN / VIN / GND / OUT± |
| 喇叭 | 4 Ω 3 W，一只 | 单声道声音输出 | 接 MAX98357 的 OUT+ 与 OUT-，OUT- 不接 GND |
| 蓝色板 | 照片中驱动芯片型号不明 | **本工程未使用** | 不接线 |

### 2.2 ESP32-WROOM-32 模组基本参数

| 参数 | 数值 / 说明 |
| --- | --- |
| 型号含义 | `ESP32-WROOM-32` 采用**板载 PCB 天线**（天线已集成在模组上，无需外接）；区别于带 U.FL 外接天线座的 `ESP32-WROOM-32U` |
| CPU | 双核 32 位 Xtensa LX6，最高 240 MHz |
| 片内内存 | 约 520 KB SRAM；**本模组没有 PSRAM**，所有缓冲只能用片内 SRAM |
| Flash | 本开发板典型搭载 4 MB SPI Flash（分区表 `huge_app.csv`，app 3 MB） |
| WiFi | 802.11 b/g/n，**仅 2.4 GHz**，不支持 5 GHz |
| 蓝牙 | Bluetooth v4.2 BR/EDR + BLE |
| GPIO | 最多 34 个可用 GPIO，具体以开发板实际引出为准 |
| 音频输出 | 内置 I2S 控制器，可任意映射引脚；本工程用 **GPIO25(WS) / GPIO26(BCK) / GPIO22(DIN)** 驱动 MAX98357 |
| 模拟输入 | 18 路 12 位 ADC |
| 通信接口 | SPI、SDIO、I2C、I2S、UART、电容触摸、SD 卡等 |
| 供电 | 模组 3.0–3.6 V；开发板经板载 LDO 由 USB 5 V 供电 |
| 其他 | 内置霍尔传感器、温度传感器、RTC、看门狗；支持深度睡眠唤醒 |

> 以上为公开资料中的典型参数，精确电气特性以乐鑫官方数据手册为准。

### 2.3 NodeMCU-32S 开发板（板型）补充说明

| 项目 | 说明 |
| --- | --- |
| 板型 | NodeMCU-32S 风格，两侧排针引出，适合面包板搭接 |
| USB 口 | 板载 **CP2102** USB 转串口芯片（本机板子确认是 CP2102，不是 CH340），同时用于供电、下载与串口监视；本机为 **USB Type-C** 口 |
| 供电引脚 | `VIN` 约 5 V（来自 USB）、`3V3` 为板载 LDO 输出、`GND` 公共地 |
| 下载相关 | 板载 `EN` / `BOOT` 按键与自动下载电路；个别情况进不了下载模式时，按住 `BOOT` 再上电 |
| 串口波特率 | 监视器 115200；烧录常用 921600，不稳定可降到 460800 / 115200 |
| 天线 | 32 模组为**板载 PCB 天线**，无需外接天线；若板子另引 U.FL 座，按实际接线使用 |

### 2.4 本工程用到的引脚

| 功能 | GPIO | 备注 |
| --- | --- | --- |
| OLED SDA | 13 | I2C 数据（Ka-Radio32 电路图） |
| OLED SCL | 14 | I2C 时钟（Ka-Radio32 电路图） |
| EC11 A / CLK | 16 | 中断输入，`INPUT_PULLUP` |
| EC11 B / DT | 17 | 中断输入，`INPUT_PULLUP` |
| EC11 SW | 5 | 按键，`INPUT_PULLUP` |
| I2S WS / LRCK | 25 | MAX98357 LRC |
| I2S BCK | 26 | MAX98357 BCLK |
| I2S DIN / DATA | 22 | MAX98357 DIN |
| OLED / EC11 电源 | 3V3 / GND | 全板共地 |
| 功放电源 | VIN（5 V） / GND | 不要接 3V3 |

### 2.5 为什么采用软件解码

MAX98357 只是 I2S 数字功放（内含 DAC + D 类放大），它不能把网络 MP3 数据变成声音；照片里的蓝色板也不是音频解码板。在没有 VS1053 / PCM5102 之类解码芯片的前提下，只有两条路：

1. 加一块硬件解码板（音质更好、CPU 占用更低，需要额外花钱和接线）；
2. 用 ESP32 自己跑 Helix MP3 解码，经 I2S 输出数字音频给 MAX98357（本方案）。

本工程选第 2 条，零额外成本。接线依据见 `docs/ka-radio32-schematic.jpg`。`src/config.h` 末尾保留了将来升级到 VS1053 的接线说明。

---

## 3. 源码来历（逐项说明）

**先回答「是不是从零开始写」：不是。** 播放链路直接取自 `arduino-audio-tools` 官方示例，解码、配网、显示分别复用现成库；本项目做的主要工作是把这些现成部件按这套硬件接起来，并补上显示、交互和接线设计。

本工程**不是**下列任何项目的分支，也没有整段复制它们的代码；它是在 Arduino / PlatformIO 框架下重新组织的完整工程。参考与依赖如下：

| 来源 | 作者 / 仓库 | 本项目用到的部分 | 许可说明 |
| --- | --- | --- | --- |
| 音频框架 | `pschatzmann/arduino-audio-tools` | `ICYStream`（剥离 ICY 元数据）、`AudioSourceURL`（电台列表与自动切换）、`AudioPlayer`（播放循环）、`MP3DecoderHelix`、`I2SStream`（I2S 数字输出）、`AudioToolsLogger` | 上游版权与许可归原作者，以该仓库声明为准 |
| MP3 解码内核 | `pschatzmann/arduino-libhelix` | Helix MP3 解码实现，供 `MP3DecoderHelix` 调用 | 同上，以该仓库声明为准 |
| 官方示例 | `arduino-audio-tools` 仓库内 `examples-communication/http-client/player-url_icy-i2s/player-url_icy-i2s.ino` | 网络电台播放的整体思路：`ICYStream → AudioSourceURL → AudioPlayer → 输出流` | 示例来自上述框架仓库 |
| 配网 | `tzapu/WiFiManager` | 首次开机热点配网、配置门户超时、强制重新配网 | 以该仓库声明为准 |
| 显示屏 | `adafruit/Adafruit GFX Library`、`adafruit/Adafruit SSD1306`、`adafruit/Adafruit BusIO` | OLED 文字与图形绘制 | 以各仓库声明为准 |
| 交互参考 | `prilchen/esp32_webradio_v3` | 编码器换台、OLED 显示、网络电台的交互思路参考；**未直接复制代码** | 该项目声明为 MIT |
| 电台地址 | 各公开直播流服务 | 12 条 HTTP MP3 流，逐条实测可访问后写入 `config.h` | 流地址归各广播方所有，仅供个人学习使用 |

**原创 / 改写部分**：引脚分配、I2S 数字功放输出改造、音量保护策略、WiFiManager 配网流程、EC11 四状态抗抖动中断、OLED 界面布局、中文注释、接线设计、电台清单整理、PlatformIO 工程结构、本地库整理与接线图，均由本次工作新增或改写。接线方案参考了 `karawin/Ka-Radio32` 的电路图（只借引脚安排思路，未复制其代码；其为 ESP-IDF 工程，与本项目 Arduino 技术栈不同）。

**曾调研但放弃的方案**：`e2002/yoradio`（完整固件方案，配置复杂、core 兼容有风险）与 `prilchen/esp32_webradio_v3`（VS1053 硬件解码方案）。YoRadio 曾被完整拉取并改造成无 PSRAM 分支，后按「精简到最小」的要求全部删除，未并入本工程。

---

## 4. 相对上游示例，具体改了什么

| # | 上游示例 / 常见做法 | 本工程做法 | 改动原因 |
| --- | --- | --- | --- |
| 1 | 示例用 `I2SStream` 输出给 I2S DAC | 先用 `AnalogAudioStream` 走内置 DAC；**2026-11-30 改回 `I2SStream`** 驱动 MAX98357（WS25/BCK26/DIN22） | 按用户 Ka-Radio32 电路图，改 I2S 数字功放 |
| 2 | 示例常直接写死 WiFi 账号密码 | 用 `WiFiManager.autoConnect()`，手机连热点配网 | 烧录后不用改代码重编译 |
| 3 | 示例没有按键交互 | EC11 用 A/B 两路中断 + 四状态查表法解码，SW 短按/长按分别处理 | 抗抖动、不丢步，单击长按互不干扰 |
| 4 | 示例无显示 | 新增 OLED UI：先 128×32（0.91 寸，4 行），**2026-11-30 改为 128×64（0.96 寸，8 行）**：台名、ICY 曲名（四行）、音量条、播放状态、RSSI | 看得见当前状态 |
| 5 | 曲名含中文会显示成方块 | 内置 GB2312 一级 12×12 中文点阵，`asciiOnly()` 保留 UTF-8 字节，OLED 直显中文 | 字库约 98 KB，未收录的字画空心框 |
| 6 | 示例断流后可能一直卡住 | 20 秒没有音频数据就自动切下一台 | 网络电台经常失效 |
| 7 | 无音量保护 | 软件音量上限系数 `MAX_VOLUME_FACTOR = 0.60` | MAX98357 自带增益（典型 12 dB），不限制会破音 |
| 8 | 无硬件电平适配 | 曾用 10 kΩ + 1 kΩ 分压（PAM8403 时代）；改 MAX98357 后走 I2S 数字信号，**分压取消** | I2S 是数字信号，不存在模拟电平适配 |
| 9 | 参数散落在示例里 | 集中到 `src/config.h`：引脚、电台、音量、OLED 地址、超时 | 改一个文件即可适配 |
| 10 | 单文件 `.ino` | 改成 PlatformIO 工程，锁定平台与依赖版本 | 依赖版本可复现，命令行可编译 |
| 11 | 无接线资料 | 新增两张高清 PNG 接线图：方框示意版（5200×3920）+ 引脚定位版（5600×4200，30 针尺寸图丝印已按本机板子校正为 `D16/D17`，针脚焊盘彩色标记 + ①～⑫ 线号 + 速查表），含硬规则 | 接线错误最容易烧板子 |
| 12 | — | 补充 `using namespace audio_tools;` | 库的类和日志对象都在该命名空间下，缺少这行会编译失败 |
| 13 | 无中国之声 / 厦门音乐广播 | 两个电台置顶；配网 AP 超时改为 90 秒并自动重连已保存 WiFi | 按实际测试需求调整 |
| 14 | — | 锁定 WiFiManager 为 2.0.17 | 避免库升级导致配网行为变化 |
| 15 | 屏幕布局 | 先按 0.91 寸 128×32 重排为 4 行；**2026-11-30 改回 128×64（0.96 寸）8 行布局** | 按用户电路图换 0.96 寸屏 |
| 16 | 画独立 5 V 电源模块 | 删除独立电源，整机只从板子 Type-C 口取电，OLED→3V3、功放→VIN、全板共地 | 与面包板实际接法一致 |
| 23 | — | **2026-11-30 按 Ka-Radio32 电路图改版**：音频 `AnalogAudioStream`→`I2SStream`（MAX98357）、OLED 128×32→128×64 且 I2C 21/22→13/14、UI 4 行→8 行、固件版本 `esp32-net-1` | 用户要求按电路图改成可用固件 |
| 17 | 依赖从库注册表在线拉取 | **全部 6 个用到的库随仓库放在 `lib/`，清空 `lib_deps`** | 两个音频库已从注册表下架；离线也能编译，见第 5 节 |
| 18 | 默认 1.28 MB app 分区 | 改 `board_build.partitions = huge_app.csv`（app 3 MB） | 固件约 1.37 MB，默认分区装不下 |
| 19 | 交付 4 个分散的 bin | 构建目录内用 `merge_bin` 合成单个 4 MB 全量固件，只把成品复制到交付目录 | 从 0x0 一个地址烧录，避免地址填错 |
| 20 | — | 新增根目录 `IMPLEMENTATION_PLAN.md` 与 `main.cpp` 顶部摘要 | 后续 AI 读源码前必读的硬约束文档 |
| 21 | WiFiManager 默认强制门户会在连上 AP 时自动弹浏览器 | `setCaptivePortalEnable(false)` + 对联网探测路径回 204，配网页改为手动打开 | 避免手机一连热点就跳浏览器 |
| 22 | WiFiManager 网页默认英文 | 新增 `include/wm_strings_zh.h`，通过构建选项整体替换为简体中文；第三方库原文不改 | 配网界面全中文，参考了同类中文网页的排版与提示风格 |
| 24 | 网络抖动 / OLED 刷新时偶发卡顿 | MP3 改用 `ICYStreamBuffered` 后台预取（16 KB）、HLS 分片缓冲 8 KB、I2S DMA 缓冲 12×512、软件搬运缓冲 2048 B、OLED I2C 400 kHz；日志与曲名改临界区保护 | 网络读不再阻塞主循环，DMA 能扛住屏幕刷新造成的短暂停顿 |

> **编译状态**：本机历史上已多次成功编译；`src/config.h` 中的固件版本为 `esp32-net-13`（新增 OLED 11 行网络播放菜单、建流异步化彻底解决卡 CONNECTING；2026-11-30 21:27 已编译成功，firmware 1,670,032 字节，构建号 b4）。实机播放、配网、音量仍以真板验证为准，烧录后如有异常请回传现象再逐项调整。
>
> **本次改动**：相对上一次交付，本轮做了三件事——① 源码运行文案全部汉化（串口日志 `IP 地址`/`配置页面`/`电台列表`，状态页固件日期改中文 `YYYY年M月D日`，OLED 屏因 ASCII 字库限制保留英文）；② 引脚模块拆分为 `audio_player` / `stations` / `web_portal` 三个独立编译单元，加快增量编译；③ 接线图修正分压画法（把 10kΩ+1kΩ 从纯文字改为真实电路符号，DAC 连线终点改接电阻输入端，不再是直连功放）。以上均已编译进本次固件。

---

## 5. 随仓库提供的第三方库（全部用到的库）

按本次交付要求，**工程用到的每一个第三方库都随仓库上传**，统一放在 `lib/` 下，共 6 个。`platformio.ini` 已清空 `lib_deps`，PlatformIO 直接从 `lib/` 解析依赖，不再访问库注册表。

| # | 库 | 版本 | 上游仓库 | 本地路径 | 用途 | 许可 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | arduino-audio-tools | 1.2.7 | `pschatzmann/arduino-audio-tools`（本次取自可用的同名分支包） | `lib/DevLab_AudioTools/` | ICY 流、播放器、I2S 数字输出、日志 | 以该库随附声明为准 |
| 2 | arduino-libhelix | 0.9.4 | `pschatzmann/arduino-libhelix`（同上） | `lib/DevLab_LibHelix/` | Helix MP3 / AAC 软件解码内核 | 以该库随附声明为准 |
| 3 | WiFiManager | 2.0.17 | `tzapu/WiFiManager` | `lib/WiFiManager/` | 首次开机热点配网、配置门户超时 | 以随附 `LICENSE` 为准 |
| 4 | Adafruit GFX Library | 2.0.0 | `adafruit/Adafruit-GFX-Library` | `lib/Adafruit GFX Library/` | OLED 图形与文字基类 | 以随附 `license.txt` 为准 |
| 5 | Adafruit SSD1306 | 2.5.18 | `adafruit/Adafruit_SSD1306` | `lib/Adafruit SSD1306/` | SSD1306 屏驱动 | 以随附 `license.txt` 为准 |
| 6 | Adafruit BusIO | 1.17.4 | `adafruit/Adafruit_BusIO` | `lib/Adafruit BusIO/` | I2C / SPI 抽象，GFX 与 SSD1306 的依赖 | 以随附 `LICENSE` 为准 |

补充说明：

- 第 1、2 个库原名在 PlatformIO 库注册表已下架，因此改以**本地库**形式随源码提供，各带一个 `library.json` 描述名称与版本，并精简掉示例与测试目录，只保留编译必需的头文件与源码。
- 第 3–6 个库取自本机 PlatformIO 编译缓存中的实际使用版本，**按上游原文件随仓库提供**：源码、示例、库元数据、README 与各自的许可证文件一律保留，不删改任何源码或注释，仅去掉 `.DS_Store` 之类系统垃圾文件。
- **第三方库有各自的知识产权**：库源码中若带有作者关于制作方式、辅助工具或致谢的自述，一律按上游原文保留，人家写了什么就是什么；本项目只在自己的说明文件里如实列出来源与许可，不修改、不掩盖、不代为声明，也不替任何工具或服务商做宣传。
- 每个库的版权归各自作者 / 机构所有，许可以各自仓库或随附许可证为准；本项目的 MIT 许可（见 `LICENSE`）**只覆盖本项目新增或改写的部分**，不对第三方库主张版权。

---

## 6. 文件结构

```text
esp32-net/
├── IMPLEMENTATION_PLAN.md   # 实施规划：定制规矩、改动、讨论、待办与已解决（AI 必读）
├── README.md                # 本说明：来历、改动、型号资料、库清单、用法
├── LICENSE                  # MIT（仅针对本项目新增/改写部分）
├── .gitignore
├── platformio.ini           # PlatformIO 配置（依赖已在 lib/，无需联网拉库）
├── lib/                     # 全部 6 个用到的第三方库，随仓库提供
│   ├── DevLab_AudioTools/       # arduino-audio-tools 1.2.7
│   ├── DevLab_LibHelix/         # arduino-libhelix 0.9.4
│   ├── WiFiManager/             # 2.0.17
│   ├── Adafruit GFX Library/    # 2.0.0
│   ├── Adafruit SSD1306/        # 2.5.18
│   └── Adafruit BusIO/          # 1.17.4
├── src/
│   ├── config.h             # 引脚、电台列表、默认值、接线表、固件版本宏
│   ├── main.cpp             # 主程序：配网、显示、编码器（顶部含实施规划摘要）
│   ├── audio_player.h/.cpp  # 音频模块：ICY 解码播放、音量、换台（独立编译单元）
│   ├── stations.h/.cpp      # 电台列表：SPIFFS /playlist.txt，最多 200 台
│   ├── web_portal.h/.cpp    # 控制网页门户：状态/电台/音频/设置/备份/日志/Wi-Fi 七页
│   ├── config_backup.h/.cpp # 配置导入导出：纯文本 txt 读写 WiFi/音量/引脚/电台列表（电台一行一个，刷机免配网；兼容旧 JSON）
│   ├── chinese_font.h       # GB2312 一级 12×12 中文点阵（3755 字，约 98 KB，自动生成）
│   ├── oled_cn.h/.cpp       # OLED UTF-8 中文显示（UTF-8 解码 + 二分查表 + drawBitmap）
│   ├── app_log.h/.cpp       # 运行日志环形缓冲（8 KB，网页 /log 按 IP 访问）
│   └── web_portal_pages.h   # 网页 HTML/CSS 模板
├── include/
│   └── wm_strings_zh.h      # 本项目自有的 WiFiManager 中文网页文案（不改第三方库原文）
├── docs/
    ├── wiring-diagram.png        # 高清 PNG 接线图（旧 PAM8403 + 0.91 寸方案，历史参考）
    ├── wiring-diagram-photo.png  # 高清 PNG 引脚定位图（旧方案，历史参考）
    └── ka-radio32-schematic.jpg  # 用户提供的 Ka-Radio32 电路图（本次 MAX98357 改版接线依据）
```

仓库刻意只保留能直接编译烧录的文件与接线资料，不含调研文档、生成脚本、临时分支和其他输出目录；新增的说明性文件是 `IMPLEMENTATION_PLAN.md`（明确要求、供后续 AI 每次读源码前必读的硬约束文档），`include/wm_strings_zh.h` 是网页汉化所需的编译输入，不是调研产物。

---

## 7. 接线速查（文字版）

**当前 MAX98357 + 0.96 寸屏方案以 `docs/ka-radio32-schematic.jpg`（用户电路图）为准**；`docs/wiring-diagram-photo.png` / `wiring-diagram.png` 是旧 PAM8403 + 0.91 寸方案，仅作历史参考、勿照它接新板。

| 模块引脚 | 接到哪里 | 说明 |
| --- | --- | --- |
| OLED VCC | ESP32 3V3 | 红 |
| OLED GND | ESP32 GND | 黑 |
| OLED SCL | ESP32 GPIO14 | I2C 时钟（Ka-Radio32 电路图） |
| OLED SDA | ESP32 GPIO13 | I2C 数据（Ka-Radio32 电路图） |
| EC11 A / CLK | ESP32 GPIO16 | 绿 |
| EC11 B / DT | ESP32 GPIO17 | 黄绿 |
| EC11 SW | ESP32 GPIO5 | 紫 |
| EC11 公共端 | ESP32 GND | 黑 |
| MAX98357 LRCK (LRC) | ESP32 GPIO25 | I2S 字时钟 |
| MAX98357 BCLK (BCK) | ESP32 GPIO26 | I2S 位时钟 |
| MAX98357 DIN (DATA) | ESP32 GPIO22 | I2S 数据 |
| MAX98357 GAIN | 按模块默认（悬空＝典型 12 dB） | 增益选择脚 |
| MAX98357 VIN | ESP32 VIN（5 V） | 橙，**不要接 3V3** |
| MAX98357 OUT+ / OUT- | 一只 4 Ω 3 W 喇叭两端 | 单声道 BTL |
| 全部 GND | 同一公共地 | 黑，必须共地 |
| 板载 PCB 天线 | 无需外接天线 | WROOM-32 自带 PCB 天线；若板子另有 U.FL 座并已接天线，保持即可 |

**三条硬规则：**

1. 音频走 I2S 数字信号，MAX98357 直连三根线即可，**没有也不需要 10 kΩ + 1 kΩ 分压**（那是旧 PAM8403 方案）。
2. 喇叭接 OUT+ 与 OUT-，**OUT- 绝不能接 GND**（BTL 输出）；只接一只喇叭。
3. 所有 GND 必须连通（含 MAX98357、OLED、EC11），否则无声或噪声很大。

---

## 8. 编译与烧录

### 8.1 环境

- VS Code + PlatformIO 插件，或命令行 `pio`。
- 打开本仓库根目录即可；**所有依赖库已在 `lib/` 下，首次打开不需要从库注册表下载任何库**。
- 平台 `espressif32 @ 6.7.0`、`board = esp32dev`、Arduino 框架，均已写在 `platformio.ini`。

### 8.2 编译

```bash
pio run
```

编译产物由 PlatformIO 生成在工程内 `.pio/build/esp32dev/`：`bootloader.bin`、`partitions.bin`、`firmware.bin`。默认分区已改为 `huge_app.csv`（app 3 MB），因为固件约 1.37 MB 超过默认 1.28 MB 分区。

### 8.3 生成 5 个带烧录地址的固件（在构建目录内合成）

编译产物由 PlatformIO 生成在 `.pio/build/esp32dev/`。在该构建目录内用 esptool 合成 4 MB 全量固件，再把 5 个成品按「工程名_类型_烧录地址」规则命名并集中到 `out/`：

```bash
B=.pio/build/esp32dev
BOOTAPP0=~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin

# 合成全量固件（从 0x0 烧录）
esptool.py --chip esp32 merge_bin -o "$B/esp32-net_merged_0x0.bin" --fill-flash-size 4MB \
  0x1000  "$B/bootloader.bin" \
  0x8000  "$B/partitions.bin" \
  0xe000  "$BOOTAPP0" \
  0x10000 "$B/firmware.bin"

# 复制 5 个成品到 out/
cp "$B/bootloader.bin"  out/esp32-net_bootloader_0x1000.bin
cp "$B/partitions.bin"  out/esp32-net_partitions_0x8000.bin
cp "$BOOTAPP0"          out/esp32-net_bootapp0_0xe000.bin
cp "$B/firmware.bin"    out/esp32-net_firmware_0x10000.bin
cp "$B/esp32-net_merged_0x0.bin" out/esp32-net_merged_0x0.bin
```

| 文件 | 大小 | 烧录地址 |
| --- | --- | --- |
| `esp32-net_bootloader_0x1000.bin` | 约 17 KB | 0x1000 |
| `esp32-net_partitions_0x8000.bin` | 3 KB | 0x8000 |
| `esp32-net_bootapp0_0xe000.bin` | 8 KB | 0xe000 |
| `esp32-net_firmware_0x10000.bin` | 约 1.38 MB | 0x10000 |
| `esp32-net_merged_0x0.bin` | 4 MB（全量） | 0x0 |

> **目录语义**：合成在工程构建目录 `.pio/build/esp32dev/` 内完成；`out/` 只是集中存放成品的目录，不在其中编译或组装固件。`/mnt/sdc1/xz/4m` 则是把全量成品**复制**过去的外部交付目录，不是编译输出目录。

### 8.4 烧录

方式 A——只刷全量镜像（最简单，只写一个地址）：

```bash
esptool.py --chip esp32 --port /dev/ttyUSB0 --baud 921600 write_flash 0x0 esp32-net_merged_0x0.bin
```

方式 B——分别刷 5 个 bin（与全量镜像等价）：

```bash
esptool.py --chip esp32 --port /dev/ttyUSB0 --baud 921600 write_flash \
  0x1000  esp32-net_bootloader_0x1000.bin \
  0x8000  esp32-net_partitions_0x8000.bin \
  0xe000  esp32-net_bootapp0_0xe000.bin \
  0x10000 esp32-net_firmware_0x10000.bin
```

Windows 下把端口换成 `COM3` 之类；若进不了下载模式，按住板上 `BOOT` 键再上电；921600 不稳定就降到 460800 或 115200。

### 8.5 直接用编译好的固件

不想编译的话，直接从本仓库 **Releases** 下载版本 `esp32-net-4m`（或以后更新的 `esp32-net-1`/`esp32-net-2`…）的 5 个 bin（或一次下载固定名 `esp32-net-4m_firmware_bins.zip` 压缩包），按 8.4 的任一种方式烧录即可。**zip 文件名固定、不随版本更新改变；5 个 bin 的文件名也带烧录地址、不随版本改变。**

5 个 bin 与烧录地址对照（zip 内已附一份 `README_烧录说明.txt`）：

| bin 文件 | 烧录地址 | 说明 |
| --- | --- | --- |
| `esp32-net-4m_bootloader_0x1000.bin` | `0x1000` | 引导程序 |
| `esp32-net-4m_partitions_0x8000.bin` | `0x8000` | 分区表（huge_app.csv） |
| `esp32-net-4m_boot_app0_0xe000.bin` | `0xe000` | OTA 引导 |
| `esp32-net-4m_firmware_0x10000.bin` | `0x10000` | 应用程序 |
| `esp32-net-4m_merged_0x0.bin` | `0x0` | **整片 4 MB 全量固件（推荐，一次烧完）** |

> 推荐只烧 `merged_0x0` 这一个：从 `0x0` 起整片写入 4 MB，一条命令搞定；其余 4 个分散 bin 供需要单独更新某一分区时使用。

---

## 9. 使用方法

- **首次配网**：开机后手机连接热点 `esp32-net`，**手动**打开浏览器访问 `192.168.4.1`（已关闭自动弹窗），在**全中文**页面里选择家里 WiFi（仅 2.4 GHz）。
- **控制网页**（连上路由器后打开屏幕显示的 IP 是同一套页面）：顶部导航「状态 | 电台 | 音频 | 设置 | 备份 | 日志 | Wi-Fi」——
  - **状态**：IP/MAC/固件版本/运行时间/信号强度/当前电台/曲名/音量/I2S 引脚/播放状态/空闲内存；
  - **电台**：网页编辑播放列表（每行 `名称,URL`，`#` 注释，`[分组]` 行忽略，URL 限 http/https 直链或 `.m3u8`，最多 200 台），保存后**立即生效**并存 SPIFFS，断电不丢；台名支持中文；
  - **音频**：I2S 三根线接线调试页（详见第 10 节），6 个预设按钮 + 手动输入，改完自动重启；
  - **设置**：音量改完立即生效并存 NVS 记忆，断电重启不再丢；
  - **备份**：导出 / 导入配置 txt（电台一行一个，详见第 11 节），刷机后免配网；
  - **日志**：按设备 IP 访问 `http://<设备IP>/log` 查看最近运行日志（开机/WiFi IP/换台/曲名/音量/引脚/网页访问），无需接 USB 串口；`?plain=1` 纯文本、`?clear=1` 清空；缓冲 8 KB、断电即失；
  - **Wi-Fi**：WiFiManager 全中文配网页。
- **90 秒自动收起热点**：若 90 秒内没有设备连接，AP 会自动关闭并尝试使用已保存的 WiFi 连接；仍失败才重启重新等待配网。超时时间集中在 `src/config.h` 的 `AP_PORTAL_TIMEOUT_S`。
- **重新配网**：开机时按住编码器按键 2 秒。
- **转动编码器**：调音量（每格变化 3%，0–100%，实际增益封顶 60% 给 MAX98357 留余量）。A/B 两相用中断四状态查表法解码，抗抖动不丢步。
- **短按（松手瞬间）**：下一个电台。
- **长按 1.2 秒**：上一个电台（触发一次，松手不会叠加）。
- **旋钮音量不记忆**：拧旋钮只改变当前音量、不写 NVS，掉电后回到上次网页保存值（或默认 25%）；想永久改音量请用网页「设置」页保存。
- **旋钮调的音量与网页是同一个值**：任一方改动立即作用于播放，网页保存后旋钮接着拧也生效。
- **自动换台**：某电台 20 秒无数据会自动跳到下一台。
- **加电台**：直接在网页「电台」页编辑保存；也可以手动改 SPIFFS 里的 `playlist.txt`。删掉该文件（或清空保存）后回落到 `src/config.h` 内置的 12 台（`STREAM_URLS` 与 `STATION_NAMES` 顺序一一对应，台名限 ASCII）。

---

## 10. 音频接线调试（烧录后没有声音怎么办）

MAX98357 无声音，绝大多数是 I2S 三根线（WS/LRCK、BCLK、DIN）接错脚或接错序。本固件专门做了一页网页调试工具，**一次烧录后反复切换测试，不用再改代码重烧**——思路取自参考项目 ats-mini-cn-net 的「三线可在网页改、存配置后自动重启」。

**当前默认 = 预设 1（WS/LRCK=25、BCLK=26、DIN=22）**：用户 2026-11-30 实测这组有声音，已把它固定为开机默认值（默认值与预设 1 共用同一份数据 `I2S_PRESETS[0]`）。网页六组按钮与手动输入**全部保留**，随时可再切换调试；NVS 里若存过别的引脚仍以 NVS 为准，想回到默认就在网页点一下预设 1。

- **入口**：浏览器打开设备 IP → 顶部导航「音频」（或直接访问 `http://<设备IP>/audio`）。
- **6 个预设按钮**（WS / BCLK / DIN）：

  | 预设 | WS/LRCK | BCLK | DIN | 说明 |
  | --- | --- | --- | --- | --- |
  | 1 | 25 | 26 | 22 | **默认（实测有声）**，Ka-Radio32 电路图接线 |
  | 2 | 26 | 25 | 22 | WS 与 BCLK 对调 |
  | 3 | 22 | 26 | 25 | WS 与 DIN 对调 |
  | 4 | 25 | 22 | 26 | BCLK 与 DIN 对调 |
  | 5 | 21 | 19 | 18 | 另一组安全 GPIO |
  | 6 | 27 | 26 | 25 | 另一组安全 GPIO |

- **手动输入**：6 组都不对时，可直接填任意三个可用 GPIO（WS/BCLK/DIN 互不相同）。可用脚：4/12/15/18/19/20/21/22/23/25/26/27/32/33；flash(6–11)、OLED(13/14)、编码器(16/17/5)、串口(1/3)、启动脚(0/2)、输入脚(34+) 已被程序拦截。
- **生效方式**：点任意按钮/提交后，引脚写入 NVS（namespace `i2s`，断电不丢），设备自动重启，开机读回并初始化 I2S。重启后刷新状态页，看「I2S 引脚」一行确认生效值，再听喇叭。找到能出声的那组后固定按该组接线即可。
- **排查顺序建议**：① 先确认供电与共地——MAX98357 VIN 接 5V/VIN、GND 与 ESP32 共地（不共地必定无声或杂音），GAIN/SD 悬空即可；② 喇叭只接 OUT+ 与 OUT-，OUT- **绝不接 GND**；③ 逐一点 6 个预设，每个都等重启完听一下；④ 都不响再用手动输入试你实际接的那三个脚；⑤ 仍无声则可能是喇叭/功放板本身或电台流问题，换一个台或本地音源交叉验证。
- 当前生效引脚在状态页和本页顶部均可见，串口开机也会打印 `[audio] I2S pins: WS=… BCK=… DIN=…`。

---

## 11. 配置备份与恢复（刷机免配网）

每次重烧固件（尤其用 4 MB 全量镜像整片烧录）会把 ESP32 的 WiFi 凭据、音量、I2S 引脚和 SPIFFS 里的电台列表一起擦掉，导致每次都要重新配网。「备份」页把这些设置导出成一个**纯文本 txt 文件**，刷机后再导回去即可。格式参考 ats-mini-cn-net 的配置备份：`#` 注释分区 + `key=value` 设置项，**电台列表在最后一段、一行一个 `名称,URL`**，直接用记事本打开就能增删、改顺序。

**刷机前（设备还能正常联网时）**

1. 浏览器打开设备 IP → 顶部导航「备份」（或直接访问 `http://<设备IP>/backup`）；
2. 点「下载配置文件（esp32-net-config.txt）」，把浏览器下载的 txt 文件存到电脑。

**刷机后**

1. 开机后手机连热点 `esp32-net`，**手动**打开 `http://192.168.4.1`；
2. 进「备份」页，选刚存的 txt 文件上传（也可以把文件内容原样粘贴到文本框）；
3. 点「导入并重启」——设备会写入 WiFi / 音量 / I2S 引脚 / 电台列表，然后自动重启；
4. 重启后设备直接用原来的 WiFi 联网，**不用再配网**，用屏幕上显示的新 IP 打开状态页即可。

**文件格式样例**（`esp32-net-config.txt`）

```
# esp32-net 配置文件
# 固件 esp32-net-9 · 导出时间 ...
# 注意：文件里含 Wi-Fi 密码，请勿外传。

format=1
device=esp32-net

# ---- WiFi ----
wifi.ssid=CMCC
wifi.password=你的密码

# ---- 音量与 I2S 引脚（WS/BCLK/DIN）----
volume=55
i2s.ws=25
i2s.bck=26
i2s.din=22

# ---- 电台列表（每行一台，格式 名称,URL；[分组] 行原样保留）----
中国之声,http://ngcdn001.cnr.cn/live/zgzs/index.m3u8
[音乐]
厦门音乐,http://fm927.cn/listen
```

**注意**

- 导出的 txt 里含 WiFi 密码，等同于钥匙，别发到公开场合。
- 电台段里一行一台；`[分组名]` 单独一行表示分组；`#` 开头的行是注释、导入时忽略。台名里含 `=`、URL 里带 `?a=b` 查询串都能正确往返。
- 旧版导出的 `esp32-net-config.json` 依然支持导入（自动识别），不用重配。
- 导入会覆盖设备当前的 WiFi 凭据；如果家里 WiFi 已经换了，请重新配网，或先改配置文件里的 SSID / 密码再导入。
- 就算刷的是不擦 NVS 的增量固件，这份文件也能当「整机配置快照」留着。
- 转让设备前建议重新配网，别把密码留在设备里。

---

## 12. 已知限制

- 只支持 HTTP 流，不支持 HTTPS（ESP32 做 TLS 成本高）；如果某个电台改成 HTTPS，需要换流地址。
- 中国之声官方源是 HLS（`http://ngcdn001.cnr.cn/live/zgzs/index.m3u8`），2026-11-30 11:45 起已**原生支持**：URL 以 `.m3u8` 结尾的台自动走 `HLSStream → MTSDecoder(TS 解复用) → AACDecoderHelix(AAC 软解) → I2S`，内置列表第 1 台已换回官方 HLS 源；MP3 直流等效地址 `http://lhttp.qingting.fm/live/15318317/64k.mp3` 保留在 `config.h` 注释中备查。网页 `/stations` 里直接填 m3u8 地址即可，无需改代码。**限制**：HLS 只支持 AAC 音频的 TS 分片（国内大部分电台适用），不支持 HTTPS 加密流与 AES-128 加密分片。
- OLED 内置 GB2312 一级 12×12 点阵（3755 字，约 98 KB）；这个范围外的生僻字会画成空心方框。
- 运行日志缓冲 8 KB、断电即失；需要长期留存请用串口或自行采集 `/log?plain=1`。
- 软件解码会占用一定 CPU；如果想升级音质，可按 `config.h` 末尾说明加 VS1053 解码板。
- 2026-11-30 19:20 起针对偶发卡顿做了缓冲优化：MP3 电台走后台预取（16 KB 环形缓冲）、HLS 分片缓冲提到 8 KB、I2S DMA 缓冲加倍、OLED I2C 提到 400 kHz。仍受电台源本身与 WiFi 信号影响；若某个台持续卡顿，优先换台或检查信号。
- 公开直播流地址可能随时失效，失效时按规则自动换台，也可自行替换。
- 照片中的蓝色板驱动芯片型号不明，本工程未接入。
- 本机已编译成功，但**真实板子上的播放、配网、音量表现尚未实测**。
- 无 PSRAM，禁用 FLAC / AAC SBR 等吃内存的解码路径；HLS/M3U8 仅启用 AAC-LC 基础解码（实测中国之声分片为 AAC-LC，无 SBR），缓冲用片内 SRAM。

---

## 12. 许可与致谢

- 本项目**新增 / 改写的代码、文档、接线图**采用 MIT 许可证，详见 `LICENSE`。
- 第三方依赖库、Helix 解码内核、WiFiManager、Adafruit 显示库、参考项目与电台流，版权归各自作者 / 机构所有，许可以各自仓库或随附许可证文件为准；本项目对其不承担版权主张。
- 接线图中的 ESP32 为按本机丝印校正过的 30 针引脚尺寸图（非实物外观照），其余模块为程序绘制；仅作个人学习与技术说明用途。
- 再次说明：**本项目自行撰写的全部内容由 AI 生成或辅助完成**，本项目的说明与声明文字不包含任何具体 AI 品牌、产品或服务商名称，也不以任何形式为其做广告；本项目不是从零编写，播放链路来自 `arduino-audio-tools` 官方 ICY 示例，并复用了第 3、5 节列出的开源库，在此向各上游作者致谢。
- 随仓库提供的第三方库按上游原样保留，库内作者自述与致谢归各自作者所有；本项目不修改其源码、不代为声明、不替其背书。
