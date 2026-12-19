"""PlatformIO targets for ESP8266 ROM boot images."""
from os.path import join

from SCons.Script import COMMAND_LINE_TARGETS, Default, DefaultEnvironment, Move

env = DefaultEnvironment()
board = env.BoardConfig()
if env.get("PIOFRAMEWORK") != ["nosdk8266"]:
    env.Exit("Set framework = nosdk8266 in platformio.ini")
prefix = "xtensa-lx106-elf-"
env.Replace(
    NOSDK8266_DIR=env.PioPlatform().get_dir(),
    CC=prefix + "gcc",
    CXX=prefix + "g++",
    AS=prefix + "as",
    AR=prefix + "gcc-ar",
    RANLIB=prefix + "gcc-ranlib",
    OBJCOPY=prefix + "objcopy",
    GDB=prefix + "gdb",
    SIZETOOL=prefix + "size",
    SIZEPROGREGEXP=r"^(?:\.text|\.data)\s+([0-9]+).*",
    SIZEDATAREGEXP=r"^(?:\.data|\.bss)\s+([0-9]+).*",
    SIZECHECKCMD="$SIZETOOL -A -d $SOURCES",
    SIZEPRINTCMD="$SIZETOOL -B -d $SOURCES",
    PROGSUFFIX=".elf",
    ESPTOOL=join(env.PioPlatform().get_package_dir("tool-esptoolpy"), "esptool.py"),
)
if env.get("PROGNAME", "program") == "program":
    env.Replace(PROGNAME="firmware")

tool = '"$PYTHONEXE" "$ESPTOOL" --chip esp8266'
image = join("$BUILD_DIR", "${PROGNAME}.bin")
if "nobuild" in COMMAND_LINE_TARGETS:
    elf = "$PROGPATH"
    env.Alias("nobuild", image)
else:
    elf = env.BuildProgram()
    flash_hz = int(str(board.get("build.f_flash")).rstrip("Ll"))
    flash_bytes = int(board.get("upload.maximum_size"))
    if flash_hz not in (20000000, 26000000, 40000000, 80000000):
        env.Exit("Invalid SPI flash frequency")
    if flash_bytes not in (262144, 524288, 1048576, 2097152, 4194304, 8388608, 16777216):
        env.Exit("Invalid SPI flash size")
    env.Replace(
        FLASH_MODE=board.get("build.flash_mode"),
        FLASH_FREQ="%dm" % (flash_hz // 1000000),
        FLASH_SIZE=("%dKB" % (flash_bytes // 1024) if flash_bytes < 1048576
                    else "%dMB" % (flash_bytes // 1048576)),
    )
    # esptool 3 treats -o as a prefix for v1 images. The linker places all
    # code and initialized data in RAM, so only the offset-zero file is used.
    image = env.Command(image, elf, [
        env.VerboseAction(
            tool + " elf2image --version 1 --flash_mode $FLASH_MODE"
            ' --flash_freq $FLASH_FREQ --flash_size $FLASH_SIZE -o "${TARGET}." "$SOURCE"',
            "Building $TARGET"),
        Move("$TARGET", "${TARGET}.0x00000.bin"),
    ])
    env.Depends(image, "checkprogsize")

env.AddPlatformTarget("size", elf, env.VerboseAction("$SIZEPRINTCMD", "Size of $SOURCE"),
                      "Program Size")
env.AddPlatformTarget("image_info", image,
                      env.VerboseAction(tool + ' image_info "$SOURCE"', "Inspecting $SOURCE"),
                      "ROM image information")
env.AddPlatformTarget("upload", image, [
    env.VerboseAction(env.AutodetectUploadPort, "Looking for upload port..."),
    env.VerboseAction(tool + ' --port "$UPLOAD_PORT" --baud $UPLOAD_SPEED'
                      ' write_flash 0x0 "$SOURCE"', "Uploading $SOURCE"),
], "Upload")
Default(env.Alias("buildprog", image))
