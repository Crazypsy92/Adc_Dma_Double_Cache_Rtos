# STM32F103 ADC DMA 双缓冲 + FreeRTOS + OLED

基于 **STM32F103C8T6** 的裸机外设到 RTOS 应用示例：ADC1 以 **DMA 循环模式**采集
PA0/PA1 两路模拟量，通过 HT/TC 半传输中断实现 A/B 块双缓冲，由 FreeRTOS 任务做均值
与电压换算；板载 OLED + EC11 编码器提供监控/波形/控制菜单，并通过 VOFA+ FireWater
协议输出实时电压。

## 功能

- **ADC1 + DMA1_Channel1 循环双缓冲**
  - PA0 = ADC1_IN0、PA1 = ADC1_IN1；规则组 2 rank 扫描、连续转换、无限 DMA 请求。
  - 每通道在半区采 64 点，交错存储；DMA 一次搬运 2 通道 × 64 点 × 2 半区 = 256 个半字。
  - HT 中断（Buffer A 就绪）置 `EVT_ADC_HALF_CPLT`，TC 中断（Buffer B 就绪）置
    `EVT_ADC_FULL_CPLT`；ISR 只清标志、计数、`xEventGroupSetBitsFromISR()`。
  - 均值与电压换算在 ADC 任务中完成，ISR 中不做浮点/打印/阻塞操作。
- **FreeRTOS 任务**
  - `adc_task`（优先级 3，1 KB 栈）：等待事件组位，处理 A/B 半区，更新统计与波形环。
  - `ui_task`（优先级 2，1.5 KB 栈）：5 ms 节拍扫描按键/EC11，处理菜单、刷新 OLED、
    发送 VOFA+ 数据。
  - 定时器服务任务（优先级 4）由内核创建，供 `xEventGroupSetBitsFromISR()` 延迟置位。
- **OLED 菜单（EC11 编码器 + 按键）**
  - `ADC Monitor`：CH0/CH1 电压（mV）与原始均值、DMA 当前半区、A/B 处理块数、丢块
    估算、DMA 剩余/已写长度、DMA 错误数、运行时间。
  - `Wave View`：128×64 实时双通道波形（CH0 实线、CH1 点线），约 0.9 s 时间窗口；
    单击或长按返回主菜单。
  - `Control`：LED 开关、Vofa Plot 开关、清统计、串口打印统计。
  - `About`：MCU / RTOS / ADC / DMA / OLED 信息。
  - 操作：旋转 EC11 切换/调值，单击确认/进入/切换，长按返回；顶层长按进入桌面页，
    桌面页单击重新进入菜单。
- **VOFA+ FireWater 输出**：默认上电开启，每 100 ms 通过调试串口发送
  `ch0_mv,ch1_mv\n`（单位 mV）。

## 硬件接线

| 模块 | 信号 | 引脚 | 说明 |
| :--- | :--- | :--- | :--- |
| ADC | CH0 / CH1 | `PA0` / `PA1` | ADC1_IN0 / ADC1_IN1，模拟输入 |
| OLED (SSD1306 128×64) | SCL / SDA | `PB10` / `PB11` | I2C 地址 0x3C；默认软件 I2C，可切硬件 I2C2 |
| EC11 编码器 | A / B | `PA6` / `PA7` | TIM3 硬件正交编码器（4 倍频） |
| EC11 按键 | KEY | `PB0` | 上拉输入，低电平按下；菜单确认/返回 |
| 调试串口 | TX / RX | `PA9` / `PA10` | 默认 USART1，115200 8N1；`-DDEBUG_UART_PORT=2` 切到 USART2 `PA2/PA3` |
| KEY1 / KEY2 | 按键 | `PB12` / `PB14` | 板载按键，低电平有效（LED 开/关） |
| LED | LED | `PC13` | 低电平点亮，初始熄灭 |

> EC11 按键 PB0 由 `ec11_port.c` 初始化；KEY1/KEY2 由 `MX_GPIO_Init()` 初始化。
> 菜单的 LED 开关与 KEY1/KEY2 共用 PC13；同时操作会互相覆盖，按需保留一种即可。

## 软件架构

工程按 **Core / App / Components / BSP / Middlewares / Drivers** 分层，App 只调用下层
公开接口，每个源文件显式包含自己的依赖，不再使用聚合的 `bsp_includes.h`。详细分层、
CMake 目标和并发约定见 [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)。

```text
├── App/                           # 应用层：任务、菜单业务、VOFA+ 输出（CMake: app）
│   ├── Inc/  app_menu.h freertos_task.h vofa_plot.h
│   └── Src/  app_menu.c freertos_task.c vofa_plot.c
├── Components/                    # 无硬件依赖的通用组件
│   ├── Inc/  multi_button.h oled.h oled_data.h free_menu.h menu_hal.h
│   ├── Src/  multi_button.c oled.c oled_data.c free_menu.c menu_hal.c
│   └── CMakeLists.txt             # target: button（按键状态机）、components（UI）
├── BSP/                           # 板级支持：引脚、I2C、OLED 端口、ADC DMA（CMake: bsp）
│   ├── Inc/  debug_uart.h delay.h key_port.h ec11_port.h
│   │         i2c_interface.h oled_port.h adc_double_cache.h
│   ├── Src/  delay.c key_port.c ec11_port.c i2c_interface.c
│   │         oled_port.c adc_double_cache.c
│   └── CMakeLists.txt
├── Config/Inc/freertos_config.h   # FreeRTOS 裁剪配置
├── Core/                          # CubeMX 生成：时钟、外设初始化、中断入口
├── Middlewares/FreeRTOS/          # FreeRTOS V11.3.3（CMake: freertos）
├── Drivers/                       # ST CMSIS + STM32F1 HAL/LL
├── cmake/                         # 工具链与 CubeMX 源文件清单
├── docs/
│   ├── ARCHITECTURE.md            # 架构与并发说明
│   └── hw_verify/                 # 实板烧录/验证记录
├── CMakeLists.txt                 # 顶层：构建选项、链接、生成 .bin
├── CMakePresets.json              # Debug / Release Ninja 预设
├── STM32F103xx_FLASH.ld
└── startup_stm32f103xb.s
```

依赖方向：`App → Components → BSP → FreeRTOS / STM32CubeMX`，其中通用按键状态机
`button` 被 BSP 使用。中断入口位于 `Core/Src/stm32f1xx_it.c`，ADC 处理只调用
`adc_double_cache` 提供的 `ADC_DMA_Double_IRQHandler()`。

## 构建

依赖：`cmake >= 3.22`、`ninja`、`arm-none-eabi-gcc`（含 newlib，验证版本 14.2.1）。

```bash
cmake --preset Debug
cmake --build --preset Debug

# 可选：Release
cmake --preset Release
cmake --build --preset Release

# 可选：OLED 改用硬件 I2C2（PB10/PB11）
cmake --preset Debug -DOLED_I2C_BACKEND=HARD
cmake --build --preset Debug

# 可选：调试串口改到 USART2（PA2/PA3）
cmake --preset Debug -DDEBUG_UART_PORT=2
cmake --build --preset Debug
```

产物：`build/Debug/Adc_Dma_Double_Cache_Rtos.elf` 与同目录 `.bin`。
各层先编译为静态库，由顶层链接；链接脚本、内存打印和 `.bin` 生成均自动执行。

本地构建结果（GCC 14.2.1，0 warning / 0 error）：

```text
Debug:   RAM 17,112 B / 20,480 B (83.55%)   FLASH 37,892 B / 65,536 B (57.82%)
Release: RAM 17,112 B / 20,480 B (83.55%)   FLASH 34,100 B / 65,536 B (52.03%)
```

> 以上为构建/链接结果。2026-12-27 已使用 ST-Link 烧录并通过 OpenOCD `verify`：
> A/B 块计数与 HT/TC 中断计数一致增长（如 9,025 / 9,026）、`dma_errors=0`、`Missed=0`；
> 通过 SWD 注入 EC11/按键事件可进入 `ADC Monitor`/`Wave View`，解码 OLED 显存可见
> 实时数据；接 CH340（`/dev/ttyUSB0`，115200）后 USART1 PA9/PA10 上电日志、
> 菜单 `Control -> Print` 统计输出与 VOFA+ 连续数据行均正常。
> 详细记录见 [`docs/hw_verify/2026-12-27_board_test.md`](docs/hw_verify/2026-12-27_board_test.md)。

## 运行方式

上电后进入 `ADC RTOS` 主菜单：

- 旋转 EC11 选择 `ADC Monitor` / `Wave View` / `Control` / `About`，单击进入。
- `ADC Monitor` 每 100 ms 刷新，菜单 HAL 做差分刷新，不会整屏无差别重刷。
- `Control -> Print` 通过调试串口输出当前统计。
- 波形查看：VOFA+ 打开调试串口，数据引擎选 **FireWater**，每 100 ms 收到一行
  `ch0_mv,ch1_mv`。若要用串口看 `Print` 文本，可先在 `Control -> Vofa Plot` 关闭数据流。
- 长按返回上一级；顶层长按进入桌面页，单击返回主菜单。

## 设计要点

- **HAL 时基与 RTOS 节拍分离**：HAL 时基使用 TIM4，SysTick 交给 FreeRTOS，避免双重
  节拍处理；DMA 中断使用抢占优先级 5，满足 `FromISR` API 的优先级约束。
- **TC 事件修正**：参考工程 TC 分支曾误置 `EVT_ADC_HALF_CPLT`，此处修正为
  `EVT_ADC_FULL_CPLT`。
- **整数化数据处理**：ADC 任务内用整数累加求平均（`raw * 3300 / 4095`），不在 ISR
  中做浮点运算。
- **显示解耦**：`Components/menu_hal.c` 通过 `MenuDisplay` 函数表适配屏幕；
  换屏时不需要改菜单逻辑。
- **配置开关**：`DEBUG_UART_PORT`、`OLED_I2C_BACKEND` 由顶层 CMake 选项控制，
  并传播到 BSP/App 与 CubeMX 外设初始化代码。

## 串口占用排查

VOFA+ / 串口助手同一时间只能有一个进程打开 `/dev/ttyUSB0`。如果 VOFA+ 报
`SerialInterface - Permission error while locking the device`，通常是已有 VOFA+
实例或其他串口程序占着设备：

```bash
lsof /dev/ttyUSB0       # 查看占用进程
fuser -v /dev/ttyUSB0
```

关闭重复的 VOFA+ 窗口/实例或先断开旧连接后再打开。运行 SWD 调试脚本时也请先暂停
串口抓取。

## 许可证

- 本项目代码：MIT License，见 [`LICENSE`](LICENSE)。
- `Middlewares/FreeRTOS/`：FreeRTOS MIT License，见其目录内许可证文件。
- `Drivers/`：STMicroelectronics CMSIS/HAL 许可，见各目录内 LICENSE 文件。
- `Components/`：`multi_button`（Copyright (c) 2016 Zibin Zheng）与 `free_menu`
  （原版 Copyright (c) 2025 AdamLoong）按各自 MIT 许可使用，文件头保留原版权声明。
