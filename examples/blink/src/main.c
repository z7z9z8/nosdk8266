#include "../../common/demo.h"

int main(void)
{
    nosdk8266_init();
    led_init();
    printf("Blink: GPIO2, 1 Hz\r\n");

    while (1) {
        led_set(1);
        delay_us(500000);
        led_set(0);
        delay_us(500000);
    }
}
