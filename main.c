#include "stm32f4xx.h"

#define OUT_LED_PIN     14U
#define RESET_BTN_PIN   13U
#define MODE_BTN_PIN    0U
#define ADC_CHANNEL     1U
#define SIG_PIN         6U

#define COEFF_MIN       1U
#define COEFF_MAX       8U

#define HSI_FREQ        16000000UL

volatile uint32_t g_coeff     = 8U;
volatile uint32_t g_mode      = 0U;
volatile uint32_t g_adc_raw   = 0U;
volatile uint32_t g_in_level  = 0U;
volatile uint32_t g_out_level = 0U;
volatile uint32_t g_heartbeat = 0U;
volatile uint32_t g_coeff_cand = 0U;

#define ADC_AVG_COUNT    16U
#define ADC_SMOOTH_SHIFT 4U
#define ADC_HYST         110U

static uint32_t s_adc_sm = 0U;
static uint32_t s_n1_cnt = 0U;

static void toggle_output(void)
{
    if (GPIOB->ODR & (1UL << OUT_LED_PIN)) {
        GPIOB->BSRR = (1UL << (OUT_LED_PIN + 16U));
        g_out_level = 0UL;
    } else {
        GPIOB->BSRR = (1UL << OUT_LED_PIN);
        g_out_level = 1UL;
    }
}

static void process_tim2(void)
{
    g_in_level = (GPIOB->IDR & (1UL << SIG_PIN)) ? 1UL : 0UL;

    if (g_coeff <= 1U) {
        uint32_t cnt = TIM2->CNT & 1U;
        if (cnt != s_n1_cnt) {
            s_n1_cnt = cnt;
            toggle_output();
        }
        if (TIM2->SR & TIM_SR_UIF) {
            TIM2->SR &= ~TIM_SR_UIF;
        }
    } else if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;
        toggle_output();
    }
}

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

static void gpio_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    (void)RCC->AHB1ENR;

    GPIOB->MODER   &= ~(3UL << (2U * OUT_LED_PIN));
    GPIOB->MODER   |=  (1UL << (2U * OUT_LED_PIN));
    GPIOB->OTYPER  &= ~(1UL << OUT_LED_PIN);
    GPIOB->BSRR     = (1UL << (OUT_LED_PIN + 16U));
    g_out_level     = 0UL;

    GPIOC->MODER &= ~(3UL << (2U * RESET_BTN_PIN));
    GPIOC->PUPDR &= ~(3UL << (2U * RESET_BTN_PIN));
    GPIOC->PUPDR |=  (2UL << (2U * RESET_BTN_PIN));

    GPIOC->MODER &= ~(3UL << (2U * MODE_BTN_PIN));
    GPIOC->PUPDR &= ~(3UL << (2U * MODE_BTN_PIN));
    GPIOC->PUPDR |=  (1UL << (2U * MODE_BTN_PIN));
}

static void adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    GPIOA->MODER |= (3UL << (2U * 1U));

    ADC1->CR1   = 0UL;
    ADC1->CR2   = 0UL;
    ADC1->SMPR2 = (7UL << 3U);
    ADC1->SQR1  = 0UL;
    ADC1->SQR3  = ADC_CHANNEL;
    ADC1->CR2  |= ADC_CR2_ADON;
    delay_ms(1);
}

static uint32_t adc_read(void)
{
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while ((ADC1->SR & ADC_SR_EOC) == 0UL) { }
    return ADC1->DR;
}

static uint32_t adc_read_avg(void)
{
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < ADC_AVG_COUNT; i++) {
        sum += adc_read();
    }
    return sum / ADC_AVG_COUNT;
}

static uint32_t adc_smooth(void)
{
    uint32_t avg = adc_read_avg();
    if (s_adc_sm == 0U) {
        s_adc_sm = avg;
    } else {
        int32_t diff = (int32_t)avg - (int32_t)s_adc_sm;
        s_adc_sm = (uint32_t)((int32_t)s_adc_sm + (diff >> ADC_SMOOTH_SHIFT));
    }
    return s_adc_sm;
}

static void tim4_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

    GPIOB->MODER &= ~(3UL << (2U * SIG_PIN));
    GPIOB->MODER |=  (2UL << (2U * SIG_PIN));
    GPIOB->AFR[0] &= ~(0xFUL << (4U * SIG_PIN));
    GPIOB->AFR[0] |=  (2UL << (4U * SIG_PIN));

    TIM4->PSC   = 15U;
    TIM4->ARR   = 9999U;
    TIM4->CCR1  = 5000U;
    TIM4->CCMR1 = TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE;
    TIM4->CCER |= TIM_CCER_CC1E;
    TIM4->EGR  = TIM_EGR_UG;
    TIM4->CR1  |= TIM_CR1_ARPE | TIM_CR1_CEN;
}

static void tim2_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    GPIOA->MODER &= ~(3UL << (2U * 0U));
    GPIOA->MODER |=  (2UL << (2U * 0U));
    GPIOA->AFR[0] &= ~0xFUL;
    GPIOA->AFR[0] |=  0x1UL;

    TIM2->PSC  = 0U;
    TIM2->ARR  = (g_coeff <= 1U) ? 1U : (g_coeff - 1U);
    TIM2->CNT  = 0U;
    TIM2->SMCR = TIM_SMCR_ECE;
    TIM2->CR1  = TIM_CR1_CEN;
}

static void apply_coeff(uint32_t c)
{
    if (c < COEFF_MIN) c = COEFF_MIN;
    if (c > COEFF_MAX) c = COEFF_MAX;
    if (c == g_coeff) return;

    g_coeff = c;
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->ARR = (c <= 1U) ? 1U : (c - 1U);
    TIM2->CNT = 0U;
    s_n1_cnt  = 0U;
    TIM2->SR &= ~TIM_SR_UIF;
    TIM2->CR1 |= TIM_CR1_CEN;
}

int main(void)
{
    gpio_init();
    adc_init();
    tim4_init();
    tim2_init();

    for (;;) {
        process_tim2();
        g_heartbeat++;

        if (g_mode == 0U) {
            uint32_t adc = adc_smooth();
            g_adc_raw = adc;
            uint32_t c = COEFF_MIN + (adc * (COEFF_MAX - COEFF_MIN)) / 4095U;
            g_coeff_cand = c;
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

        if (GPIOC->IDR & (1UL << RESET_BTN_PIN)) {
            TIM2->CNT = 0U;
        }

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
