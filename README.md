# Adc_Dma_Double_Cache_Rtos（CMake + FreeRTOS + OLED 菜单）

从 LL/RTOS 参考工程
`/home/.../LL/RTOS/RTOS_DEMO/Adc_Dma_Double_Cache_Rtos`
移植到 CMake 工程体系的版本。BSP 分层、FreeRTOS 启动方式、HAL 时基（TIM4）与
OLED 菜框架沿用 `Cmake/STM32F103C8T6` 下已有工程（`FreeRTOS_Demo` / `ADC` / `RTC` / `oled_encoder`）的写法。

## 1. 功能

- **ADC1 + DMA1_Channel1 循环双缓冲**
  - PA0 = ADC1_IN0，PA1 = ADC1_IN1；规则组 2 rank 扫描、连续转换、无限 DMA 请求。
  - DMA 一次搬运 `ADC_FULL_BUF_SIZE = 2 通道 × 64 点 × 2 半区 = 256` 个半字。
  - HT 中断（Buffer A 就绪）置 `EVT_ADC_HALF_CPLT`，TC 中断（Buffer B 就绪）置
    `EVT_ADC_FULL_CPLT`。
  - ISR 只做清标志和 `xEventGroupSetBitsFromISR()`，平均/电压换算在 ADC 任务中完成。
- **FreeRTOS 任务**
  - `adc_task`（优先级 3）：等 EventGroup 位，处理 A/B 半区，更新均值/电压/块计数。
  - `ui_task`（优先级 2）：5 ms 节拍扫描按键和 EC11，处理菜单事件、按需刷新 OLED。
  - 定时器服务任务（优先级 4）由 `configUSE_TIMERS=1` 自动创建，供
    `xEventGroupSetBitsFromISR()` 使用。
- **OLED 菜单（EC11 编码器 + 按键）**
  - `ADC Monitor`：CH0/CH1 平均电压（mV）与原始均值、当前 DMA 写入半区、
    A/B 处理块数、丢块估算、DMA 剩余/已写长度、DMA 错误数、运行时间。
  - `Wave View`：128x64 OLED 实时双通道波形页（CH0 实线、CH1 点线），约 0.9 s 时间窗口；
    单击或长按返回主菜单。
  - `Control`：LED 开关、Vofa Plot 波形输出开关、清统计、串口打印统计（默认 USART1 PA9/PA10，115200）。
  - 默认上电开启 VOFA+ FireWater 波形输出，每 100 ms 发送 `ch0_mv,ch1_mv\n`（PA0/PA1 电压，单位 mV）。
  - `About`：MCU / RTOS / ADC / DMA / OLED 信息。
  - 操作：旋转 EC11 切换/调值，单击确认/进入，长按返回；顶层菜单长按返回桌面页，
    桌面页单击重新进入菜单。

## 2. 硬件接线

| 模块 | 信号 | 引脚 | 说明 |
| :--- | :--- | :--- | :--- |
| ADC | CH0 / CH1 | `PA0` / `PA1` | ADC1_IN0 / ADC1_IN1，模拟输入 |
| OLED (SSD1306 128×64) | SCL / SDA | `PB10` / `PB11` | I2C 地址 0x3C，默认软件 I2C，可切硬件 I2C2 |
| EC11 编码器 | A / B | `PA6` / `PA7` | TIM3 硬件正交编码器（4 倍频） |
| EC11 按键 | KEY | `PB0` | 上拉输入，低电平按下；菜单确认/返回 |
| 调试串口 | TX / RX | `PA9` / `PA10` | 默认 USART1 115200 8N1，`printf` 输出；`-DDEBUG_UART_PORT=2` 可切到 USART2 `PA2/PA3` |
| KEY1 / KEY2 | 按键 | `PB12` / `PB14` | 板载按键，低电平有效（LED 开/关） |
| LED | LED | `PC13` | 低电平点亮，初始熄灭 |

> EC11 按键 PB0 由 `ec11_port.c` 初始化；KEY1/KEY2 由 `MX_GPIO_Init()` 初始化，
> `key_port.c` 只绑定单击事件（KEY1 点亮 LED，KEY2 熄灭 LED）。
> 菜单页的 LED 开关与 KEY1/KEY2 共用 PC13，必要时只保留一种控制方式即可。

## 3. 目录结构

```
├── CMakeLists.txt                 # 顶层构建：BSP + FreeRTOS + 链接、生成 .bin
├── CMakePresets.json              # Debug / Release Ninja 预设
├── cmake/
│   ├── gcc-arm-none-eabi.cmake    # Cortex-M3 工具链与链接参数
│   └── stm32cubemx/CMakeLists.txt # CubeMX 风格 Core + HAL/LL 驱动清单
├── Core/
│   ├── Inc/  main.h gpio.h adc.h dma.h usart.h stm32f1xx_hal_conf.h ...
│   └── Src/  main.c gpio.c adc.c dma.c usart.c stm32f1xx_it.c ...
├── BSP/
│   ├── Inc/  bsp_includes.h freertos_config.h freertos_task.h delay.h
│   │         key_port.h multi_button.h ec11_port.h i2c_interface.h
│   │         oled.h oled_data.h oled_port.h free_menu.h menu_hal.h
│   │         app_menu.h adc_double_cache.h vofa_plot.h
│   └── Src/  freertos_task.c delay.c adc_double_cache.c app_menu.c vofa_plot.c
│             key_port.c multi_button.c ec11_port.c i2c_interface.c
│             oled.c oled_data.c oled_port.c free_menu.c menu_hal.c
├── Drivers/                       # CMSIS + STM32F1 HAL/LL（含 LL ADC/I2C/TIM/USART）
├── Middlewares/FreeRTOS/          # FreeRTOS V11.3.3
├── STM32F103xx_FLASH.ld
└── startup_stm32f103xb.s
```

## 4. 与参考 LL 工程的关键差异

1. **构建体系**：改为 CMake + Ninja + `arm-none-eabi-gcc`，FreeRTOS 与 HAL/LL
   驱动由 `cmake/stm32cubemx/CMakeLists.txt` 统一管理。
2. **双层时基**：HAL 时基使用 TIM4，SysTick 交给 FreeRTOS；不再像参考工程那样在
   `SysTick_Handler` 中同时调用 `button_ticks()`/`xPortSysTickHandler()`。
   `MultiButton` 改在 `ui_task` 中按 5 ms 调用 `button_ticks()`，符合
   `FreeRTOS_Demo` 的任务上下文用法。
3. **中断优先级**：DMA1_Channel1 使用抢占优先级 5（`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`），
   满足 ISR 中调用 `xEventGroupSetBitsFromISR()` 的要求。
4. **修正 TC 事件**：参考工程 `ADC_DMA_Double_IRQHandler()` 的 TC 分支误置
   `EVT_ADC_HALF_CPLT`，这里修正为 `EVT_ADC_FULL_CPLT`。
5. **数据处理整数化**：ADC 任务内用整数累加求平均并换算 mV（3300 mV / 4095），
   不在 ISR 中做浮点运算。
6. **OLED 菜单**：移植 `free_menu` + `menu_hal` + OLED + EC11 驱动，并把 ADC 双缓冲
   状态做成声明式菜单页；原参考工程的 KEY1 长按打印系统统计功能改由菜单
   `Control -> Print` 提供。
7. **保留芯片配置**：系统时钟 72 MHz、ADC 时钟 PCLK2/6 = 12 MHz、采样时间
   71.5 cycles、双通道扫描与参考工程一致。

## 5. 编译

需要 `arm-none-eabi-gcc`、`cmake`、`ninja`。

```bash
cd /home/mythepsy92/program/Cube_MX/Cmake/STM32F103C8T6/On-Chip_Peripherals/Adc_Dma_Double_Cache_Rtos

cmake --preset Debug
cmake --build --preset Debug

# 可选：Release
cmake --preset Release
cmake --build --preset Release

# 可选：OLED 改用硬件 I2C2（PB10/PB11）
cmake --preset Debug -DOLED_I2C_BACKEND=HARD
cmake --build --preset Debug

# 可选：调试串口改回源工程的 USART2（PA2/PA3）
cmake --preset Debug -DDEBUG_UART_PORT=2
cmake --build --preset Debug
```

产物：`build/Debug/Adc_Dma_Double_Cache_Rtos.elf` 与同目录 `.bin`。

本机实测（`arm-none-eabi-gcc 14.2.1`，Debug/Release 均 0 warning / 0 error）：

```
Debug:   RAM 17,120 B / 20,480 B (83.59%)   FLASH 37,896 B / 65,536 B (57.82%)
Release: RAM 17,120 B / 20,480 B (83.59%)   FLASH 34,104 B / 65,536 B (52.04%)
```

> 以上为编译/链接结果。2026-12-27 已使用 ST-Link 烧录并通过 OpenOCD `verify`：
> 运行中 A/B 块计数与 HT/TC 中断计数一致增长（如 9,025 / 9,026）、`dma_errors=0`、
> `Missed=0`；通过 SWD 注入 EC11/按键事件可进入 `ADC Monitor`，解码 OLED 显存可见
> `ADC DMA` 及 CH0/CH1 实时数据。接 CH340（/dev/ttyUSB0，115200）后实测 USART1 PA9/PA10
> 上电日志与菜单 `Control -> Print` 统计输出正常。详情见 `docs/hw_verify/2026-12-27_board_test.md`。

## 6. 运行方式

上电后进入 `ADC RTOS` 主菜单：

- 旋转 EC11 选择 `ADC Monitor` / `Wave View` / `Control` / `About`，单击进入。
- `ADC Monitor` 每 100 ms 刷新一次（菜单 HAL 做差分刷新，不会整屏无差别重刷）。
- `Control -> Print` 通过调试串口输出当前统计（默认 USART1 PA9/PA10，115200），便于串口查看。
- 波形查看：用 VOFA+ 打开对应串口（默认 USART1 PA9/PA10，115200），数据引擎选 **FireWater**，
  每 100 ms 收到一行 `ch0_mv,ch1_mv`，可同时观察 PA0、PA1 电压曲线。
  如果不需要波形而要用串口看 `Print` 文本，可先在 `Control -> Vofa Plot` 关闭输出。
- 长按返回上一级；顶层长按进入桌面页，单击返回主菜单。


## 7. 串口占用排查

VOFA+ / 串口助手同一时间只能有一个进程打开 `/dev/ttyUSB0`。如果 VOFA+ 报
`SerialInterface - Permission error while locking the device`，通常是已有 VOFA+ 实例
或其它串口程序占着设备，而不是固件问题：

```bash
lsof /dev/ttyUSB0       # 查看当前占用进程
fuser -v /dev/ttyUSB0
```

关闭重复的 VOFA+ 窗口/实例或先断开旧连接，再重新打开串口即可；运行本工程的
SWD 调试脚本时也请先暂停串口抓取。
