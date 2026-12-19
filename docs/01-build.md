# 01 · 从项目配置到交叉编译

[手册目录](README.md) · [下一章：ROM 引导](02-boot.md)

先看一次构建中三个名字各管什么。在自建工程里，`[env:esp8266]` 是用户选择的环境名，`board = nodemcuv2` 选择硬件配置，`framework = nosdk8266` 选择平台内注册的构建脚本。把环境名改成 `demo` 会改变构建目录和命令参数，CPU 型号和链接布局不会跟着变。

## 1. 第一次构建的查找过程

```ini
[env:esp8266]
platform = https://github.com/z7z9z8/nosdk8266.git
board = nodemcuv2
framework = nosdk8266
monitor_speed = 115200
upload_speed = 115200
```

1. PlatformIO 解析 `platform`，通过 Git 取得仓库并登记为开发平台。平台文件存放位置受 Core 目录和平台目录配置影响。仓库中的应用示例不会自动成为你工程的入口。
2. [platform.json](../platform.json) 的 `packages` 声明 `platformio/toolchain-xtensa` 与 `platformio/tool-esptoolpy`。Core 按宿主系统与版本范围匹配已安装包，缺少时获取相应发行包。`~2.100300.220621` 是包版本约束，这份包内的 GCC 自报版本是 10.3.0。
3. Core 将工具链的 `bin` 加入构建子进程的搜索路径。[builder/main.py](../builder/main.py) 指定 `xtensa-lx106-elf-` 前缀，所以命令行只需写编译器文件名。esptool 的路径则由 `get_package_dir("tool-esptoolpy")` 取得，再由 PlatformIO 所用的 Python 启动。
4. [nodemcuv2.json](../boards/nodemcuv2.json) 声明可用框架及板型默认值。`env.PioPlatform().get_dir()` 给出平台目录，主脚本将它存入 `NOSDK8266_DIR`。`env.BuildProgram()` 处理框架时，Core 解析清单的 `frameworks.nosdk8266.script`，加载 [nosdk8266.py](../builder/frameworks/nosdk8266.py)。
5. 运行时源码已经包含在平台仓库里，故没有第二个独立的 `framework-nosdk8266` 下载包。平台声明、板型允许列表和构建脚本三处必须相互匹配。只把官方 `espressif8266` 的 `framework` 字段改成 `nosdk8266` 不会自动注册这些规则。

这套机制使用 [PlatformIO 自定义平台接口](https://docs.platformio.org/en/latest/platforms/creating_platform.html)。可在安装的 Core 源码中查找 `LoadPioPlatform`、`BuildFrameworks` 和 `GetFrameworkScript`，沿调用路径核对。具体实现可能随 Core 版本改变。

## 2. 哪个 main.c 参加构建

| 使用方式 | 平台来源 | 应用输入 | 框架输入 |
| --- | --- | --- | --- |
| 新建工程 | Git 地址 | 本工程 `src/` | 已安装平台的 `src/` |
| 仓库默认环境 | `symlink://.` | 根目录 `main.c` | 仓库 `src/` |
| 仓库 `-e button` | `symlink://.` | `examples/button/src/main.c` | 仓库 `src/` |
| 单独打开 button | `symlink://${PROJECT_DIR}/../..` | 子工程 `src/main.c` | 上两级的 `src/` |

仓库的 [platformio.ini](../platformio.ini) 把 `src_dir` 设为 `.`，再用 `build_src_filter` 只选一个入口。独立应用不需要照搬这两个选项。框架脚本另行调用：

```python
env.BuildSources("$BUILD_DIR/FrameworkNoSDK", join(root, "src"),
                 "+<nosdk8266.c> +<delay.S>")
```

这样同名的 `src/` 拥有不同职责。若手工把运行时复制进应用目录，可能出现重复定义。若应用过滤器排除了入口，则 `--require-defined=main` 会使链接失败。可用 `pio run -v` 查看实际选入的源文件，避免猜测搜索路径。

## 3. 从频率参数到机器代码

`board_build.f_cpu` 可覆盖板型的 `build.f_cpu`。默认字符串 `80000000L` 去掉整数后缀后，脚本按一百万做整除和取余，检查余数以及允许的频率列表，再传给 C 编译器。

```text
-DESP8266  -DF_CPU=80000000  -DMAIN_MHZ=80
-I<平台目录>/include
```

`F_CPU` 单位为 Hz，`MAIN_MHZ` 单位为 MHz。后者决定 `#if` 留下哪组 PLL 写操作。`80500000L` 在生成对象前就会被脚本拒绝。预处理器只保留选中的分支，运行时不会遍历九组频率。

| 参数 | 对本工程的实际影响 | 分析时注意 |
| --- | --- | --- |
| `-ffreestanding` | 告诉 GCC 目标是独立运行环境 | 仍可能产生辅助函数调用 |
| `-Ofast` | 启用激进优化 | 浮点语义可能改变，空循环可能被消除 |
| `-flto` | 跨目标文件优化 | `nosdk8266_init` 可内联进 `main`，查最终 ELF |
| `-mlongcalls` | 允许汇编器将远调用转换成间接调用 | ROM 调用可能显示成 `l32r` 加 `callx0` |
| `-mno-serialize-volatile` | 省略 GCC 原本会为 volatile 访问插入的部分顺序保证 | 设计 DMA 或外设交接时要单独分析顺序 |
| `-g` | 保留调试与源码映射信息 | 调试节指向的文件路径可能让 ELF 变大 |
| `-nostdlib` 加 `-lgcc` | 跳过默认启动对象和默认库，显式引入编译器辅助库 | 不会带来完整 libc 或系统调用 |
| `-Wl,-e,main,--require-defined=main` | 设定入口，并要求定义该符号 | 保证有入口，无法保证初始化顺序正确 |

参阅 GCC 的 [Xtensa 选项](https://gcc.gnu.org/onlinedocs/gcc/Xtensa-Options.html)和[链接选项](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html)。`-Wl,` 后面的逗号分隔参数传给链接器。项目还用 `-Xlinker` 单独传递 MAP 路径，避免含空格的项目路径被拆开。

## 4. SCons 依赖关系

```text
src/delay.S ──────→ FrameworkNoSDK/delay.o ─────┐
src/nosdk8266.c ──→ FrameworkNoSDK/nosdk8266.o ─┤
应用 main.c ──────→ src/.../main.o ─────────────┤
ld/linkerscript.ld + ld/addresses.ld ───────────┘
                              ↓ 链接
                  firmware.elf + firmware.map
                              ↓ 检查节大小、elf2image
              firmware.bin.0x00000.bin → firmware.bin
```

两份 LD 文件既通过 `-T` 传给链接器，也通过 `env.Depends("$PROGPATH", scripts)` 成为构建依赖。只改地址映射也需要重新链接。MAP 是链接步骤的附加输出，单独误删 MAP 后，必要时先清理再构建。

esptool 3 的 v1 模式将 `-o` 当作输出名前缀。主脚本用 SCons 的 `Move` 把零偏移文件改为固定名。当前脚本只消费这一个文件。若未来将代码放到映射 Flash，还必须一起修改打包、上传和测试，不能仅在 LD 中增加一个节。

## 5. 四个命令问四个问题

在仓库根目录依次运行。构建缓存生效时，`-v` 未必再次显示编译器命令。需要完整轨迹时先用 `pio run -e nodemcuv2 -t clean` 清理这个环境的构建产物。

```sh
pio pkg list -e nodemcuv2
pio run -e nodemcuv2 -v
pio run -e nodemcuv2 -t size
pio run -e nodemcuv2 -t image_info
```

分别检查包和版本、真实参数、ELF 节占用、最后的可引导镜像。`pio run` 只构建。`-t upload` 才会选择串口并请求写 Flash。上游 [Makefile](../Makefile) 的默认 `all` 则依赖 `burn`，只想编译时指定 `make image.elf`。

下一章：[同一块板怎样区分下载和正常启动？](02-boot.md)
