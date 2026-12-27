# 软件架构说明

本文描述固件的分层、模块职责、启动顺序和中断/任务并发约定。代码注释中使用
“任务上下文”“ISR 上下文”等术语时，含义与本文件一致。

## 1. 设计目标

- **单向依赖**：应用层只调用下层接口，驱动和组件不反向包含应用头文件。
- **CubeMX 代码隔离**：`Core/` 保留 CubeMX 生成的外设初始化代码，便于重新生成；
  业务逻辑放在 `App/`，板级适配放在 `BSP/`。
- **中断尽量短**：DMA 中断只清标志、计数并发出 RTOS 事件通知，均值计算放在任务中。
- **显示与硬件解耦**：菜单框架通过 `menu_hal` 的函数表访问屏幕，OLED 的引脚和
  I2C 时序只在 BSP 端口中出现。
- **一个模块一个头文件**：不再使用聚合的 `bsp_includes.h`，每个 `.c` 文件显式
  包含自己真正依赖的接口，修改依赖时更容易审查。

## 2. 分层与构建目标

```
                 ┌──────────────────────────────┐
                 │ Core/ (CubeMX + startup)     │
                 │ 时钟、外设初始化、中断向量   │
                 └──────────────┬───────────────┘
                                │ 调用 App/BSP 的公开接口
                 ┌──────────────▼───────────────┐
                 │ App/          CMake: app     │
                 │ 任务编排、菜单业务、VOFA+    │
                 └───────┬──────────────┬───────┘
                         │              │
          ┌──────────────▼─────┐  ┌────▼───────────────┐
          │ Components/        │  │ BSP/               │
          │ CMake: components  │  │ CMake: bsp         │
          │ OLED 核心/菜单框架 │  │ 引脚、I2C、ADC DMA │
          └───────┬────────────┘  └────┬───────┬───────┘
                  │                    │       │
                  │           ┌────────▼───┐ ┌─▼────────────┐
                  └──────────►│ button     │ │ FreeRTOS     │
                              │ 按键状态机 │ │ CMake:freertos│
                              └────────────┘ └──────┬───────┘
                                                     │ 读取
                                              Config/Inc/
                                            freertos_config.h
```

| 目录 / CMake target | 职责 | 允许依赖 |
| :--- | :--- | :--- |
| `Core/` | CubeMX 生成代码：时钟、GPIO/DMA/USART/ADC 初始化、中断入口、启动文件 | HAL/LL、App/BSP 公开接口 |
| `Drivers/`、`cmake/stm32cubemx/`（`STM32_Drivers`、`stm32cubemx`） | ST 官方 HAL/LL/CMSIS 及编译选项 | 无项目层依赖 |
| `Config/`（`freertos_config.h`） | FreeRTOS 裁剪配置，属于应用配置而非第三方源码 | — |
| `Middlewares/FreeRTOS/`（`freertos`） | FreeRTOS 内核、Cortex-M3 端口、`heap_4` | 读取 `Config/` |
| `Components/`（`button`、`components`） | 无硬件依赖的通用组件：`multi_button`、OLED 核心与字库、`free_menu`、`menu_hal` | `button` 无项目依赖；`components` 依赖 BSP 的 OLED 端口 |
| `BSP/`（`bsp`） | STM32F103C8T6 板级支持：延时、KEY/EC11、I2C、OLED 端口、ADC DMA 双缓冲 | `button`、FreeRTOS、STM32CubeMX |
| `App/`（`app`） | 应用任务、菜单页面与业务、VOFA+ 协议输出 | `components`、`bsp`、`button`、FreeRTOS、STM32CubeMX |
| 顶层可执行目标 | 链接各静态库并生成 `.elf` / `.bin` | `app`（依赖通过 PUBLIC 传播） |

> `button` 单独成库是因为 `BSP/Src/key_port.c` 和编码器按键使用 `multi_button`；
> 如果并入 `components`，会出现 `BSP -> components -> BSP` 的循环依赖。

## 3. 模块清单

### App

| 文件 | 职责 |
| :--- | :--- |
| `App/Src/freertos_task.c` | 创建 `adc_task`（优先级 3）和 `ui_task`（优先级 2）并启动调度器；定义任务栈预算 |
| `App/Src/app_menu.c` | 声明式菜单树、EC11/按键事件注入、ADC 监控页、OLED 波形页、控制页 |
| `App/Src/vofa_plot.c` | 每 100 ms 通过调试串口发送 `ch0_mv,ch1_mv\n`（FireWater 引擎） |

### BSP

| 文件 | 职责 |
| :--- | :--- |
| `BSP/Src/delay.c` | DWT 微秒延时、HAL/TIM4 毫秒时基、`printf` 底层输出 |
| `BSP/Src/key_port.c` | KEY1/KEY2 的 `multi_button` 绑定与单击动作 |
| `BSP/Src/ec11_port.c` | TIM3 硬件正交编码器解码与 EC11 按键电平 |
| `BSP/Src/i2c_interface.c` | 软件/硬件 I2C 统一接口 |
| `BSP/Src/oled_port.c` | SSD1306 的引脚、地址和 I2C 发送适配 |
| `BSP/Src/adc_double_cache.c` | ADC1 + DMA1_Channel1 循环双缓冲、事件组同步、A/B 块统计 |
| `BSP/Inc/debug_uart.h` | 调试串口硬件映射（由 `DEBUG_UART_PORT` 选择 USART1/2） |

### Components

| 文件 | 职责 |
| :--- | :--- |
| `Components/Src/multi_button.c` | 按键消抖、短按/长按/连按事件状态机（原版 MIT） |
| `Components/Src/free_menu.c` | 菜单焦点、滚动、事件分发和声明式控件 |
| `Components/Src/menu_hal.c` | 显示操作函数表与内置 SSD1306 适配器 |
| `Components/Src/oled.c` | OLED 绘图、显存差分刷新 |
| `Components/Src/oled_data.c` | 字库与图标点阵数据 |

## 4. 启动顺序

`Core/Src/main.c` 的顺序固定如下，前后存在依赖关系：

1. `HAL_Init()`：复位 Flash 接口并初始化 HAL；工程的 `HAL_InitTick()` 已改用 TIM4
   产生 1 ms 节拍（抢占优先级 15），不使用 SysTick 作为 HAL tick。
2. `SystemClock_Config()`：HSE 9 倍频至 72 MHz，AHB=72 MHz、APB1=36 MHz、
   APB2=72 MHz；ADC 时钟为 PCLK2/6 = 12 MHz；按新主频重新配置 TIM4 HAL tick。
3. `MX_GPIO_Init()`、`MX_DMA_Init()`、调试串口初始化、`MX_ADC1_Init()`。
4. `DWT_Init()`、`KEY_Init()`、`OLED_Init()` 等 BSP/显示初始化；
   OLED 前延时 100 ms 等待模块上电稳定。
5. `ADC_RTOS_Init()` 创建事件组并清零统计；`AppMenu_Init()` 建菜单树；
   `VofaPlot_Init()` 记录起始节拍。
6. `freertos_start()` 创建任务并启动调度器；SysTick 随后供 FreeRTOS 系统节拍使用，
   `main()` 不再返回。

调度器启动前不能使用 `vTaskDelay()` 等依赖调度器的接口；`Delay_ms()` 会自动判断，
调度器未运行时走 HAL tick 忙等，已运行时走 `vTaskDelay()`。

## 5. ADC 双缓冲数据流

1. `ADC_RTOS_Init()`：清零 `dma_buffer`、计数器和波形环，创建事件组。
2. `ADC_RTOS_Start()`（由 `adc_task` 在任务上下文调用）：重新配置 DMA1_Channel1
   为循环模式、外设到存储器、半字宽度，长度 `ADC_FULL_BUF_SIZE=256`；
   使能 HT/TC/TE 中断并启动 ADC 连续转换和无限 DMA 请求。
3. DMA 写满前半区 A 时触发 HT 中断，写满后半区 B 时触发 TC 中断。
4. `ADC_DMA_Double_IRQHandler()` 只做：清 HT/TC/TE 标志、中断计数，
   用 `xEventGroupSetBitsFromISR()` 置 `EVT_ADC_HALF_CPLT` / `EVT_ADC_FULL_CPLT`。
5. `adc_task` 在 `xEventGroupWaitBits()` 中等待事件，退出时自动清除已处理位；
   分别对 A/B 半区按 `CH0, CH1, ...` 交错求平均，换算毫伏，更新统计和波形环。
6. UI 任务读取最近统计行和 `ADC_RTOS_GetWave()` 的副本，不直接操作 DMA 缓冲。

关键常量（`BSP/Inc/adc_double_cache.h`）：

- 每通道每半区 64 个采样，交错后每半区 128 个 `uint16_t`，全长 256 个半字；
- 每次 HT/TC 事件间隔约 0.9 ms（2 通道 × 64 个序列 ≈ 0.9 ms）；
- 波形环每 16 个半区块抽取 1 点，约 14 ms/点，64 点窗口约 0.9 s。

中断优先级约定：

- `DMA1_Channel1_IRQn` 抢占优先级 5，数值不小于
  `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`（5），因此可以在 ISR 中调用
  FreeRTOS 的 `FromISR` API；`xEventGroupSetBitsFromISR()` 依赖定时器服务任务完成
  延迟置位，所以 `configUSE_TIMERS` 必须为 1。
- HAL tick 使用 TIM4，抢占优先级 15（`TICK_INT_PRIORITY`），只调用 `HAL_IncTick()`，
  不调用 FreeRTOS API；SysTick 交给 FreeRTOS（`xPortSysTickHandler`）。
- 中断处理函数中禁止 `printf`、浮点运算、`vTaskDelay()` 或等待信号量。

## 6. 任务与数据所有权

| 执行上下文 | 周期/触发 | 做什么 | 不做什么 |
| :--- | :--- | :--- | :--- |
| `DMA1_Channel1_IRQHandler` | ADC 半区事件 | 清标志、ISR 计数、置事件位 | 不做均值/电压换算、不打印 |
| `adc_task`（优先级 3） | 事件驱动 | 处理 A/B 块、更新统计和波形环 | 不刷 OLED、不打印串口 |
| `ui_task`（优先级 2） | 5 ms 节拍 | 菜单、按键/编码器、OLED 刷新、VOFA+ 发送 | 不直接读 DMA 缓冲 |
| 定时器服务任务（优先级 4，内核） | 延迟函数调用 | 完成 `FromISR` 事件组置位 | 不运行业务逻辑 |

- ADC 统计字段是 `volatile`，单个 16/32 位读写具有原子性；菜单读取多个字段时
  可能跨块，属于监控用途，不用于控制闭环。
- 波形环由 ADC 任务写入、UI 任务通过 `ADC_RTOS_GetWave()` 在临界区内复制，避免读到
  半更新的数组。
- `AppMenu_*`、`VofaPlot_*` 只能在 UI 任务上下文调用；`ADC_RTOS_Start/Stop` 应在任务
  上下文调用。`ADC_RTOS_Init()` 在调度器启动前调用，此时不允许阻塞。

## 7. 移植与新模块放置

- **换引脚/换板子**：只改 `Core/` 的 CubeMX 引脚定义和 `BSP/Inc/` 的端口映射、初始化；
  `Components/` 和菜单业务不用改。
- **换屏幕**：实现新的 `MenuDisplayOps` 并绑定到 `menu_hal`；菜单框架不依赖 OLED。
- **新增业务**：放在 `App/`，通过 BSP/Components 的公开头文件访问资源；需要新的硬件
  能力时先在 BSP 提供清晰接口，不要在 App 里直接写寄存器。
- **不要包含**：任何项目源码都不要再用 `bsp_includes.h`；显式包含所需头文件，避免
  层间依赖被“万能头文件”掩盖。

## 8. 构建目标与产物

```bash
cmake --preset Debug
cmake --build --preset Debug

# 可选配置
cmake --preset Debug -DDEBUG_UART_PORT=2
cmake --preset Debug -DOLED_I2C_BACKEND=HARD
```

配置后各层编译为静态库（`libapp.a`、`libbsp.a`、`libcomponents.a`、`libbutton.a`、
`libfreertos.a`），顶层链接成 `build/<config>/Adc_Dma_Double_Cache_Rtos.elf`，并在
链接后生成同名 `.bin`。所有配置都通过顶层 CMake 选项传入；`DEBUG_UART_PORT` 会同步
作用到 BSP/App 与 CubeMX 的 `usart.c`，`OLED_I2C_BACKEND=HARD` 会定义
`OLED_I2C_BACKEND_SOFT=0`。

## 9. 编码约定

- 文件头使用 `@file/@brief` 说明职责；公开函数、结构体字段和关键常量使用 Doxygen
  注释，尤其注明调用上下文、阻塞性和中断安全性。
- 函数名采用模块前缀（`ADC_RTOS_`、`VofaPlot_`、`AppMenu_`），内部函数加 `static`；
  局部变量在首次使用前声明，C11/GNU11 编译。
- 不在中断中使用阻塞 API；共享统计必须用 `volatile` 或临界区保护。
- 生成的 `Core/` 文件保持 CubeMX `USER CODE BEGIN/END` 区域，用户逻辑优先放在
  `App/`、`BSP/`，避免重新生成时丢失。
