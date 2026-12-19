#include "../../common/demo.h"
#include "uart_register.h"

static void send_byte(uint8_t byte)
{
    // 等 TX FIFO 有空位。保留一点余量，不覆盖未发送的字节。
    while (((READ_PERI_REG(UART_STATUS(0)) >> UART_TXFIFO_CNT_S)
            & UART_TXFIFO_CNT) >= 126) {}
    WRITE_PERI_REG(UART_FIFO(0), byte);
}

int main(void)
{
    nosdk8266_init();
    led_init();
    // 初始化函数已设置 UART0 TX 与波特率。GPIO3 的功能 0 是 RX。
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_U0RXD_U, 0);
    PIN_PULLUP_EN(PERIPHS_IO_MUX_U0RXD_U);
    printf("UART0: 1=on, 0=off, ?=status, other bytes echo\r\n");

    int on = 0;
    while (1) {
        if (!(READ_PERI_REG(UART_STATUS(0)) & UART_RXFIFO_CNT)) continue;
        uint8_t c = READ_PERI_REG(UART_FIFO(0)) & UART_RXFIFO_RD_BYTE;
        if (c == '1' || c == '0') {
            on = (c == '1');
            led_set(on);
        } else if (c != '?') {
            send_byte(c);
            continue;
        }
        printf("LED=%d\r\n", on);
    }
}
