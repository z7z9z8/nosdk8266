# 08 · 可复现实验与故障定位

[手册目录](README.md) · [上一章](07-peripherals.md) · [安装指南](../PlatformIO.zh-CN.md)

前四个实验只需电脑。首次安装平台和工具包需要网络，已有本地仓库和依赖后可以直接分析产物。第五个实验才会涉及开发板。参考数据的版本和构建环境见[样本说明](README.md)。

## 实验一 · 追踪入口、常量和符号

在仓库根目录打开 PlatformIO 终端，先生成默认程序。每一步都不包含 upload。

```sh
pio run -e nodemcuv2 -v
pio run -e nodemcuv2 -t size
pio run -e nodemcuv2 -t image_info
pio system info
```

从最后一条命令找到 Core 目录。默认包目录在其下的 `packages` 中。若另设了 `packages_dir`，直接使用详细构建日志里的实际工具路径。以下示例假定默认构建目录 `.pio/build`。

**Windows PowerShell**

```powershell
$core = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { "$env:USERPROFILE\.platformio" }
$bin = Join-Path $core 'packages\toolchain-xtensa\bin'
$elf = '.pio/build/nodemcuv2/firmware.elf'
& "$bin\xtensa-lx106-elf-readelf.exe" -h -S -l -W $elf
& "$bin\xtensa-lx106-elf-nm.exe" -n $elf
& "$bin\xtensa-lx106-elf-objdump.exe" -d -s -j .text -j .data $elf
Select-String -Path .pio/build/nodemcuv2/firmware.map -Pattern ' main$|_bss_start|_bss_end|delay4clk'
Format-Hex -Path .pio/build/nodemcuv2/firmware.bin
```

**Linux / macOS 的 POSIX shell**

```sh
core="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
prefix="$core/packages/toolchain-xtensa/bin/xtensa-lx106-elf"
elf=.pio/build/nodemcuv2/firmware.elf
"$prefix-readelf" -h -S -l -W "$elf"
"$prefix-nm" -n "$elf"
"$prefix-objdump" -d -s -j .text -j .data "$elf"
grep -E ' main$|_bss_start|_bss_end|delay4clk' .pio/build/nodemcuv2/firmware.map
od -Ax -tx1 -v .pio/build/nodemcuv2/firmware.bin
```

按如下顺序读输出：

1. `readelf -h` 看入口，`-S` 看节，`-l` 看 LOAD。先圈出有文件数据的两段。
2. `nm -n` 按地址列符号。比较 `main`、`delay4clk`、`_bss_start` 和 `_bss_end`。`A` 通常表示绝对符号，`T` 通常表示代码区符号。ROM 符号和链接脚本边界都可能是绝对符号。
3. `objdump -s` 读原始字节，`-d` 读指令。若工具同时把 `.data` 解成貌似有意义的汇编，先对照节属性与字符串。反汇编器可以把普通数据误解成指令。
4. 在 MAP 中查 `main` 所属输入对象。启用 LTO 后可能看到链接时生成的临时对象名。查不到某个函数时，再看内联后的常量和调用目标。
5. 按[第三章](03-memory.md)的公式计算入口对应的 BIN 偏移，核对首条指令。本次是 `0x6c` 处的 `12 c1 e0`。

## 实验二 · 用 Python 独立拆开镜像

在仓库根目录将下段保存为临时文件 `inspect_v1.py`。它针对本平台生成的单文件 ESP8266 v1 镜像，校验段边界、填充、校验字节及入口是否落在 IRAM 载荷中。它不解析其他芯片或带额外尾部的镜像。

```python
import struct
import sys
from pathlib import Path


def inspect(data):
    if len(data) < 8:
        raise ValueError("short header")
    magic, count, mode, config, entry = struct.unpack_from("<4BI", data)
    if magic != 0xE9 or count == 0:
        raise ValueError("unexpected v1 header")
    print(f"segments={count} mode={mode} config={config:#04x} entry={entry:#010x}")
    pos, check, entry_offset = 8, 0xEF, None
    for index in range(count):
        if pos + 8 > len(data):
            raise ValueError("short segment header")
        addr, size = struct.unpack_from("<II", data, pos)
        pos += 8
        end = pos + size
        if not size or size % 4 or end > len(data):
            raise ValueError("invalid payload size")
        print(f"segment {index}: file [{pos:#x}, {end:#x}) -> {addr:#010x}, {size} B")
        if 0x40100000 <= addr <= entry < addr + size <= 0x40108000:
            entry_offset = pos + entry - addr
        for byte in data[pos:end]:
            check ^= byte
        pos = end
    if entry_offset is None:
        raise ValueError("entry outside IRAM payload")
    footer = pos + (15 - pos % 16)
    if len(data) != footer + 1 or any(data[pos:footer]):
        raise ValueError("bad length or padding")
    if data[footer] != check:
        raise ValueError(f"checksum mismatch: stored={data[footer]:#04x}, computed={check:#04x}")
    print(f"entry offset={entry_offset:#x}, checksum={check:#04x}, total={len(data)} B")


if __name__ == "__main__":
    inspect(Path(sys.argv[1]).read_bytes())
```

从仓库根目录执行。如果系统将 Python 3 命名为 `python3`，相应替换命令。

```sh
python inspect_v1.py .pio/build/nodemcuv2/firmware.bin
```

本次输出为：

```text
segments=2 mode=2 config=0x40 entry=0x4010005c
segment 0: file [0x10, 0x130) -> 0x40100000, 288 B
segment 1: file [0x138, 0x148) -> 0x3ffe8000, 16 B
entry offset=0x6c, checksum=0x46, total=336 B
```

**反向验证**。在 `inspect_v1.py` 所在目录运行以下 Python 片段，路径仍相对仓库根目录。只修改内存副本，不写回文件。

```python
from pathlib import Path
from inspect_v1 import inspect

copy = bytearray(Path(".pio/build/nodemcuv2/firmware.bin").read_bytes())
copy[0x10] ^= 1
try:
    inspect(copy)
except ValueError as error:
    print(error)
else:
    raise RuntimeError("modified payload passed")
```

第一个载荷字节最低位翻转后，样本会报告 `stored=0x46, computed=0x47`。若地址或头字段有误，需要另做 ELF 和板型比对。解析成功也无法说明目标板接线和时钟正确。

## 实验三 · 一次构建四块板和六个例程

仓库设置了默认环境，单独运行 `pio run` 只会得到默认样本。下面显式列出环境。测试脚本使用 Python 的 `assert`，运行时保持断言开启。

```sh
pio run -e nodemcuv2 -e d1_mini -e esp01_1m -e esp8285
python tests/check_image.py
pio run -e blink -e button -e i2c_scan -e pwm_fade -e timers -e uart_echo
python tests/check_examples.py
```

[check_image.py](../tests/check_image.py) 同时读取 MAP、ELF 和 BIN，检查入口、段内容、板型头和校验。若改了构建目录可以把目录作为它的第一个参数。[check_examples.py](../tests/check_examples.py) 默认读取仓库的 `.pio/build`。只有在六个示例子目录也分别构建过之后，才使用 `--compare` 比较两种构建方式。

| 环境 | BIN 字节 | 入口 | 校验 |
| --- | ---: | --- | --- |
| nodemcuv2、d1_mini | 336 | `0x4010005c` | `0x46` |
| esp01_1m、esp8285 | 336 | `0x4010005c` | `0x46` |
| blink | 336 | `0x40100058` | `0x5b` |
| button | 464 | `0x40100064` | `0xe0` |
| i2c_scan | 880 | `0x40100070` | `0xda` |
| pwm_fade | 432 | `0x4010005c` | `0xd0` |
| timers | 400 | `0x40100064` | `0x0f` |
| uart_echo | 480 | `0x40100064` | `0xd7` |

对比四个板型前 8 字节，可以看到另一组重要现象。DIO 与 DOUT 的头不同，但本次其余载荷相同。换板时要检查模式和容量，不能仅凭总长度判断二进制可互换。

## 实验四 · 多放 4032 字节数组，镜像增长多少

另建空的 PlatformIO 应用，避免覆盖仓库源码。用同一个 `src/main.c` 编译两次。下面固定到本手册使用的代码版本。若已在本地检出同一版本，也可以像本次实验一样将 `platform` 换成指向该仓库的 `symlink://` 路径。

```ini
[env]
platform = https://github.com/z7z9z8/nosdk8266.git#015eecdb32aa9aa443a1ffbfff8601b673e01f30
framework = nosdk8266
board = nodemcuv2

[env:small]
build_flags = -DWORDS=16

[env:large]
build_flags = -DWORDS=1024
```

```c
#include "esp8266_auxrom.h"
#include "nosdk8266.h"

#ifndef WORDS
#define WORDS 16
#endif

volatile uint32_t samples[WORDS];
volatile uint32_t seed = 0x12345678u;

int main(void)
{
    nosdk8266_init();
    samples[0] = seed;
    for (;;) {
        samples[WORDS - 1] = samples[0];
    }
}
```

```sh
pio run -e small -e large
pio run -e small -e large -t size
pio run -e small -e large -t image_info
```

把实验一的 ELF 路径分别换成 `.pio/build/small/firmware.elf` 和 `.pio/build/large/firmware.elf`。`volatile` 和对首尾元素的访问让实际读写保留下来。`seed` 的非零初值需要存入镜像，数组初值则由启动代码清零。

| 观察项 | small | large |
| --- | ---: | ---: |
| `.data` | 16 B | 16 B |
| `.bss` | 64 B | 4096 B |
| `_bss_start` | `0x3ffe8010` | `0x3ffe8010` |
| `_bss_end` | `0x3ffe8050` | `0x3ffe9010` |
| 静态数据 RAM | 80 B | 4112 B |
| `.text` | 208 B | 224 B |
| 入口 | `0x4010004c` | `0x40100050` |
| BIN | 256 B | 272 B |
| 校验字节 | `0xc4` | `0xea` |

**先解释 RAM**。`(1024 - 16) × 4 = 4032` 字节。大数组对应 LOAD 的 `FileSiz` 为 0，`MemSiz` 为 `0x1000`，清零循环要写 1024 个字。非零初值 seed 本身只用四字节，但 `.data` 末尾对齐到 16。

**再解释 BIN 多出的 16 字节**。代码写入末元素，最大偏移从 60 变成 4092，指令编码随之改变。下面是本次实际生成的两段指令：

```text
small
401000c0  s32i.n  a3, a2, 60
401000c8  <delay4clk>

large
401000c0  l32r    a4, 40100040
...
401000c7  s32i    a2, a4, 252
401000d0  <delay4clk>
```

小版本从数组基址直接偏移 60。大版本使用新增的常量 `0x3ffe8f10`，再加 252，得到 `0x3ffe900c`。这正好是 `0x3ffe8010 + 4092`。常量池、寻址指令和对齐共同让 `.text` 增长一个 16 字节块。换一版工具链可能选择别的地址计算方式。可迁移的结论是，BSS 不传输整片初始零，但使用这个对象的指令仍可能改变。

## 实验五 · 上板验证与故障定位

以下都是预期观察点。烧录前确认板型、目标端口、3.3 V 逻辑电平和共地，保留需要的原固件与数据。上传会改写 Flash。先断开影响启动脚的外设，只接开发板，以默认 80 MHz 建立基准。以 NodeMCU 为例：

```sh
pio device list
pio run -e nodemcuv2 -t upload
pio device monitor -b 115200
```

退出监视器后再上传下一个环境。若多块板同时连接，给上传命令指定 `--upload-port`，给监视器指定 `-p`，两者都使用实际设备名。检查 ROM 日志时先用 `pio device monitor -b 74880` 打开监视器再按复位。

| 环境 | 观察点 | 正常时预期 | 异常时最先核对 |
| --- | --- | --- | --- |
| nodemcuv2 | UART0 TX 与 GPIO2 | 应用输出递增计数，GPIO2 翻转 | 首次等待、串口速率、LED 极性 |
| blink | GPIO2 相邻同向边沿 | 约 1 秒 | CPU 频率与 LED 接脚 |
| button | GPIO4 与计数日志 | 一次按住只增加一次 | 空闲高电平、20 ms 消抖条件 |
| pwm_fade | GPIO2 低脉宽 | 帧长约 1 ms，占空比逐级变化 | 低有效极性、阻塞和时基 |
| timers | 日志与 GPIO2 | 约每秒四次翻转，完整周期约 500 ms | 区分边沿间隔和完整周期 |
| uart_echo | 逐个发送 `1`、`?`、`0` | 状态依次为 1、1、0 | 发送 ASCII，关闭本地回显检查真实回复 |
| i2c_scan | GPIO4 SDA、GPIO5 SCL | 空闲均高，检查第九拍 | 外部上拉、线路被拉低、地址表示法 |

### 按最早失败的阶段排查

| 观察到的首个异常 | 下一项能区分原因的证据 |
| --- | --- |
| 工具包下载超时 | 查 `pio system info`、`pio pkg list` 和下载日志，区分平台 Git 地址、包镜像与本地包目录 |
| 找不到 main 或符号重复 | 查看 `pio run -v` 的对象列表与应用过滤器 |
| IRAM 溢出 | 在 MAP 查 `.text`、`.literal` 和新增函数。扩大板型 Flash 容量无效 |
| 上传无法同步 | 关闭占用端口的程序，核对 GPIO0、EN、RESET 和串口线 |
| 写入完成后只有 ROM 日志 | 核对启动模式、Flash 头、模块供电和是否反复复位 |
| ROM 完成装载后没有输出 | 比对 ELF 与 BIN 入口，临时在初始化后、第一次等待前增加 GPIO 标记 |
| 波形和串口同时偏慢 | 分别量 UART 位宽和定时脉冲，核对 CPU 与外设时钟假设 |
| 大数组或日志增加后才异常 | 对照 MAP、BSS 边界、局部数组、栈和 FIFO 的时间预算 |

每次只改变一个变量，记录提交号、环境名、工具版本、镜像头、复位日志和测量点。这样下一次遇到相同症状，可以先判断问题出现在哪个阶段。

[返回手册目录](README.md) · [查看示例接线](../examples/README.md)
