#include "../../common/demo.h"

// 常开按键接 GPIO4 (D2) 与 GND。松开读高，按下读低。
static int pressed(void)
{
    return (PIN_IN & _BV(4)) == 0;
}

int main(void)
{
    nosdk8266_init();
    led_init();
    PIN_DIR_INPUT = _BV(4);
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO4_U, FUNC_GPIO4);
    PIN_PULLUP_EN(PERIPHS_IO_MUX_GPIO4_U);
    printf("Button: GPIO4 to GND\r\n");

    int stable = pressed();
    int candidate = stable;
    uint32_t changed = cycles();
    unsigned count = 0;
    while (1) {
        int sample = pressed();
        uint32_t now = cycles();
        if (sample != candidate) {
            candidate = sample;
            changed = now;
        }
        // 连续稳定 20 ms 后才接受变化，长按不会反复触发。
        if (candidate != stable && now - changed >= 20000u * MAIN_MHZ) {
            stable = candidate;
            if (stable) {
                ++count;
                led_set(count & 1u);
                printf("press=%u LED=%u\r\n", count, count & 1u);
            }
        }
        delay_us(1000);
    }
}
