/**
 * =====================================================================
 *  main.c —— Курсовая работа, Вариант 10
 *  Цифровой делитель частоты с программируемым коэффициентом деления
 *  (数字分频器，可编程分频比)
 *
 *  MCU: STM32F429ZI (NUCLEO-144), bare-metal CMSIS (无 HAL)
 *
 *  ── 引脚接线 ─────────────────────────────────────────────────────────
 *   PB6   TIM4_CH1   测试输入信号输出 (~100 Hz)，飞线到 PA0
 *   PA0   TIM2_ETR   计数输入（接收输入脉冲）
 *   PA1   ADC1_IN1   电位器中间抽头（改变分频比）
 *   PB14  GPIO 输出   输出信号状态 → 板载红色 LED
 *   PC13  板载按键 B1  复位计数（高电平有效）
 *   PC0   外接按键     切换模式（低电平有效）
 *
 *  ── 功能 ─────────────────────────────────────────────────────────────
 *   1) TIM2 在外部时钟模式下对 PA0 的输入脉冲计数
 *   2) 每计满 N 个输入脉冲，TIM2 溢出 → 翻转 PB14（输出信号）
 *   3) 电位器经 ADC 设定分频比 N（1..8）
 *   4) 输出信号状态实时反映在 LED 上
 *   5) PC13 按下 → 计数清零
 *   6) PC0 循环切换模式：0=电位器比值, 1=固定 ÷2, 2=固定 ÷4
 *
 *  输出频率 f_out = f_in / (2*N)（每次溢出翻转一次，周期为 2N 个输入脉冲）
 *
 *  ── MCUViewer / STMViewer 观测变量 ───────────────────────────────────
 *   全局 volatile 变量（可在调试器里按名字添加为曲线）：
 *     g_in_level   — 输入信号电平 (PB6)
 *     g_out_level  — 输出信号电平 (PB14)
 *     g_coeff      — 当前分频比 (1..8)
 *     g_mode       — 当前模式 (0/1/2)
 *     g_adc_raw    — 电位器 ADC 原始值 (0..4095)
 *     g_heartbeat  — 心跳计数（确认程序在跑）
 * =====================================================================
 */
#include "stm32f4xx.h"

/* ---- 引脚定义 ---- */
#define OUT_LED_PIN     14U   /* PB14 */
#define RESET_BTN_PIN   13U   /* PC13, 板载按键, 高电平有效 */
#define MODE_BTN_PIN    0U    /* PC0,  外接按键, 低电平有效 */
#define ADC_CHANNEL     1U    /* PA1 = ADC1_IN1 */
#define SIG_PIN         6U    /* PB6 = TIM4_CH1 */

/* ---- 分频比范围 ---- */
#define COEFF_MIN       1U
#define COEFF_MAX       8U

/* ---- 系统时钟：复位后默认 HSI 16 MHz ---- */
#define HSI_FREQ        16000000UL

/* ---- MCUViewer / STMViewer 观测变量（全局 volatile，ELF 中可按名字找到） ---- */
volatile uint32_t g_coeff     = 8U;   /* 当前分频比 1..8 */
volatile uint32_t g_mode      = 0U;   /* 模式: 0=电位器, 1=÷2, 2=÷4 */
volatile uint32_t g_adc_raw   = 0U;   /* 电位器 ADC 原始值 0..4095 */
volatile uint32_t g_in_level  = 0U;   /* 输入信号电平 (PB6) */
volatile uint32_t g_out_level = 0U;   /* 输出信号电平 (PB14) */
volatile uint32_t g_heartbeat = 0U;   /* 心跳计数（确认在运行） */
volatile uint32_t g_coeff_cand   = 0U;   /* 滤波候选分频比（观测用） */

/* ---- 电位器滤波参数 ---- */
#define ADC_AVG_COUNT    16U   /* 每次平均 16 次 ADC 转换 */
#define ADC_SMOOTH_SHIFT 4U    /* 指数平滑：每轮 (avg-sm)>>4，时间常数约 16 ms */
#define ADC_HYST         110U  /* 分频比切换的 ADC 迟滞带（约 0.09 V） */

static uint32_t s_adc_sm = 0U;
static uint32_t s_n1_cnt = 0U;   /* N=1 时记录上次的 TIM2->CNT 值 */

/* =====================================================================
 * 翻转输出信号（PB14）
 * ===================================================================== */
static void toggle_output(void)
{
    if (GPIOB->ODR & (1UL << OUT_LED_PIN)) {
        GPIOB->BSRR = (1UL << (OUT_LED_PIN + 16U));  /* 灭 */
        g_out_level = 0UL;
    } else {
        GPIOB->BSRR = (1UL << OUT_LED_PIN);          /* 亮 */
        g_out_level = 1UL;
    }
}

/* =====================================================================
 * 处理 TIM2 溢出：翻转输出信号（PB14）
 * ===================================================================== */
static void process_tim2(void)
{
    g_in_level = (GPIOB->IDR & (1UL << SIG_PIN)) ? 1UL : 0UL;

    if (g_coeff <= 1U) {
        /* N=1 特例：ARR=0 时 TIM2 不计数，改用 ARR=1 + CNT 变化检测，
           每个输入脉冲 CNT 在 0/1 间翻转，检测到变化就翻转输出 */
        uint32_t cnt = TIM2->CNT & 1U;
        if (cnt != s_n1_cnt) {
            s_n1_cnt = cnt;
            toggle_output();
        }
        if (TIM2->SR & TIM_SR_UIF) {
            TIM2->SR &= ~TIM_SR_UIF;                 /* 丢弃每 2 脉冲的溢出 */
        }
    } else if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;
        toggle_output();
    }
}

/* =====================================================================
 * 毫秒延时（SysTick 轮询）；阻塞期间也继续处理分频输出
 * ===================================================================== */
static void delay_ms(uint32_t ms)
{
    SysTick->LOAD = (HSI_FREQ / 1000UL) - 1UL;
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms--) {
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0UL) {
            process_tim2();
        }
    }
    SysTick->CTRL = 0UL;
}

/* =====================================================================
 *  GPIO 初始化
 * ===================================================================== */
static void gpio_init(void)
{
    /* 时钟使能 */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    (void)RCC->AHB1ENR;

    /* PB14 输出（推挽） */
    GPIOB->MODER   &= ~(3UL << (2U * OUT_LED_PIN));
    GPIOB->MODER   |=  (1UL << (2U * OUT_LED_PIN));
    GPIOB->OTYPER  &= ~(1UL << OUT_LED_PIN);
    GPIOB->BSRR     = (1UL << (OUT_LED_PIN + 16U));   /* 初始熄灭 */
    g_out_level     = 0UL;

    /* PC13 输入 + 下拉（板载按键，高电平=按下） */
    GPIOC->MODER &= ~(3UL << (2U * RESET_BTN_PIN));
    GPIOC->PUPDR &= ~(3UL << (2U * RESET_BTN_PIN));
    GPIOC->PUPDR |=  (2UL << (2U * RESET_BTN_PIN));

    /* PC0 输入 + 上拉（外接按键，低电平=按下） */
    GPIOC->MODER &= ~(3UL << (2U * MODE_BTN_PIN));
    GPIOC->PUPDR &= ~(3UL << (2U * MODE_BTN_PIN));
    GPIOC->PUPDR |=  (1UL << (2U * MODE_BTN_PIN));
}

/* =====================================================================
 *  ADC 初始化（单次转换，ADC1_IN1 = PA1）
 * ===================================================================== */
static void adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    /* PA1 模拟输入 */
    GPIOA->MODER |= (3UL << (2U * 1U));

    ADC1->CR1   = 0UL;                       /* 12 位, 非扫描 */
    ADC1->CR2   = 0UL;                       /* 单次, 软件触发 */
    ADC1->SMPR2 = (7UL << 3U);               /* 通道1 采样 480 周期 */
    ADC1->SQR1  = 0UL;                       /* 序列长度 1 */
    ADC1->SQR3  = ADC_CHANNEL;               /* 第 1 个转换 = 通道 1 */
    ADC1->CR2  |= ADC_CR2_ADON;              /* 上电 */
    delay_ms(1);                             /* 稳定时间 */
}

/* 读取一次 ADC */
static uint32_t adc_read(void)
{
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while ((ADC1->SR & ADC_SR_EOC) == 0UL) { }
    return ADC1->DR;
}

/* 电位器 ADC 平均滤波：连续转换 ADC_AVG_COUNT 次取平均 */
static uint32_t adc_read_avg(void)
{
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < ADC_AVG_COUNT; i++) {
        sum += adc_read();
    }
    return sum / ADC_AVG_COUNT;
}

/* 电位器滤波：16 次平均 + 指数平滑（减小抖动） */
static uint32_t adc_smooth(void)
{
    uint32_t avg = adc_read_avg();
    if (s_adc_sm == 0U) {
        s_adc_sm = avg;                       /* 首次直接采用 */
    } else {
        int32_t diff = (int32_t)avg - (int32_t)s_adc_sm;
        s_adc_sm = (uint32_t)((int32_t)s_adc_sm + (diff >> ADC_SMOOTH_SHIFT));
    }
    return s_adc_sm;
}

/* =====================================================================
 *  TIM4 初始化：PB6 输出 ~100 Hz 测试方波（模拟输入脉冲源）
 *  16 MHz / 16 / 10000 = 100 Hz
 * ===================================================================== */
static void tim4_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

    /* PB6 → AF2 (TIM4_CH1) */
    GPIOB->MODER &= ~(3UL << (2U * SIG_PIN));
    GPIOB->MODER |=  (2UL << (2U * SIG_PIN));
    GPIOB->AFR[0] &= ~(0xFUL << (4U * SIG_PIN));
    GPIOB->AFR[0] |=  (2UL << (4U * SIG_PIN));

    TIM4->PSC   = 15U;                       /* 16 MHz / 16 = 1 MHz */
    TIM4->ARR   = 9999U;                     /* 1 MHz / 10000 = 100 Hz */
    TIM4->CCR1  = 5000U;                     /* 50% 占空比 */
    TIM4->CCMR1 = TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE;
    TIM4->CCER |= TIM_CCER_CC1E;
    TIM4->EGR  = TIM_EGR_UG;                 /* 立即装载影子寄存器 */
    TIM4->CR1  |= TIM_CR1_ARPE | TIM_CR1_CEN;
}

/* =====================================================================
 *  TIM2 初始化：外部时钟模式 2，对 PA0 (ETR) 输入上升沿计数
 * ===================================================================== */
static void tim2_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    /* PA0 → AF1 (TIM2_ETR) */
    GPIOA->MODER &= ~(3UL << (2U * 0U));
    GPIOA->MODER |=  (2UL << (2U * 0U));
    GPIOA->AFR[0] &= ~0xFUL;
    GPIOA->AFR[0] |=  0x1UL;

    TIM2->PSC  = 0U;                         /* 外部脉冲不分频 */
    TIM2->ARR  = (g_coeff <= 1U) ? 1U : (g_coeff - 1U); /* N=1 见 apply_coeff 说明 */
    TIM2->CNT  = 0U;
    /* 外部时钟模式 2：ECE=1，直接对 ETR 上升沿计数 */
    TIM2->SMCR = TIM_SMCR_ECE;
    TIM2->CR1  = TIM_CR1_CEN;                /* 启动计数 */
}

/* =====================================================================
 *  应用新的分频比（改变 ARR 并复位计数器）
 * ===================================================================== */
static void apply_coeff(uint32_t c)
{
    if (c < COEFF_MIN) c = COEFF_MIN;
    if (c > COEFF_MAX) c = COEFF_MAX;
    if (c == g_coeff) return;

    g_coeff = c;
    TIM2->CR1 &= ~TIM_CR1_CEN;       /* 暂停计数，避免改 ARR 期间漏/多计 */
    /* N=1 时 ARR=0 定时器不计数，改用 ARR=1 + CNT 变化检测（见 process_tim2） */
    TIM2->ARR = (c <= 1U) ? 1U : (c - 1U);
    TIM2->CNT = 0U;
    s_n1_cnt  = 0U;
    TIM2->SR &= ~TIM_SR_UIF;         /* 丢弃改比值前的残留溢出 */
    TIM2->CR1 |= TIM_CR1_CEN;
}

/* =====================================================================
 *  主函数
 * ===================================================================== */
int main(void)
{
    gpio_init();
    adc_init();
    tim4_init();          /* 启动测试信号发生器 */
    tim2_init();          /* 启动脉冲计数 */

    for (;;) {
        /* ---------- 1) 处理计数溢出：翻转输出（分频动作） ---------- */
        process_tim2();
        g_heartbeat++;

        /* ---------- 2) 分频比：电位器或固定模式 ---------- */
        if (g_mode == 0U) {
            uint32_t adc = adc_smooth();
            g_adc_raw = adc;
            /* 0..4095 → 1..8 候选分频比 */
            uint32_t c = COEFF_MIN + (adc * (COEFF_MAX - COEFF_MIN)) / 4095U;
            g_coeff_cand = c;
            /* 迟滞：只有平滑后的 ADC 越过当前分频比区间边界 ±ADC_HYST
               才切换分频比，避免抖动使 g_coeff 反复变化、TIM2 计数被反复清零 */
            uint32_t lo = (g_coeff > COEFF_MIN) ? ((g_coeff - 1U) * 4095U / (COEFF_MAX - COEFF_MIN)) : 0U;
            uint32_t hi = (g_coeff < COEFF_MAX) ? (g_coeff * 4095U / (COEFF_MAX - COEFF_MIN)) : 4095U;
            if (c > g_coeff) {
                if (adc >= hi + ADC_HYST) apply_coeff(c);
            } else if (c < g_coeff) {
                if (adc + ADC_HYST <= lo) apply_coeff(c);
            }
        } else {
            apply_coeff((g_mode == 1U) ? 2U : 4U);
        }

        /* ---------- 3) 复位按键（高电平有效） ---------- */
        if (GPIOC->IDR & (1UL << RESET_BTN_PIN)) {
            TIM2->CNT = 0U;
        }

        /* ---------- 4) 模式按键（低电平有效，消抖+边沿） ---------- */
        if ((GPIOC->IDR & (1UL << MODE_BTN_PIN)) == 0U) {
            delay_ms(20U);
            if ((GPIOC->IDR & (1UL << MODE_BTN_PIN)) == 0U) {
                g_mode = (g_mode + 1U) % 3U;
                while ((GPIOC->IDR & (1UL << MODE_BTN_PIN)) == 0U) {
                    process_tim2();
                }
                delay_ms(20U);
            }
        }
    }
}
