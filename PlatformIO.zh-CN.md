# 用 PlatformIO 运行 nosdk8266

## 推荐方式：从 GitHub 自动安装

在自己的工程里创建两个文件，首次编译时，PlatformIO 会从 GitHub 下载平台和框架。无需手动克隆仓库、复制框架源码或配置编译器路径。

### 1. 创建工程目录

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

### 3. 保存 `src/main.c`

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

### 5. 烧录和串口验收

用 USB 数据线连接开发板。先运行 `pio device list`，将后两条命令中的 `COM5` 换成实际串口，例如 Linux 上的 `/dev/ttyUSB0`。**上传会从 Flash 的 `0x0` 开始写入，覆盖原有固件。** 如需保留原程序，请先备份。

```sh
pio device list
pio run -t upload --upload-port COM5
pio device monitor -e esp8266 --port COM5
```

监视器按配置使用 115200 波特率，预期交替显示 `GPIO2 LED=1` 和 `GPIO2 LED=0`。示例假设 GPIO2 接低电平点亮的 LED。若板载 LED 接在其他引脚上，可通过串口确认程序运行。下次烧录前先关闭监视器。

没有自动复位电路时，在 GPIO0 拉低的状态下复位进入下载模式。烧录完成后释放 GPIO0 并再次复位。

## 编写自己的程序

保留工程的 `platformio.ini`，替换 `src/main.c` 中的示例逻辑。其他应用源文件也放在 `src/` 下。框架会自动编译 `nosdk8266.c`、`delay.S` 并加载两份链接脚本，无需把它们复制到项目里。

程序从 C 函数 `main()` 进入。首先调用 `nosdk8266_init()` 初始化时钟、BSS 和 UART。主循环不要返回。这里没有 Arduino 的 `setup()/loop()`、Wi-Fi、SDK 启动代码或 C++ 全局构造器初始化。链接脚本限制代码在 32 KiB IRAM 中，数据和 BSS 共用 80 KiB DRAM，运行时还需留出栈空间。

如需在同一工程保留 Arduino 环境，可为它单独指定 `platform = espressif8266` 和 `framework = arduino`，并用各自的 `build_src_filter` 分开两套入口。切换用 `pio run -e 环境名`。官方平台本身没有注册 `nosdk8266`。

调整 CPU 频率时使用 `board_build.f_cpu = 80000000L` 这样的 Hz 值。构建脚本会同步设置 `F_CPU` 和 `MAIN_MHZ`。其他频率的兼容性与超频风险见上游 README。

## 可选：本地修改框架或运行仓库示例

如果需要修改框架源码或体验[六个裸机示例](examples/README.md)，可以手动克隆仓库。以下命令在仓库目录下构建，使用仓库自带的环境名。

```sh
git clone https://github.com/z7z9z8/nosdk8266.git
cd nosdk8266
pio run
pio run -e blink
pio run -e uart_echo
```

仓库的 `platform = symlink://.` 引用当前目录。默认的 `pio run` 编译仓库根目录的 `main.c`，串口输出 `Hello World` 计数。独立工程仍使用自己的 `src/main.c`，无需复制仓库的 `src_dir` 和 `build_src_filter` 设置。

若 `MyProject/` 和 `nosdk8266/` 是同级目录，想让自己的应用直接使用本地修改，只需将 `MyProject/platformio.ini` 的平台设置改为 `platform = symlink://../nosdk8266`。改回 GitHub 地址即可继续使用远程版本。

## 在仓库中检查四种板型的镜像

首次安装依赖后，在仓库根目录运行以下命令。第二条命令使用 Python 3 标准库，对比默认四组 ELF 与 BIN 的入口、加载地址和内容，检查 Flash 参数、补齐字节和校验和。

```sh
pio run -e nodemcuv2 -e d1_mini -e esp01_1m -e esp8285
python tests/check_image.py
```

镜像检查不能验证晶振、复位电路、LED 接线或实机串口输出。
