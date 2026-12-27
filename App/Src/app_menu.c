/**
 * @file app_menu.c
 * @brief OLED 菜单应用（EC11 硬件编码器 + 128x64 OLED）
 * @details 菜单结构：
 *            ADC Monitor : CH0/CH1 平均值(mV/raw)、当前 DMA 半区、块计数、
 *                          丢块估算、DMA 剩余/已写、DMA 错误、运行时间
 *            Wave View   : 128x64 OLED 实时双通道波形（CH0 实线 / CH1 点线）
 *            Control     : LED 开关、Vofa Plot、清统计、串口打印统计
 *            About       : MCU / RTOS / ADC / OLED 信息
 *          刷新策略：仅在 ADC 页以 100 ms 节流标脏，菜单 HAL 只刷变化页列。
 */
#include "app_menu.h"

#include <stdio.h>
#include <stdbool.h>
#include "main.h"
#include "delay.h"
#include "ec11_port.h"
#include "multi_button.h"
#include "oled.h"
#include "free_menu.h"
#include "menu_hal.h"
#include "adc_double_cache.h"
#include "vofa_plot.h"

/* ===================== 绑定到菜单的业务参数 ===================== */
static bool s_led_on = false;
static bool s_vofa_on = (VOFA_PLOT_DEFAULT_ENABLED != 0U);
static bool s_wave_mode = false;
static uint32_t s_wave_last_draw = 0U;
static Button s_ec11_btn;
static volatile uint8_t s_single_click = 0U;
static volatile uint8_t s_long_press   = 0U;

/* ===================== 菜单对象/项 ===================== */
static Menu s_menu_main;
static Menu s_menu_adc;
static Menu s_menu_control;
static Menu s_menu_about;

/* ===================== 回调与取值 ===================== */
static void on_led_change(bool on)
{
    if (on) LL_GPIO_ResetOutputPin(led_GPIO_Port, led_Pin);
    else    LL_GPIO_SetOutputPin(led_GPIO_Port, led_Pin);
}

static void on_vofa_change(bool on)
{
    VofaPlot_SetEnabled(on ? 1U : 0U);
    menu_mark_dirty();
}

static void on_reset_stats(void)
{
    ADC_RTOS_ResetStats();
    menu_mark_dirty();
}

static void on_print_stats(void)
{
    uint32_t rem = 0U, writ = 0U;
    uint8_t buf = ADC_Get_DMA_Status(&rem, &writ);

    printf("\r\n===== ADC DMA Double Buffer Stats =====\r\n");
    printf("CH0: raw=%u  mv=%u\r\n",
           (unsigned)adc_double_sys.ch0_raw, (unsigned)adc_double_sys.ch0_mv);
    printf("CH1: raw=%u  mv=%u\r\n",
           (unsigned)adc_double_sys.ch1_raw, (unsigned)adc_double_sys.ch1_mv);
    printf("Blocks: A=%lu B=%lu  IRQ: HT=%lu TC=%lu\r\n",
           (unsigned long)adc_double_sys.blocks_a,
           (unsigned long)adc_double_sys.blocks_b,
           (unsigned long)adc_double_sys.ht_irqs,
           (unsigned long)adc_double_sys.tc_irqs);
    printf("DMA: rem=%lu written=%lu active=%s  errors=%lu\r\n",
           (unsigned long)rem, (unsigned long)writ,
           (buf == 0U) ? "A" : "B",
           (unsigned long)adc_double_sys.dma_errors);
    printf("Heap free: %u bytes\r\n", (unsigned)xPortGetFreeHeapSize());
    printf("=======================================\r\n");
}

static int32_t get_ch0_mv(void)  { return (int32_t)adc_double_sys.ch0_mv; }
static int32_t get_ch1_mv(void)  { return (int32_t)adc_double_sys.ch1_mv; }
static int32_t get_ch0_raw(void) { return (int32_t)adc_double_sys.ch0_raw; }
static int32_t get_ch1_raw(void) { return (int32_t)adc_double_sys.ch1_raw; }
static int32_t get_dma_err(void) { return (int32_t)adc_double_sys.dma_errors; }
static int32_t get_uptime(void)  { return (int32_t)(GetTick_ms() / 1000U); }

static int32_t get_dma_rem(void)
{
    uint32_t rem = 0U;
    (void)ADC_Get_DMA_Status(&rem, NULL);
    return (int32_t)rem;
}

static int32_t get_dma_written(void)
{
    uint32_t writ = 0U;
    (void)ADC_Get_DMA_Status(NULL, &writ);
    return (int32_t)writ;
}

static int32_t get_missed(void)
{
    uint32_t irq_total = adc_double_sys.ht_irqs + adc_double_sys.tc_irqs;
    uint32_t done      = adc_double_sys.blocks_a + adc_double_sys.blocks_b;
    return (irq_total > done) ? (int32_t)(irq_total - done) : 0;
}

static const char *get_active_text(void)
{
    uint32_t rem = 0U, writ = 0U;
    uint8_t buf = ADC_Get_DMA_Status(&rem, &writ);
    return (buf == 0U) ? "A" : "B";
}

static const char *get_blocks_text(void)
{
    static char buf[24];
    (void)snprintf(buf, sizeof(buf), "%lu/%lu",
                   (unsigned long)adc_double_sys.blocks_a,
                   (unsigned long)adc_double_sys.blocks_b);
    return buf;
}

/* ===================== OLED 波形页 ===================== */
static int16_t wave_y_from_mv(uint16_t mv)
{
    const int16_t top = 12;
    const int16_t bottom = 63;
    const int16_t height = (int16_t)(bottom - top);

    if (mv > 3300U)
    {
        mv = 3300U;
    }
    return (int16_t)(bottom - (int32_t)(((uint32_t)mv * (uint32_t)height) / 3300U));
}

static void wave_draw_screen(void)
{
    uint16_t w0[ADC_WAVE_POINTS];
    uint16_t w1[ADC_WAVE_POINTS];
    uint16_t count = 0U;
    char header[24];

    ADC_RTOS_GetWave(w0, w1, &count);

    OLED_Clear(&g_oled);

    (void)snprintf(header, sizeof(header), "C0%4u C1%4u",
                   (unsigned)adc_double_sys.ch0_mv,
                   (unsigned)adc_double_sys.ch1_mv);
    OLED_ShowString(&g_oled, 0, 0, header, OLED_6X8);

    /* 顶部基准线，分隔标题和曲线区 */
    OLED_DrawLine(&g_oled, 0, 11, 127, 11);

    if (count >= 2U)
    {
        for (uint16_t i = 1U; i < count; i++)
        {
            int16_t x0 = (int16_t)(((uint32_t)(i - 1U) * 127U) / (uint32_t)(count - 1U));
            int16_t x1 = (int16_t)(((uint32_t)i * 127U) / (uint32_t)(count - 1U));
            int16_t y0 = wave_y_from_mv(w0[i - 1U]);
            int16_t y1 = wave_y_from_mv(w0[i]);
            int16_t z0 = wave_y_from_mv(w1[i - 1U]);
            int16_t z1 = wave_y_from_mv(w1[i]);

            /* CH0：实线；CH1：点线，便于在同一单色屏上区分 */
            OLED_DrawLine(&g_oled, x0, y0, x1, y1);
            OLED_DrawPoint(&g_oled, x0, z0);
            OLED_DrawPoint(&g_oled, x1, z1);
        }
    }

    OLED_Update(&g_oled);
}

static void on_wave_enter(void)
{
    s_wave_mode = true;
    s_wave_last_draw = 0U;
    s_single_click = 0U;
    s_long_press = 0U;
    OLED_Clear(&g_oled);
    OLED_Update(&g_oled);
}

static void wave_task(uint32_t now)
{
    if (s_single_click || s_long_press)
    {
        s_single_click = 0U;
        s_long_press = 0U;
        s_wave_mode = false;
        /* 重新绑定显示适配器，使菜单 HAL 的影子显存失效，返回菜单时整屏刷新 */
        menu_hal_init_oled(&g_oled);
        menu_set_focus(&s_menu_main);
        menu_mark_dirty();
        return;
    }

    if ((now - s_wave_last_draw) >= 100U)
    {
        s_wave_last_draw = now;
        wave_draw_screen();
    }
}

/* ===================== 菜单定义 ===================== */
static MenuItem s_items_adc[] = {
    MENU_TITLE_ITEM("ADC DMA"),
    MENU_VALUE_ITEM("CH0",      get_ch0_mv,     "mV", NULL),
    MENU_VALUE_ITEM("CH1",      get_ch1_mv,     "mV", NULL),
    MENU_VALUE_ITEM("CH0 Raw",  get_ch0_raw,    "",   NULL),
    MENU_VALUE_ITEM("CH1 Raw",  get_ch1_raw,    "",   NULL),
    MENU_DYN_ITEM("DMA Buf",    get_active_text, NULL),
    MENU_DYN_ITEM("Blk A/B",    get_blocks_text, NULL),
    MENU_VALUE_ITEM("Missed",   get_missed,     "",   NULL),
    MENU_VALUE_ITEM("DMA Rem",  get_dma_rem,    "",   NULL),
    MENU_VALUE_ITEM("DMA Writ", get_dma_written,"",   NULL),
    MENU_VALUE_ITEM("DMA Err",  get_dma_err,    "",   NULL),
    MENU_VALUE_ITEM("Uptime",   get_uptime,     "s",  NULL),
    MENU_END_ITEM(),
};

static MenuItem s_items_control[] = {
    MENU_TITLE_ITEM("Control"),
    MENU_TOGGLE_ITEM("LED",       &s_led_on, on_led_change),
    MENU_TOGGLE_ITEM("Vofa Plot", &s_vofa_on, on_vofa_change),
    MENU_ACTION_ITEM("Reset Cnt", on_reset_stats),
    MENU_ACTION_ITEM("Print",     on_print_stats),
    MENU_END_ITEM(),
};

static MenuItem s_items_about[] = {
    MENU_TITLE_ITEM("About"),
    MENU_TEXT_ITEM("MCU",  "F103C8"),
    MENU_TEXT_ITEM("RTOS", "V11.3"),
    MENU_TEXT_ITEM("ADC",  "PA0/PA1"),
    MENU_TEXT_ITEM("DMA",  "Circular"),
    MENU_TEXT_ITEM("OLED", "128x64"),
    MENU_END_ITEM(),
};

static MenuItem s_items_main[] = {
    MENU_TITLE_ITEM("ADC RTOS"),
    MENU_SUBMENU_ITEM("ADC Monitor", &s_menu_adc),
    MENU_ACTION_ITEM("Wave View", on_wave_enter),
    MENU_SUBMENU_ITEM("Control",     &s_menu_control),
    MENU_SUBMENU_ITEM("About",       &s_menu_about),
    MENU_END_ITEM(),
};

/* ===================== EC11 按键（MultiButton） ===================== */
static uint8_t ec11_btn_level(uint8_t btn_id)
{
    (void)btn_id;
    return EC11_Read_KeyLevel();
}

static void ec11_btn_callback(Button *btn)
{
    ButtonEvent ev = button_get_event(btn);

    if (ev == BTN_SINGLE_CLICK)
    {
        s_single_click = 1U;
    }
    else if (ev == BTN_LONG_PRESS_START)
    {
        s_long_press = 1U;
    }
}

/* ===================== 初始化与任务 ===================== */
void AppMenu_Init(void)
{
    EC11_Init();

    button_init(&s_ec11_btn, ec11_btn_level, 0, 0);
    button_attach(&s_ec11_btn, BTN_SINGLE_CLICK,     ec11_btn_callback);
    button_attach(&s_ec11_btn, BTN_LONG_PRESS_START, ec11_btn_callback);
    button_start(&s_ec11_btn);

    menu_hal_init_oled(&g_oled);
    menu_hal_clear();
    menu_hal_flush();

    menu_init_widgets(&s_menu_adc,     s_items_adc);
    menu_init_widgets(&s_menu_control, s_items_control);
    menu_init_widgets(&s_menu_about,   s_items_about);
    menu_init_widgets(&s_menu_main,    s_items_main);
    menu_set_focus(&s_menu_main);

    menu_mark_dirty();
    menu_render();

    EC11_Reset();
    s_single_click = 0U;
    s_long_press   = 0U;
    s_led_on = false;
    s_vofa_on = (VOFA_PLOT_DEFAULT_ENABLED != 0U);
    s_wave_mode = false;
}

void AppMenu_Task(void)
{
    static uint32_t s_btn_tick = 0U;
    static uint32_t s_adc_tick = 0U;
    static bool     s_desk_init = false;
    uint32_t now = GetTick_ms();

    if ((now - s_btn_tick) >= 5U)
    {
        button_ticks();
        s_btn_tick = now;
    }

    int32_t diff = EC11_GetDiff();

    if (s_wave_mode)
    {
        (void)diff;
        wave_task(now);
        return;
    }

    Menu *m = menu_get_focus();

    if (m != NULL)
    {
        s_desk_init = false;

        while (diff > 0)
        {
            menu_event_inject_focus(MENU_EVENT_WHEEL_UP);
            diff--;
        }
        while (diff < 0)
        {
            menu_event_inject_focus(MENU_EVENT_WHEEL_DOWN);
            diff++;
        }

        if (s_single_click)
        {
            s_single_click = 0U;
            menu_event_inject_focus(MENU_EVENT_ENTER);
        }
        if (s_long_press)
        {
            s_long_press = 0U;
            menu_event_inject_focus(MENU_EVENT_BACK);
        }

        if (s_wave_mode)
        {
            return;
        }

        /* ADC 监控页：100 ms 节流标脏，其余页面事件驱动刷新 */
        if (menu_get_focus() == &s_menu_adc)
        {
            if ((now - s_adc_tick) >= 100U)
            {
                s_adc_tick = now;
                menu_mark_dirty();
            }
        }

        if (menu_is_dirty() && menu_get_focus() != NULL)
        {
            menu_render();
        }
    }
    else
    {
        /* 退出顶层菜单后的简洁桌面页 */
        if (!s_desk_init)
        {
            const MenuDisplay *disp = menu_hal_get_display();
            uint8_t fh = (disp != NULL) ? disp->cfg.font_height : 16U;

            menu_hal_clear();
            menu_hal_draw_string(0, 0, "ADC DMA RTOS");
            menu_hal_draw_string(0, fh, "Click Menu");
            menu_hal_flush();
            s_desk_init = true;
        }

        if (s_single_click || s_long_press)
        {
            s_single_click = 0U;
            s_long_press   = 0U;
            menu_set_focus(&s_menu_main);
        }
    }
}
