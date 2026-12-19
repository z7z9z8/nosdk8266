# nosdk8266 裸机示例

建议先试 **uart_echo**。一根 USB 数据线就可以通过串口检查收发，还能用键盘控制 GPIO2 上的 LED。

| 环境名与源码 | 需要的硬件 | 运行后如何检查 |
| --- | --- | --- |
| [blink](blink/src/main.c) | GPIO2 上的 LED | 亮、灭各约半秒 |
| [uart_echo](uart_echo/src/main.c) | USB 串口 | 发 `1` 开灯、`0` 关灯、`?` 查状态，其他字节原样返回 |
| [button](button/src/main.c) | 常开按键或跳线 | 每次按下切换 LED，串口显示累计次数 |
| [pwm_fade](pwm_fade/src/main.c) | GPIO2 上的 LED | 约 2 秒完成一次从暗到亮再变暗 |
| [timers](timers/src/main.c) | USB 串口，可选 LED | 每 250 ms 翻转 LED，每秒输出计数 |
| [i2c_scan](i2c_scan/src/main.c) | 3.3 V I²C 模块及上拉 | 约每 3 秒报告应答地址与设备数 |

## 运行第一个示例

在 PlatformIO IDE 打开仓库根目录，从 **Project Tasks → uart_echo** 选择 Build 或 Upload。也可以在该目录的 PlatformIO 终端执行以下命令。上传前确认板型及串口，上传会从 Flash 的 `0x0` 开始覆盖原程序。将 `COM5` 换成实际串口。

```sh
pio run -e uart_echo
pio run -e uart_echo -t upload --upload-port COM5
pio device monitor -e uart_echo --port COM5
```

监视器为 115200 波特。按一下复位键可重新看到启动提示。输入 `1`、`?`、`0`，预期依次看到 `LED=1`、`LED=1`、`LED=0`。输入 `abc`，预期收到 `abc`。命令按字节处理，无需换行。该示例轮询 UART0，适合手动交互。

把上述命令里的 `uart_echo` 换成表中的任一环境名即可切换。根目录直接运行 `pio run` 仍构建上游的 `main.c`。每次上传只选一个环境，下一次上传会替换前一个示例。

也可以直接打开某一示例目录（如 `examples/blink`），用它自己的 `platformio.ini` 执行 Build。请保留完整仓库结构，各示例依赖两级上方的平台和 [common/demo.h](common/demo.h)。在根目录可用 `pio run -d examples/blink` 复现这种构建。

## 接线

默认使用 NodeMCU v2、4 MB Flash、26 MHz 晶振、80 MHz CPU。D1 mini 可将仓库根目录 [platformio.ini](../platformio.ini) 的 `[demo]` 下的 `board` 改为 `d1_mini`。若单独打开例子，修改那个目录自己的 `board`。下文的 D 编号参考 [NodeMCU 引脚定义](https://github.com/esp8266/Arduino/blob/master/variants/nodemcu/pins_arduino.h)。其他板型请核对实际 GPIO。

### 板载 LED 与串口

LED 示例假设 D4（GPIO2）低电平点亮。部分板子的 LED 位于 GPIO16，接线不同的板子可以外接一颗 LED。GPIO2 在启动期间应保持高电平。串口默认使用板载 USB 转串口，外接串口时使用 3.3 V 逻辑电平并共地。

```text
3V3 ─── 1 kΩ ─── LED 正极 (+) → LED 负极 (−) ─── D4 / GPIO2

GPIO1 / TX ─── USB 转串口 RX
GPIO3 / RX ─── USB 转串口 TX
GND        ─── GND
```

### 按键

```text
D2 / GPIO4 ─── 常开按键 ─── GND
```

程序开启内部上拉，每约 1 ms 采样一次，稳定 20 ms 才确认状态变化。没有按键时，可在这个示例中用跳线短接 D2 与 GND 后松开。长按只计一次，松开再按才会继续计数。切换 I²C 示例前移除按键或跳线。

### I²C 扫描

```text
NodeMCU                       3.3 V I²C 模块
3V3 ───────────────────────── VCC
GND ───────────────────────── GND
D2 / GPIO4 ────┬───────────── SDA
               └── 4.7 kΩ ── 3V3
D1 / GPIO5 ────┬───────────── SCL
               └── 4.7 kΩ ── 3V3
```

若模块已有合适的 3.3 V 上拉电阻，可省去图中的两只电阻。请勿将信号线拉到 5 V。扫描器通过切换 GPIO 的输出使能模拟开漏，只拉低或释放线路。用于单主机测试总线，按写方向探测 `0x08` 到 `0x77` 的 7 位地址，不写寄存器数据。

- `ACK 0x3c` 表示地址 `0x3C` 有应答，实际地址取决于接入的模块。
- `Found 0 device(s)` 表示没有地址应答，先检查供电与 SDA、SCL 顺序。
- `Bus busy or stuck` 表示线路无法回到高电平或 SCL 等待超过约 2 ms，先检查短路、上拉和共地。

## 定时与验证

[common/demo.h](common/demo.h) 读取 Xtensa 的 32 位 CCOUNT。无符号差值允许计数器跨过一次回绕。默认 80 MHz 时约 53.7 秒回绕一次，单次等待必须短于此时间。

- `blink` 适合观察阻塞延时。其他任务需要及时响应时，参考 `timers`，其主循环分别检查两个时间点。串口应依次打印 `seconds=1 toggles=4`、`seconds=2 toggles=8`。
- `pwm_fade` 以约 1 kHz 软件 PWM 驱动 LED，占用 CPU 忙等。上述时间均为设计目标，实际波形以实测为准。

在仓库根目录可以一次编译所有示例并检查 ELF 入口、各段数据、Flash 参数和 BIN 校验和。检查脚本按默认 4 MB DIO 配置编写。

```sh
pio run -e blink -e uart_echo -e button -e pwm_fade -e timers -e i2c_scan
python tests/check_examples.py
```

若还分别编译了六个子工程，运行 `python tests/check_examples.py --compare` 可逐字节比较两种构建方式的 BIN。离线校验不覆盖真实引脚、串口及总线时序。
