#include "../../common/demo.h"

// 每个 PWM 周期约 1 ms。亮度分 100 级，每级持续 10 个周期。
static void show_level(unsigned level)
{
    const uint32_t period = 1000u * MAIN_MHZ;
    const uint32_t on_ticks = level * 10u * MAIN_MHZ;
    for (unsigned frame = 0; frame < 10; ++frame) {
        uint32_t start = cycles();
        led_set(level != 0);
        if (level != 0 && level < 100) {
            while (cycles() - start < on_ticks) {}
            led_set(0);
        }
        while (cycles() - start < period) {}
    }
}

int main(void)
{
    nosdk8266_init();
    led_init();
    printf("Software PWM: GPIO2, about 1 kHz\r\n");
    while (1) {
        for (unsigned i = 0; i < 100; ++i) show_level(i);
        for (unsigned i = 100; i > 0; --i) show_level(i);
    }
}
