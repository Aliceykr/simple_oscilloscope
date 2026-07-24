# Simple Oscilloscope

基于 STM32F407、ADS8688 和 320x240 LCD 的双通道简易示波器。ADS8688 与 LCD
均使用软件 SPI，CH0 和 CH1 分别进行采样、周期检测、自动时基调整与波形触发。

## 功能

- ADS8688 双通道同步采集
- CH0、CH1 独立自动时基
- 每个通道自动显示约 2.5 个正弦波周期
- 独立上升沿触发和异常周期过滤
- 独立显示峰峰值与频率
- 波形纵轴自动缩放
- 320x240 横屏显示

界面中 CH0 使用黄色，CH1 使用青色。峰峰值单位为 mV，频率低于 10 kHz 时
保留一位小数。

## 硬件

- MCU：STM32F407ZETx/STM32F407ZGTx，LQFP144
- 外部晶振：8 MHz
- 系统时钟：168 MHz
- ADC：ADS8688
- 显示屏：320x240 SPI LCD

### ADS8688 接线

| ADS8688 | STM32F407 |
| --- | --- |
| SDI | PA7 |
| RST | PA6 |
| DAISY | PA5 |
| CS | PA4 |
| SCLK | PA3 |
| SDO | PA2 |

ADS8688 使用软件 SPI Mode 0。当前只开启 CH0 和 CH1，两个通道均配置为
`VREF_B_0625`。当 VREF 为 4.096 V 时，对应输入范围为 +/-2.56 V，峰峰值
换算满量程为 5.12 V。

### LCD 接线

| LCD | STM32F407 |
| --- | --- |
| SCLK | PB15 |
| MOSI | PB13 |
| DC | PB12 |
| CS | PD8 |
| RESET | PF11 |
| BLK | PD9 |

LCD 使用单向软件 SPI，默认方向为 `USE_HORIZONTAL=3`。

## 编译和下载

1. 使用 Keil MDK 打开 `MDK-ARM/8688.uvprojx`。
2. 确认编译器为 ArmClang 6，当前工程使用 ArmClang 6.23。
3. 执行 `Rebuild all target files`。
4. 通过 ST-Link 下载程序并复位开发板。

上电后接入正弦波，程序会先采集并搜索有效周期。检测到连续稳定周期后，两个
通道分别锁定自己的上升沿和时基，然后刷新波形、峰峰值和频率。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `Core/Src/main.c` | 初始化 LCD、ADS8688 和波形任务 |
| `USE/ads8688.c/.h` | ADS8688 软件 SPI 驱动 |
| `USE/lcd.c/.h` | LCD 软件 SPI 驱动 |
| `USE/ads_waveform.c/.h` | 双通道采集、测量、自动时基和绘图逻辑 |
| `MDK-ARM/8688.uvprojx` | Keil 工程文件 |
| `8688.ioc` | STM32CubeMX 配置 |

## 说明

- 自动周期检测针对正弦波输入设计。
- 两个通道必须共地，输入电压不得超过当前 ADS8688 量程及硬件允许范围。
- 软件 SPI 的最高采样率和刷新率受 MCU 主频、LCD 绘制时间及编译优化影响。
- `USE/` 是当前有效驱动目录，工程不依赖旧版 LCD 示例目录。
