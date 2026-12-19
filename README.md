# nosdk8266

**English** · [简体中文](README.zh-CN.md) · [中文快速上手](PlatformIO.zh-CN.md) · [Internals guide (中文)](docs/README.md) · [Six examples and wiring](examples/README.md) · [Upstream project](https://github.com/cnlohr/nosdk8266)

Write bare-metal C for the ESP8266 or ESP8285 using the chip's ROM and RAM.
This fork adds PlatformIO support. The runtime has no Wi-Fi stack or Arduino dependency.

## Quick start with PlatformIO (recommended)

**Let PlatformIO install nosdk8266 from GitHub.** You only need two files in your
application. The first build fetches the platform, so you can skip the manual clone
and the Makefile instructions below.

### 1. Create your project

Install [Git](https://git-scm.com/downloads) and either
[PlatformIO IDE for VS Code](https://platformio.org/install/ide?install=vscode)
or PlatformIO Core 6.x. Create a folder with this layout and open **MyProject**
in VS Code. Run the commands below in a PlatformIO terminal in that folder.

```text
MyProject/
├── platformio.ini
└── src/
    └── main.c
```

### 2. Save `platformio.ini`

```ini
[env:esp8266]
platform = https://github.com/z7z9z8/nosdk8266.git
board = nodemcuv2
framework = nosdk8266

monitor_speed = 115200
upload_speed = 115200
```

This selects a NodeMCU 1.0 (ESP-12E) with 4 MB flash. For a different board,
change only `board` to `d1_mini` (4 MB), `esp01_1m` (1 MB) or `esp8285` (1 MB).
The PLL settings assume a **26 MHz crystal**. The environment name `esp8266`
sets the build directory and can stay the same for all four boards.

### 3. Save `src/main.c`

Call `nosdk8266_init()` before using the UART or GPIO. This example toggles
GPIO2 every half second and prints the LED state over UART0.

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

### 4. Build and inspect the image

```sh
pio run
pio run -t image_info
```

The first command builds without a connected board. PlatformIO uses Git to
fetch this repository and installs the Xtensa LX106 toolchain and esptool.py
if missing. Later builds reuse the installed packages. Keep your application
in `src/`. PlatformIO adds the runtime and linker scripts automatically.

Look for `.pio/build/esp8266/firmware.bin` and a valid checksum from
`image_info`. If Git cannot start, check `git --version` in the same terminal.
If a tool download times out, check your connection and retry `pio run`.

### 5. Upload and check the serial output

Connect your board with a USB data cable. Run `pio device list` first and
replace `COM5` below with your port (for example, `/dev/ttyUSB0` on Linux).
**Upload writes at flash offset `0x0` and replaces the existing firmware.**
Back it up first if needed.

```sh
pio device list
pio run -t upload --upload-port COM5
pio device monitor -e esp8266 --port COM5
```

The monitor should alternate between `GPIO2 LED=1` and `GPIO2 LED=0` at
115200 baud. The example assumes an active-low LED on GPIO2. On boards with
a different LED pin, check the serial output. Close the monitor before uploading again.

## Working on the framework locally

Clone this repository only if you want to edit the framework or build the
bundled examples. In the checkout, `pio run` builds the original root `main.c`.
Use `pio run -e blink` or `pio run -e uart_echo` to build a
[standalone example](examples/README.md). These example environment names
belong to the checkout.

If your application and a local `nosdk8266/` checkout are sibling folders,
replace the GitHub URL in your application's `platformio.ini` with
`platform = symlink://../nosdk8266` to test local framework changes.

## Upstream project notes

If you don't need wifi on your ESP8266 and want to use it as a microcontroller to use its unbridled power, and spend only a second in your build cycles, this might be the project for you.

There is an awesome little $2 processor called an "ESP8266."  It's the definitive chip that is bringing the internet of things to life. Ever wonder what the ESP8266 can do *without* wifi?  Well, this project is it!  No longer shackled by an SDK that takes up 200 kB of flash, and tons of RAM, you're free to experiment and do so quickly.  Little did we realize how limited the clocks were and just how fast this chip can be once unleashed.

This is a working ESP8266/ESP8285 minimial, non-SDK application.  It can optionally use the ROM functions to deal with I/O, interrupts, printf'ing, etc.

If you don't need to access FLASH at all after booting, that frees up some of those GPIOs attached to the flash chip, provided you disable its CS line.

| Desired Frequency | I2S Size (in bytes) | Size, without I2S bus | Remarks | Peripheral Bus Clock | Voids Warranty |
| ----------------- | ----------------------- | --------------------- | ------- | ----- | -------------- |
| 52 MHz | Unavailable | 131+0 | No PLL, No overclocking, Default behavior | 52 MHz | N |
| 80 MHz | 356+24 | 188+0 | PLL, Normal speed. | 80 MHz | N |
| 115 MHz | 356+24 | 188+0 | Overclock peripheral bus. (Voids warranty, may not work) | 115.5 MHz | Y |
| 160 MHz | 372+24 | 204+0 | PLL, Normal "overclock" mode | 80 MHz | ? |
| 173 MHz | 356+24 | 188+0 | Needs >.2s reset to boot. | 173 MHz | Y |
| 189 MHz | 356+24 | 188+0 | Frequently will not boot. | ~189 MHz | **YES** |
| 231 MHz | 372+24 | 204+0 | Overclock peripheral bus. (Voids warranty, may not work) | 115.5 MHz | Y |
| 320 MHz | 372+24 | 204+0 | Needs >.2s reset to boot. | 80 MHz | Y |
| 346 MHz | 372+24 | 204+0 | Needs >.2s reset to boot. | 173 MHz | Y |

Interestingly, you might notice that the way this works is with a 1040 MHz high speed PLL clock and divides from that.  When the clock rate is very high, i.e. 189/378 MHz, the PLL may or may not lock if the processor boots at all.  I found that my clock was wandering around when operating up there.

## More examples

See [cnlohr/nosdk8266_example](https://github.com/cnlohr/nosdk8266_example) for additional projects.

## Alternative build with Make and esputil

The following instructions apply only to the original Makefile workflow.

You'll need the xtensa compiler and a copy of esputil

Get and install esputil, my version of cpq's dependency-free, C esptool, so we don't need python.
```c
mkdir ~/esp
cd ~/esp
git clone https://github.com/cnlohr/esputil
cd esputil
make

cd ~/esp
wget https://dl.espressif.com/dl/xtensa-lx106-elf-gcc8_4_0-esp-2020r3-linux-amd64.tar.gz
tar xzvpf xtensa-lx106-elf-gcc8_4_0-esp-2020r3-linux-amd64.tar.gz
```

The second instructions from https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/get-started/linux-setup.html for xtensa-lx106 compiler
(Remember that you just need the compiler, so just download and uncompress the compressed file depending on your system and edit the makefile)

I strongly recommend using a Linux system.  Follow the information on Espressif docs site for more details and lists of Linux package prerequisites.

NOTE: On some linux systems, brltty may take over unnamed serial ports and make your day awful.  Uninstall it. `apt purge brltty pop-desktop`


### Altering the Makefile

The makefile has some defaults, however, you will likely need to modify the ESP_OPEN_SDK parameter to compile on your system, so they point to your esp open sdk.

```
ESPUTIL:=/.../esputil
GCC_FOLDER:=/.../xtensa-lx106-elf
```

Once done, save your Makefile and type:

```
make clean all burn
```

Cleaning, building and burning should only take about two seconds.  Yes, that means you can comfortably run through about 10 development cycles per minute.  Let's call this your DCPM rate. Remember kids, always find ways of maximizing your DCPM rate.


# Additional Remarks

All PLL settings are hard-coded for a 26 MHz external crystal.  This is probaly okay because almost everyone uses this.  However, it does mean you cannot use this project with any other crystals that are compatible with the ESP (i.e. 40 MHz crystals).

## Credits

A large portion of figuring out what's what was done by @pvvx, over at  his [esp8266web](https://github.com/pvvx/esp8266web/) repository.  Additionally, some of the header files are still licensed Espressif.  So, don't let the MIT license on the overarching project confuse you.

## Tips I Learned

1. GCC Xtensa will create smaller code if you have volatile pointers to arrays, rather than setting absolute memory addresses.  Indirect accessing isn't slower, and it makes smaller code.  Additionally, if you just store the pointer to the base of an array, like the IO MUX register, and you index into it multiple times, it doesn't need to take up prescious space holding that.

2. Avoid using macro's to do pointer arithmatic.  Also, try to find out where you are or'ing masks, etc. where you don't need to be.

3. Always make sure to have your function declarations available when used.  Failure to do this gimps -flto's ability to inline functions.

4. Compile with -g to make the assembly listing much easier to read. 

I'm sure there's more...
# Todo

* Figure out how to get rid of the prologue to main().  Even though it's marked as noreturn, GCC is doing stuff with the stack, etc.

* Add Sleep feature.

* Figure out why power consumption is higher than I would expect.


# Ancient notes

# PLL Valid Values

This table represents each possible value for the function rom_i2c_writeReg (103, 4, 1, 0xVAL), (you need replace "VAL" with the desired register, for example if in "VAL" you put 0xF9, you should expect the PLL running at 52 MHz)
"ERR" means that the ESP8266 won't boot
All frequencies are in MHz.

| | 0  | 1   | 2   | 3   | 4   | 5   | 6   | 7   | 8   | 9   | A   | B   | C   | D   | E   | F   |
|-| -- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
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

# Benchmark

To perform this benchmark I used this function, basically what I wanted to measure was the time that the ESP8266 took to define what numbers if the numbers from 0 to 100000 are prime.

I use this function on a for loop:

```
int is_prime(unsigned int n) {
   	if (n <= 1) {
   		return 0; // zero and one are not prime
   	}
   	unsigned int i = 0;
   	for (i = 2; i * i <= n; i++) {
       	if (n % i == 0) {
       		return 0;
       	}
    }
    return 1;
} 
```
(ofc all the other code was commented and we was just running this function)

The result of calculate 100k prime numbers was:

| Frequency | Required Time |
| --------- | ------------- |
| 52 MHz | 5055 ms |
| 80 MHz | 3281 ms |
| 115 MHz | 2298 ms |
| 160 MHz | 1634 ms |
| 173 MHz | 1540 ms |
| 189 MHz | 1400 ms |
| 231 MHz | 1170 ms |
| 320 MHz | 841 ms |
| 346 MHz | 750 ms |

