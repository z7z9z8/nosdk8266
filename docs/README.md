# nosdk8266 底层原理手册

[项目首页](../README.zh-CN.md) · [安装与烧录](../PlatformIO.zh-CN.md) · [示例接线](../examples/README.md)

仓库根目录的 NodeMCU 示例调用了 `printf`，编译出的固件却只有 336 字节。格式化输出的代码在哪里？芯片复位时，谁把程序放到能执行的地址？一个带 4 MB Flash 的模块，为什么可能连 40 KiB 的代码都放不下？

本手册沿着这份固件逐层回答这些问题。前七章读源码和机器码，最后一章给出可复现的实验。只想动手的读者可以从[实验一](08-labs.md)开始，不插开发板也能完成前四项实验。

## 阅读路线

| 章节 | 要回答的问题 | 主要证据 |
| --- | --- | --- |
| [01 · 从项目配置到交叉编译](01-build.md) | 为什么只写一个 main.c 就能用整套框架？ | 平台清单、SCons、编译命令 |
| [02 · 复位、串口下载和 ROM 引导](02-boot.md) | 写入 0x0 的镜像怎样到达 main？ | 启动引脚、ROM、启动日志 |
| [03 · 链接、内存与镜像](03-memory.md) | 336 字节是怎么算出来的？ | ELF、MAP、BIN 逐字节对照 |
| [04 · 第一条指令与 C 运行环境](04-runtime.md) | 谁清 BSS、提供栈和 printf？ | CALL0、常量池、ROM 绝对符号 |
| [05 · 晶振、PLL 与计时](05-clock.md) | 为什么 CPU 频率、延时和波特率会互相影响？ | 初始化分支、CCOUNT、循环反汇编 |
| [06 · GPIO 与 UART 的寄存器路径](06-io.md) | 一条赋值怎样改变引脚电平？ | IO MUX、写一置位、FIFO 与掩码 |
| [07 · 从轮询到中断和 DMA](07-peripherals.md) | 怎样分析消抖、PWM、调度和 I²C？ | 六个例程、总线时序、驱动边界 |
| [08 · 可复现实验与故障定位](08-labs.md) | 怎样独立验证、定位异常？ | 工具命令、镜像解析器、内存对照实验 |

## 先把电脑和芯片分开

```text
开发机
  platformio.ini → 平台清单 + 板型 → SCons → Xtensa GCC / 汇编器
  应用对象 + 运行时对象 + 两份 .ld → 链接器 → ELF + MAP
  ELF → esptool elf2image → firmware.bin

烧录时
  开发机 esptool → 串口下载协议 → 芯片上的下载程序 → SPI Flash 偏移 0

正常上电时
  片内 ROM → 读取 Flash 镜像 → 复制两个有效载荷到 IRAM 和 DRAM
           → 跳到镜像入口 main → nosdk8266_init → 应用循环
```

PlatformIO、Python、编译器和链接脚本都留在电脑上。Flash 保存断电后仍在的镜像，RAM 保存这次运行的指令和数据，芯片 ROM 提供已经固化的函数。寄存器映射到另一组地址，读写它们会影响外设。后文每个十六进制数都会区分它是文件偏移、总线地址还是寄存器值。

## 先选对样本

本文用 [015eecd](https://github.com/z7z9z8/nosdk8266/tree/015eecdb32aa9aa443a1ffbfff8601b673e01f30) 的代码和 Windows 上的 PlatformIO Core 6.2.0、Xtensa LX106 GCC 10.3.0、esptool.py 3.0.0 做离线实验。样本是仓库根目录的 [main.c](../main.c)，默认 CPU 配置为 80 MHz。所有区间均采用左闭右开记法 `[起点, 终点)`。

| 构建位置 | 命令 | 程序 | 本次 BIN | 入口 | 校验字节 |
| --- | --- | --- | ---: | --- | --- |
| 仓库根目录 | `pio run -e nodemcuv2` | 上游 Hello World | 336 B | `0x4010005c` | `0x46` |
| 仓库根目录 | `pio run -e blink` | 独立闪灯示例 | 336 B | `0x40100058` | `0x5b` |
| 自建工程 | `pio run -e esp8266` | [中文首页](../README.zh-CN.md)闪灯与串口代码 | 352 B | `0x4010005c` | `0xde` |

同样大的文件可以有不同入口，同一入口也可以对应不同程序。修改字符串、优化级别、工具链或链接顺序后，先重新读取自己的 ELF 和 BIN，再比较地址。

## 哪些结论能从文件得到

- **构建实测**来自编译、反汇编和镜像解析。例如某条指令向哪个地址写入哪个掩码，可以直接核对。
- **芯片行为**依据乐鑫的 [ESP8266 技术参考手册](https://www.espressif.com/sites/default/files/documentation/esp8266-technical_reference_en.pdf)、[数据手册](https://www.espressif.com/sites/default/files/documentation/0a-esp8266ex_datasheet_en.pdf)和各章所列资料。具体模组仍需核对原理图。
- **板上现象**是待测预期。本文没有测量实际主频、复位电平、LED 波形或总线时序。上游的超频记录与这里的编译结果分开讨论。

下一章：[谁决定编译哪些文件？](01-build.md)
