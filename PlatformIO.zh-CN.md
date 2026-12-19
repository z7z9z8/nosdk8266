# 用 PlatformIO 运行 nosdk8266

想先跑一个例子？从 [六个裸机示例与接线说明](examples/README.md) 选择，在根目录运行 `pio run -e blink` 即可编译闪灯示例。

## 第一次构建

用 VS Code 的 PlatformIO IDE 打开包含 `platformio.ini` 的仓库根目录。在 PlatformIO 终端执行以下命令，或直接点击 Build。默认构建 NodeMCU，不会写入设备。

```sh
pio run
pio run -e nodemcuv2 -t image_info
```

需要 PlatformIO Core 6.x。首次构建需要联网安装 Xtensa LX106 工具链、esptool.py 和 SCons。平台与运行时代码随仓库提供，`symlink://.` 让 PlatformIO 直接读取当前目录。请保留此目录。无需另装 Arduino、ESP8266 SDK、Make 或 esputil。

| 环境名 | 适用硬件 | Flash | SPI 模式 |
| --- | --- | --- | --- |
| `nodemcuv2` | NodeMCU 1.0 ESP-12E | 4 MB | DIO |
| `d1_mini` | D1 mini | 4 MB | DIO |
| `esp01_1m` | ESP-01 的 1 MB 版本 | 1 MB | DOUT |
| `esp8285` | ESP8285 | 1 MB | DOUT |

默认 CPU 为 80 MHz，SPI Flash 为 40 MHz。上游 PLL 配置假定使用 **26 MHz 晶振**。先核对板子的 Flash 容量和晶振。对于其他容量的模块，请单独配置对应的 `board_upload.maximum_size`（字节）和 `board_build.flash_mode`。

## 烧录和验收

将命令中的环境名与串口换成实际值。下方上传命令会从 Flash 的 `0x0` 开始写入，覆盖现有固件的启动区域。需要保留原固件时请先备份。不要同时打开串口监视器和烧录程序。

```sh
pio run -e nodemcuv2 -t upload --upload-port COM5
pio device monitor --port COM5 --baud 115200
```

没有自动复位电路时，在 GPIO0 拉低的状态下复位进入下载模式。烧录完成后释放 GPIO0 并再次复位。串口应连续输出 `Hello World 0`、`Hello World 1` 等。示例同时翻转 GPIO2，板载 LED 接在其他引脚时请以串口为准。

每个环境在 `.pio/build/<环境名>/` 下生成 `firmware.elf`、`firmware.map` 和 `firmware.bin`。只有 BIN 用于烧录。它使用 ESP8266 ROM 支持的 v1 格式，无需第二个 IROM 文件。

## 用于自己的项目

假设新项目与本仓库目录 `nosdk8266` 同级。在新项目下创建 `src/main.c`，可从仓库根目录的 `main.c` 复制。新项目的 `platformio.ini` 只需写入以下设置。

```ini
[env:bare]
platform = symlink://../nosdk8266
board = nodemcuv2
framework = nosdk8266
monitor_speed = 115200
```

在新项目根目录运行 `pio run -e bare`。本仓库自己的 `src_dir = .` 和 `build_src_filter` 只用于原始目录布局，外部项目沿用 PlatformIO 默认的 `src/` 即可。框架会自动编译 `src/nosdk8266.c` 和 `src/delay.S`，不要在应用中重复添加。

程序从 C 函数 `main()` 进入。首先调用 `nosdk8266_init()` 初始化时钟、BSS 和 UART。主循环不要返回。这里没有 Arduino 的 `setup()/loop()`、Wi-Fi、SDK 启动代码或 C++ 全局构造器初始化。链接脚本限制代码在 32 KiB IRAM 中，数据和 BSS 共用 80 KiB DRAM，运行时还需留出栈空间。

如需在同一工程保留 Arduino 环境，可为它单独指定 `platform = espressif8266` 和 `framework = arduino`，并用各自的 `build_src_filter` 分开两套入口。切换用 `pio run -e 环境名`。官方平台本身没有注册 `nosdk8266`。

调整 CPU 频率时使用 `board_build.f_cpu = 80000000L` 这样的 Hz 值。构建脚本会同步设置 `F_CPU` 和 `MAIN_MHZ`。其他频率的兼容性与超频风险见上游 README。示例沿用上游的延时循环，不适合作为精确定时基准。

## 离线检查镜像

首次安装依赖后，在仓库根目录运行以下命令。第二条命令使用 Python 3 标准库，对比默认四组 ELF 与 BIN 的入口、加载地址和内容，检查 Flash 参数、补齐字节和校验和。

```sh
pio run -e nodemcuv2 -e d1_mini -e esp01_1m -e esp8285
python tests/check_image.py
```

镜像检查不能验证晶振、复位电路、LED 接线或实机串口输出。
