#ifndef NOSDK_DEMO_H
#define NOSDK_DEMO_H

#include "esp8266_auxrom.h"
#include "eagle_soc.h"
#include "nosdk8266.h"

// CCOUNT 每个 CPU 周期加一。用无符号差值处理 32 位回绕。
static inline uint32_t cycles(void)
{
    uint32_t now;
    __asm__ volatile ("rsr %0, ccount" : "=a"(now));
    return now;
}

static inline void delay_us(uint32_t us)
{
    const uint32_t ticks = us * MAIN_MHZ;
    uint32_t start = cycles();
    while ((uint32_t)(cycles() - start) < ticks) {}
}

// NodeMCU / D1 mini 的 GPIO2 LED 通常低电平点亮。
#define LED_MASK _BV(2)

static inline void led_set(int on)
{
    if (on) PIN_OUT_CLEAR = LED_MASK;
    else    PIN_OUT_SET = LED_MASK;
}

static inline void led_init(void)
{
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO2_U, FUNC_GPIO2);
    led_set(0);
    PIN_DIR_OUTPUT = LED_MASK;
}

#endif
