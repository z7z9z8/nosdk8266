# nosdk8266

[English](README.md) · **简体中文** · [PlatformIO 使用指南](PlatformIO.zh-CN.md) · [底层原理手册](docs/README.md) · [示例与接线图](examples/README.md) · [上游项目](https://github.com/cnlohr/nosdk8266)

nosdk8266 让你用 C 语言在 ESP8266 或 ESP8285 上编写裸机程序。程序从 `main()` 启动，直接访问 GPIO 等外设，也可以调用芯片 ROM 中的串口输出、中断处理等函数。适合不需要 Wi-Fi 的项目。

本分支为 [cnlohr/nosdk8266](https://github.com/cnlohr/nosdk8266) 增加了 PlatformIO 支持。下面用一个闪灯程序演示如何创建自己的工程。

## 快速开始（推荐）

**让 PlatformIO 从 GitHub 自动安装框架。** 只需创建 `platformio.ini` 和 `src/main.c` 两个文件。首次编译时，PlatformIO 会下载仓库并安装缺少的工具包。无需手动克隆仓库或配置 Makefile。

### 1. 创建工程

安装 [Git](https://git-scm.com/downloads) 和 [VS Code 的 PlatformIO IDE 插件](https://platformio.org/install/ide?install=vscode)。也可以直接使用 PlatformIO Core 6.x。新建以下目录，用 VS Code 打开 **MyProject** 文件夹。下文的命令都在该目录的 PlatformIO 终端执行。

```text
MyProject/
├── platformio.ini
└── src/
    └── main.c
```

### 2. 保存 `platformio.ini`

```ini
[env:esp8266]
platform = https://github.com/z7z9z8/nosdk8266.git
board = nodemcuv2
framework = nosdk8266

monitor_speed = 115200
upload_speed = 115200
```

`esp8266` 是环境名，决定命令中的 `-e esp8266` 和构建目录名。默认板型为 NodeMCU 1.0。使用其他板型时，按下表修改 `board` 即可。

| `board` 的值 | 适用硬件 | Flash | SPI 模式 |
| --- | --- | --- | --- |
| `nodemcuv2` | NodeMCU 1.0 ESP-12E | 4 MB | DIO |
| `d1_mini` | D1 mini | 4 MB | DIO |
| `esp01_1m` | ESP-01 的 1 MB 版本 | 1 MB | DOUT |
| `esp8285` | ESP8285 | 1 MB | DOUT |

默认 CPU 为 80 MHz，SPI Flash 为 40 MHz。上游 PLL 配置假定使用 **26 MHz 晶振**。先核对板子的 Flash 容量和晶振。对于其他容量的模块，请单独配置对应的 `board_upload.maximum_size`（字节）和 `board_build.flash_mode`。

### 3. 编写 `src/main.c`

下面的程序每半秒翻转一次 GPIO2，同时通过 UART0 打印 LED 状态。

```c
#include "esp8266_auxrom.h"
#include "eagle_soc.h"
#include "nosdk8266.h"

static inline uint32_t cycles(void)
{
    uint32_t now;
    __asm__ volatile ("rsr %0, ccount" : "=a"(now));
    return now;
}

int main(void)
{
    nosdk8266_init();
    PIN_FUNC_SELECT(PERIPHS_IO_MUX_GPIO2_U, FUNC_GPIO2);
    PIN_OUT_SET = _BV(2);
    PIN_DIR_OUTPUT = _BV(2);

    uint32_t last = cycles();
    unsigned on = 0;
    while (1) {
        if (cycles() - last >= 500000u * MAIN_MHZ) {
            last += 500000u * MAIN_MHZ;
            on ^= 1u;
            if (on) PIN_OUT_CLEAR = _BV(2);
            else    PIN_OUT_SET = _BV(2);
            printf("GPIO2 LED=%d\r\n", (int)on);
        }
    }
}
```

### 4. 编译和检查固件

```sh
pio run
pio run -t image_info
```

第一条命令也可以用 VS Code 工具栏的 **Build** 按钮执行，无需连接开发板。首次构建需要联网。PlatformIO 通过 Git 获取本仓库，补齐缺少的 Xtensa LX106 工具链、esptool.py 和 SCons。后续构建会复用已安装的工具包。

构建成功后，`.pio/build/esp8266/` 下会生成 `firmware.elf`、`firmware.map` 和 `firmware.bin`。第二条命令检查 BIN 镜像，校验和后面应显示 `(valid)`。如果找不到 Git，在同一终端执行 `git --version` 检查安装。若下载工具包时遇到镜像超时，检查网络后重新执行 `pio run`。

### 5. 烧录并查看串口输出

用 USB 数据线连接开发板。先运行 `pio device list`，将后两条命令中的 `COM5` 换成实际串口，例如 Linux 上的 `/dev/ttyUSB0`。**上传会从 Flash 的 `0x0` 开始写入，覆盖原有固件。** 如需保留原程序，请先备份。

```sh
pio device list
pio run -t upload --upload-port COM5
pio device monitor -e esp8266 --port COM5
```

监视器按配置使用 115200 波特率，预期交替显示 `GPIO2 LED=1` 和 `GPIO2 LED=0`。示例假设 GPIO2 接低电平点亮的 LED。若板载 LED 接在其他引脚上，可通过串口确认程序运行。下次烧录前先关闭监视器。

没有自动复位电路时，在 GPIO0 拉低的状态下复位进入下载模式。烧录完成后释放 GPIO0 并再次复位。

## 在此基础上开发

把应用代码放在自己的 `src/` 目录中，保留 `main()` 开头的 `nosdk8266_init()`。它会设置时钟、清零 BSS 并初始化 UART。程序应在主循环中持续运行。框架不提供 Arduino 的 `setup()` 和 `loop()`。

PlatformIO 自动编译 [nosdk8266.c](src/nosdk8266.c) 和 [delay.S](src/delay.S)，并加载两份链接脚本。

- [linkerscript.ld](ld/linkerscript.ld) 指定入口和内存布局。代码放在 32 KiB IRAM 中，数据和 BSS 共用 80 KiB DRAM，还要为运行时栈留出空间。
- [addresses.ld](ld/addresses.ld) 提供 ROM 函数地址。例如，示例中的 `printf` 会调用 ROM 里的 `ets_uart_printf`。

更多配置和离线校验方法见 [PlatformIO 使用指南](PlatformIO.zh-CN.md)。

## 运行仓库示例或修改框架

要修改框架或运行仓库内的示例，请在准备存放源码的目录中执行以下命令。

```sh
git clone https://github.com/z7z9z8/nosdk8266.git
cd nosdk8266
pio run -e blink
```

将 `blink` 换成下表中的环境名即可切换示例。直接运行 `pio run` 会编译仓库根目录的 [main.c](main.c)，默认板型是 NodeMCU。你自己创建的两文件工程使用上文的 `esp8266` 环境。

| 环境名 | 学习内容 | 观察方法 |
| --- | --- | --- |
| [blink](examples/blink/src/main.c) | GPIO 输出 | GPIO2 上的 LED 亮、灭各约半秒 |
| [uart_echo](examples/uart_echo/src/main.c) | 串口收发 | 发送 `1`、`0` 控灯，发送 `?` 查询状态 |
| [button](examples/button/src/main.c) | 按键消抖 | 将常开按键接在 GPIO4 与 GND 之间，按下时切换 LED |
| [pwm_fade](examples/pwm_fade/src/main.c) | 软件 PWM | 观察 LED 由暗到亮再变暗 |
| [timers](examples/timers/src/main.c) | 非阻塞定时 | 同时观察 LED 翻转和串口计数 |
| [i2c_scan](examples/i2c_scan/src/main.c) | 软件 I²C | 通过串口查看 GPIO4、GPIO5 总线上的应答地址 |

接线前请查看[示例说明](examples/README.md)。上游还提供了[更多示例工程](https://github.com/cnlohr/nosdk8266_example)。

若要在自己的应用中测试本地框架改动，请将 `MyProject/` 和克隆下来的 `nosdk8266/` 放在同一父目录。在 `MyProject/platformio.ini` 中只替换这一行。

```ini
platform = symlink://../nosdk8266
```

此后编译会直接使用本地源码。改回 GitHub 地址即可切回远程版本。仓库自身使用的 `symlink://.` 指向仓库根目录。

## 上游设计与时钟实验

上游作者希望在不使用 Wi-Fi 时，尽量减少固件体积、RAM 占用和编译时间。程序启动后在 RAM 中运行。上游也研究过释放部分 Flash 引脚作为 GPIO 的方法，前提是启动后完全不再访问 Flash，并正确处理芯片的片选信号。

### CPU 频率与固件大小

当前工程默认使用 **80 MHz CPU 和 26 MHz 外部晶振**。需要显式设置 CPU 频率时，可在对应的 PlatformIO 环境中添加 `board_build.f_cpu = 80000000L`。构建脚本会将频率换算成运行时代码使用的 `MAIN_MHZ`。

以下为上游作者的历史实验记录。大小一栏保留原表的加法记法，单位为字节。不同程序和工具链会产生不同的结果。表中“保修风险”沿用上游标注，具体保修条件请以产品厂商的规定为准。

| CPU 频率 | 启用 I²S | 未启用 I²S | 外设总线频率 | 上游观察 | 保修风险 |
| --- | --- | --- | --- | --- | --- |
| 52 MHz | 不可用 | 131+0 | 52 MHz | 未启用 PLL，未超频 | 否 |
| 80 MHz | 356+24 | 188+0 | 80 MHz | 启用 PLL，正常运行 | 否 |
| 115 MHz | 356+24 | 188+0 | 115.5 MHz | 外设总线超频，可能无法工作 | 是 |
| 160 MHz | 372+24 | 204+0 | 80 MHz | 上游所称的常规超频模式 | 未知 |
| 173 MHz | 356+24 | 188+0 | 173 MHz | 复位时间需超过 0.2 秒 | 是 |
| 189 MHz | 356+24 | 188+0 | 189 MHz | 经常无法启动 | 是 |
| 231 MHz | 372+24 | 204+0 | 115.5 MHz | 外设总线超频，可能无法工作 | 是 |
| 320 MHz | 372+24 | 204+0 | 80 MHz | 复位时间需超过 0.2 秒 | 是 |
| 346 MHz | 372+24 | 204+0 | 173 MHz | 复位时间需超过 0.2 秒 | 是 |

> **超频可能导致启动失败或时钟漂移。** 上游作者观察到，芯片通过约 1040 MHz 的 PLL 分频获得工作时钟。频率过高时，即使芯片能够启动，PLL 也可能无法稳定锁定。现有 PLL 参数按 26 MHz 晶振设定，不适用于 40 MHz 晶振。

## 备选方式：用 Make 和 esputil 构建

使用 PlatformIO 时可以跳过本节。上游的 [Makefile](Makefile) 依赖 Xtensa LX106 交叉编译器和 [esputil](https://github.com/cnlohr/esputil)。后者是上游作者基于 cpq 的 C 语言烧录工具修改的版本。

以下为上游在 Linux x86-64 下的安装示例。其他系统可参考[乐鑫的工具链安装说明](https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/get-started/linux-setup.html)，选择匹配的编译器。

```sh
mkdir -p ~/esp
cd ~/esp
git clone https://github.com/cnlohr/esputil
cd esputil
make

cd ~/esp
wget https://dl.espressif.com/dl/xtensa-lx106-elf-gcc8_4_0-esp-2020r3-linux-amd64.tar.gz
tar -xzf xtensa-lx106-elf-gcc8_4_0-esp-2020r3-linux-amd64.tar.gz
```

回到本仓库根目录，按实际安装位置检查 Makefile 的三个变量。也可以在执行 `make` 时从命令行覆盖这些值。

```makefile
ESPUTIL:=~/esp/esputil/esputil
GCC_FOLDER:=~/esp/xtensa-lx106-elf
PORT:=/dev/ttyUSB0
```

只编译固件时，显式指定 `image.elf` 目标。它还会生成用于烧录的 `image.elf.bin`。

```sh
make clean
make image.elf
```

**默认的 `make` 和 `make all` 都包含烧录步骤。** 确认串口和目标板无误后，可用 `make burn PORT=/dev/ttyUSB0` 烧录，再用 `make monitor PORT=/dev/ttyUSB0` 查看串口。如果 Linux 下串口被占用，请先检查监视器、`brltty` 等程序是否正在使用该设备。

## 致谢与许可

感谢 [cnlohr](https://github.com/cnlohr/nosdk8266) 创建原项目，以及 [pvvx 的 esp8266web 项目](https://github.com/pvvx/esp8266web) 对芯片底层机制的研究。仓库提供 [MIT 许可证](LICENSE)，部分头文件另有乐鑫的版权和许可声明，使用时请同时核对各文件头部的说明。

## 上游开发经验

- 访问一组寄存器时，可用指向 `volatile` 数据的基址指针加下标。这样有助于 Xtensa GCC 复用基址，减小代码体积。
- 简化指针运算，检查位掩码操作中是否存在多余的按位或运算。
- 为函数提供完整声明，便于启用 `-flto` 后进行跨文件内联优化。
- 使用 `-g` 保留调试信息，方便对照汇编清单和源码。

### 上游待研究的问题

- 研究如何减少 `main()` 的函数序言和栈操作。
- 增加睡眠功能。
- 排查功耗高于预期的原因。

## 历史实验数据

### PLL 寄存器取值

下表记录上游早期使用 `rom_i2c_writeReg(103, 4, 1, 0xVAL)` 时观察到的频率，单位为 MHz。行是十六进制高位，列是低位。例如，`0xF9` 对应 F 行、9 列，记录为 52 MHz。`ERR` 表示当时未能启动。当前初始化流程请以 [nosdk8266.c](src/nosdk8266.c) 为准。

<details>
<summary>展开 PLL 原始频率对照表</summary>

| 高位 / 低位 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | A | B | C | D | E | F |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
|0| 45 | 45  | 45  | 45  | 45  | 45  | 45  | 46  | 45  | 46  | 45  | 46  | 45  | 46  | 46  | 45  |
|1| 46 | 46  | 46  | 46  | 45  | 45  | 45  | 46  | 45  | 46  | 46  | 46  | 46  | 45  | 46  | 45  |
|2| 46 | 46  | 46  | 45  | 45  | 45  | 45  | 46  | 45  | 45  | 45  | 46  | 45  | 46  | 45  | 46  |
|3| 46 | 46  | 46  | 45  | 46  | 44  | 46  | 45  | 46  | 46  | 45  | 46  | 45  | 42  | 41  | 39  |
|4| 92 | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  |
|5| 92 | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  | 92  |
|6| 46 | 92  | 92  | 92  | 92  | 92  | 92  | 91  | 90  | 92  | 92  | 93  | 91  | 86  | 82  | 78  |
|7| 92 | 89  | 84  | 76  | 73  | 68  | 64  | 59  | 57  | 50  | 51  | 48  | 46  | 43  | 42  | 39  |
|8| 45 | 184 | 183 | 183 | 183 | 184 | 184 | 183 | 184 | 183 | 183 | 184 | 183 | 183 | 183 | 184 |
|9| 45 | 184 | 183 | 184 | 183 | 183 | 183 | 183 | 183 | 184 | 184 | 184 | 184 | 184 | 184 | 184 |
|A| 46 | 178 | 170 | 155 | 147 | 136 | 129 | 120 | 114 | 106 | 102 | 95  | 91  | 86  | 83  | 78  |
|B| 46 | 89  | 85  | 78  | 74  | 68  | 65  | 60  | 58  | 54  | 51  | 48  | 46  | 43  | 42  | 40  |
|C| 46 | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR |
|D| 46 | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR | ERR |
|E| 45 | 176 | 167 | 153 | 145 | 134 | 127 | 118 | 112 | 105 | 100 | 94  | 90  | 85  | 81  | 77  |
|F| 48 | 88  | 84  | 77  | 73  | 67  | 64  | 59  | 56  | 52  | 50  | 47  | 45  | 42  | 41  | 38  |

</details>

### 素数判断基准测试

上游作者关闭了其他应用逻辑，在循环中依次判断 0 到 100000 范围内的整数是否为素数。表中时间是遍历这一范围的总耗时。

```c
int is_prime(unsigned int n)
{
    if (n <= 1) return 0;
    for (unsigned int i = 2; i * i <= n; ++i) {
        if (n % i == 0) return 0;
    }
    return 1;
}
```

| CPU 频率 | 总耗时 |
| --- | --- |
| 52 MHz | 5055 ms |
| 80 MHz | 3281 ms |
| 115 MHz | 2298 ms |
| 160 MHz | 1634 ms |
| 173 MHz | 1540 ms |
| 189 MHz | 1400 ms |
| 231 MHz | 1170 ms |
| 320 MHz | 841 ms |
| 346 MHz | 750 ms |
