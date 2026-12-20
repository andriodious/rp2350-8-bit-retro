"""Reject changes that introduce a call or literal into XIP in the LCD flash loop."""
import re
import subprocess
import sys


def check(objdump, image):
    # No callbacks, library copies or veneers while core 0 has XIP disabled.
    calls = {
        "flash_serve": {"board_display_flash_poll"},
        "board_display_flash_poll": {"arc_scan", "nula_active_source"},
        "arc_scan": set(),
        "nula_active_source": set(),
    }
    for name, allowed in calls.items():
        asm = subprocess.check_output(
            [objdump, "-d", "--disassemble=" + name, image], text=True)
        if not re.search(r"^200[0-7][0-9a-f]{4} <" + name + r">:", asm, re.M):
            sys.exit(f"{name} missing from SRAM")
        for line in asm.splitlines():
            if not re.match(r"^\s*[0-9a-f]+:", line):
                continue
            target = re.search(r"\b([0-9a-f]{8}) <([^>+]+)", line)
            outside = target and (not 0x20000000 <= int(target[1], 16) < 0x20080000
                                  or target[2] not in allowed | {name})
            indirect = re.search(r"\b(blx|tbb|tbh)\b|\bbx\s+(?!lr\b)|\bldr\S*\s+pc,", line)
            xip = re.search(r"\.word\s+0x1[0-9a-f]{7}\b", line)
            if outside or indirect or xip:
                sys.exit(f"Unsafe A3000 LCD flash path in {name}: {line}")
    print("A3000 LCD flash loop: SRAM placement, calls and literal pools passed")


if __name__ == "__main__":
    check(*sys.argv[1:])
