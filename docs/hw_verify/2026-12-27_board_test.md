# 板级烧录与初步验证记录（2026-12-27）

- 固件：`build/Debug/Adc_Dma_Double_Cache_Rtos.elf` / `.bin`
- 工具链：`arm-none-eabi-gcc 14.2.1`，CMake/Ninja，Debug 构建
- 下载器：ST-Link/V2（`0483:3748`），OpenOCD 0.12.0
- 连接：STM32F103C8T6 SWD；OpenOCD 识别 device id `0x00006410`，报告 flash size 128 KiB
- 烧录日志：`flash.log`（`program ... verify reset`）
  - `** Programming Finished **`
  - `** Verify Started **`
  - `** Verified OK **`
  - `** Resetting Target **`

## 1. 运行状态（SWD 读取，非模拟）

复位运行约 2 s 后：

| 项目 | 实测值 |
| :--- | ---: |
| `adc_double_sys.blocks_a` | 993 |
| `adc_double_sys.blocks_b` | 993 |
| `adc_double_sys.ht_irqs` | 993 |
| `adc_double_sys.tc_irqs` | 993 |
| `adc_double_sys.samples_total` | 254,208 |
| `adc_double_sys.ch0_raw / ch0_mv` | 3,523 / 2,839 mV |
| `adc_double_sys.ch1_raw / ch1_mv` | 560 / 451 mV |
| `adc_double_sys.dma_errors` | 0 |
| `adc_double_sys.running` | 1 |

A/B 块计数与 HT/TC 中断计数持续增长且一致，`Missed = (HT+TC)-(A+B) = 0`。

更晚一次采样：

| 项目 | 实测值 |
| :--- | ---: |
| `blocks_a / blocks_b` | 9,025 / 9,026 |
| `ht_irqs / tc_irqs` | 9,025 / 9,026 |
| `dma_errors` | 0 |
| `ch0_raw / ch0_mv` | 3,518 / 2,835 mV |
| `ch1_raw / ch1_mv` | 574 / 462 mV |

## 2. OLED 菜单与 EC11 路径（SWD 注入，非物理操作）

通过 SWD 向真实输入变量写入事件（`s_single_click`、`s_long_press`、`s_total_count`），
验证菜框架状态机：

- 初始 `hmenu == &s_menu_main`；
- 注入单击后 `hmenu == &s_menu_adc`，确认进入 `ADC Monitor`；
- 注入 EC11 上滚 `s_menu_adc.item_index` 由 1 → 0，下滚又回到 1；
- 注入长按后 `hmenu == &s_menu_main`，再次单击可重新进入 `ADC Monitor`；
- 读取 `g_oled.DisplayBuf` 并按 `OLED_F8x16` 字模解码，看到：
  - 标题行：`ADC DMA`
  - 监控行：`CH0 2855mV`、`CH1 447mV`、`CH0 Raw 3544`
  （OLED 驱动已把文本写入显存；物理屏幕肉眼观感未在本记录中确认）

## 3. 串口验证（CH340 /dev/ttyUSB0，115200 8N1）

接上 CH340 后确认：连通的是 **USART1 PA9/PA10**，而最初固件默认调试口为源工程的
USART2 PA2/PA3，因此首轮抓取为空。已将默认调试串口改为 USART1（与同目录其他 CMake
工程一致），并保留 CMake 选项 `-DDEBUG_UART_PORT=2` 切回 USART2；重新编译、烧录并
通过 OpenOCD `verify` 后，串口实测正常。

上电日志：

```text
ADC Double Buffer (RTOS) Init OK. Half=128 Full=256
ADC DMA Double Buffer Started.
```

菜单 `Control -> Print` 通过 SWD 注入事件触发后的串口输出（原文）：

```text
===== ADC DMA Double Buffer Stats =====
CH0: raw=3481  mv=2805
CH1: raw=157  mv=126
Blocks: A=11892 B=11887  IRQ: HT=11892 TC=11887
DMA: rem=70 written=186 active=B  errors=0
Heap free: 5440 bytes
=======================================
```

## 4. VOFA+ FireWater 波形输出验证

新增 `App/Src/vofa_plot.c` 后重新编译、烧录并通过 OpenOCD `verify`。默认上电开启，
每 100 ms 通过调试串口（默认 USART1 PA9/PA10，115200）发送一行
`ch0_mv,ch1_mv`，VOFA+ 选 FireWater 引擎即可同时观察 PA0/PA1 电压曲线。

串口实抓（`/dev/ttyUSB0`，115200 8N1）连续行示例：

```text
3111,164
3119,158
3121,157
3109,165
3118,160
3122,156
```

菜单 `Control -> Vofa Plot` 开关验证（SWD 注入真实菜单事件）：

- 初始 `s_vofa_on = true`、`s_vofa_enabled = 1`；
- 进入 `Control` 后选中 `Vofa Plot` 注入单击 → `s_vofa_on = false`、`s_vofa_enabled = 0`，
  随后 1.2 s 串口抓取 **0 字节**；
- 复位后恢复默认开启，串口重新出现连续 `ch0_mv,ch1_mv` 行（1.2 s 抓到 12 行）；
- 复位后菜单状态 `hmenu == &s_menu_main`，单击进入 `ADC Monitor` 后
  `hmenu == &s_menu_adc`、`item_index = 1`，ADC 块计数继续增长、`dma_errors = 0`。

## 5. OLED 波形页新增与验证

在 OLED 菜单主菜单新增 `Wave View`，单击进入实时双通道波形页：

- 标题行（6×8 字体）：`C0<CH0 mV> C1<CH1 mV>`；
- 曲线区：CH0 实线、CH1 点线，Y 轴 0..3300 mV，时间窗口约 0.9 s；
- 单击或长按返回主菜单；
- 采样环在 ADC 任务中每 16 个半区块写入一个点（约 14 ms/点），
  UI 任务只读快照，不阻塞 ADC。

闪存烧录后通过 SWD 注入事件验证：

- 主菜单 `Wave View` 进入后 `s_wave_mode = true`，`wave_count = 64`；
- 读取 `g_oled.DisplayBuf` 解码标题为 `C03125 C1 152`，
  曲线区非零像素 192 个（波形确实绘制到显存）；
- 再注入单击后 `s_wave_mode = false`、`hmenu == &s_menu_main`；
- 再次单击可重新进入波形页；
- 固件当前停留在 `Wave View` 页面运行。

## 6. 未完成/未验证项

- 物理旋转 EC11、按压实物按键、LED 肉眼观察未手测；菜单通过 SWD 注入真实输入标志
  和读取 OLED 显存验证。
- OLED 物理屏幕肉眼观感未在本记录中确认（显存内容已解码验证）。
- VOFA+ 上位机 GUI 未在本记录中截图；串口侧 FireWater 文本帧已实抓验证。
