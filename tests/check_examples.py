"""Check all six NodeMCU samples, optionally comparing standalone builds."""
import argparse
from pathlib import Path

from check_image import check


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compare", action="store_true",
                        help="Require an identical build in each example folder")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    for demo in ("blink", "uart_echo", "button", "pwm_fade", "timers", "i2c_scan"):
        path = Path(".pio/build") / demo / "firmware.bin"
        check(root / path, 2, 0x40)
        if args.compare:
            standalone = root / "examples" / demo / path
            check(standalone, 2, 0x40)
            assert (root / path).read_bytes() == standalone.read_bytes(), demo
            print(f"{demo}: identical binaries")
