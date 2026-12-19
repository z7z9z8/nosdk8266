#include "../../common/demo.h"

#define SDA _BV(4)  // D2
#define SCL _BV(5)  // D1
#define HALF_US 5u

// 模拟开漏。输出锁存器保持为 0，切换方向来拉低或释放总线。
// SDA、SCL 都需要外部上拉到 3.3 V。
static void low(uint32_t mask)     { PIN_DIR_OUTPUT = mask; }
static void release(uint32_t mask) { PIN_DIR_INPUT = mask; }

static int clock_high(void)
{
    release(SCL);
    uint32_t start = cycles();
    while (!(PIN_IN & SCL)) {
        if (cycles() - start >= 2000u * MAIN_MHZ) return 0;
    }
    return 1;
}

// 返回 1 表示 ACK，0 表示 NACK，-1 表示总线忙或超时。
static int probe(unsigned address)
{
    release(SDA);
    if (!clock_high()) return -1;
    delay_us(HALF_US);
    if (!(PIN_IN & SDA)) return -1;

    low(SDA);                          // START
    delay_us(HALF_US);
    low(SCL);
    unsigned byte = address << 1;      // 7 位地址 + 写位，不发送数据
    for (unsigned bit = 0x80; bit; bit >>= 1) {
        if (byte & bit) release(SDA);
        else low(SDA);
        delay_us(HALF_US);
        if (!clock_high()) goto fault;
        delay_us(HALF_US);
        low(SCL);
    }

    release(SDA);                      // 第九拍读取 ACK
    delay_us(HALF_US);
    if (!clock_high()) goto fault;
    delay_us(HALF_US);
    int ack = !(PIN_IN & SDA);
    low(SCL);

    low(SDA);                          // STOP
    delay_us(HALF_US);
    if (!clock_high()) goto fault;
    delay_us(HALF_US);
    release(SDA);
    delay_us(HALF_US);
    if (!(PIN_IN & SDA)) return -1;
    return ack;

fault:
    release(SDA | SCL);
    return -1;
}

int main(void)
{
    nosdk8266_init();
    release(SDA | SCL);
    PIN_OUT_CLEAR = SDA | SCL;
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO4_U, FUNC_GPIO4);
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO5_U, FUNC_GPIO5);
    PIN_PULLUP_DIS(PERIPHS_IO_MUX_GPIO4_U);
    PIN_PULLUP_DIS(PERIPHS_IO_MUX_GPIO5_U);
    delay_us(100000);

    while (1) {
        int found = 0;
        printf("I2C scan: SDA=4 SCL=5\r\n");
        for (unsigned address = 0x08; address <= 0x77; ++address) {
            int result = probe(address);
            if (result < 0) {
                printf("Bus busy or stuck. Check pull-ups and wiring.\r\n");
                found = -1;
                break;
            }
            if (result) {
                printf("ACK 0x%02x\r\n", address);
                ++found;
            }
        }
        if (found >= 0) printf("Found %d device(s)\r\n", found);
        delay_us(3000000);
    }
}
