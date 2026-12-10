#!/usr/bin/env python3
"""GoldenEye 007 PS5: the one PS5 change to the generated code.

rexglue codegen writes the same C++ for every platform, except that the
PS5's 16 KB pages put guest addresses from 0xE0000000 0x1000 higher in host
memory, as on Windows and arm64 macOS (rex::memory::detail::PhysicalHostOffset).
The generated PCH decides that with a preprocessor test; this adds the PS5 to
it. Idempotent: run it after every codegen.

    ps5_patch_generated.py <generated dir>
"""
import pathlib
import sys

gen = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "generated")
pch = gen / "ge_pch.h"
if not pch.exists():
    sys.exit(f"{pch}: not found (run codegen first)")

text = pch.read_text()
old = "#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)\n"
new = "#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64) || REX_PLATFORM_PS5\n"
if new in text:
    print(f"{pch}: already patched")
elif old in text:
    pch.write_text(text.replace(old, new))
    print(f"{pch}: 0xE0000000 host offset on the PS5")
else:
    sys.exit(f"{pch}: the host offset test was not found - check the generated code")
