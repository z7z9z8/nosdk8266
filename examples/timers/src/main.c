#include "../../common/demo.h"

int main(void)
{
    nosdk8266_init();
    led_init();

    const uint32_t blink_ticks = 250000u * MAIN_MHZ;
    const uint32_t log_ticks = 1000000u * MAIN_MHZ;
    uint32_t last_blink = cycles();
    uint32_t last_log = last_blink;
    unsigned toggles = 0, seconds = 0;

    while (1) {
        uint32_t now = cycles();
        // 保持原来的时间基准，避免把每次循环的开销累加进周期。
        if (now - last_blink >= blink_ticks) {
            last_blink += blink_ticks;
            led_set(++toggles & 1u);
        }
        if (now - last_log >= log_ticks) {
            last_log += log_ticks;
            printf("seconds=%u toggles=%u\r\n", ++seconds, toggles);
        }
        // 可以在此添加其他任务，避免长时间阻塞。
    }
}
