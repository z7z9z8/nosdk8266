"""Build the runtime shipped with this platform, separately from the app."""
from os.path import join

from SCons.Script import Import

Import("env")
root = env.PioPlatform().get_dir()
hz = int(env.subst("$BOARD_F_CPU").rstrip("Ll"))
mhz, remainder = divmod(hz, 1000000)
if remainder or mhz not in (52, 80, 115, 160, 173, 189, 231, 320, 346):
    env.Exit("Unsupported board_build.f_cpu for nosdk8266: %d Hz" % hz)

# Pass the same target options at link time for LTO. No SDK or CRT startup.
flags = ["-Ofast", "-flto", "-mlongcalls", "-mno-serialize-volatile", "-g"]
env.Append(
    CPPDEFINES=["ESP8266", ("F_CPU", hz), ("MAIN_MHZ", mhz)],
    CPPPATH=[join(root, "include")],
    CCFLAGS=flags + ["-ffreestanding"],
    LINKFLAGS=flags + [
        "-nostdlib", "-Wl,-e,main,--require-defined=main",
        "-Wl,-Map", "-Xlinker", env.subst("$BUILD_DIR/${PROGNAME}.map"),
    ],
    LIBS=["gcc"],
)
scripts = [join(root, "ld", name) for name in ("linkerscript.ld", "addresses.ld")]
for script in scripts:
    env.Append(LINKFLAGS=["-T", script])
env.Depends("$PROGPATH", scripts)
env.BuildSources("$BUILD_DIR/FrameworkNoSDK", join(root, "src"),
                 "+<nosdk8266.c> +<delay.S>")
