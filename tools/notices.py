"""Collects the license texts of everything contained in the released firmware and installer.
Usage: python3 tools/notices.py <esp-idf> <toolchain share/licenses> <node_modules>"""
import pathlib, re, sys
idf, tc, nm = (pathlib.Path(p) for p in sys.argv[1:4])
root = pathlib.Path(__file__).resolve().parent.parent
c = idf / "components"
def rd(p): return pathlib.Path(p).read_text("utf-8", "replace").strip()
def head(p):
    """First comment block of a source file."""
    return re.sub(r"(?m)^ ?\* ?", "", re.search(r"/\*(.*?)\*/", rd(p), re.S).group(1)).strip()
def one(folder, *names):
    for n in names:
        hit = sorted(pathlib.Path(folder).glob(n))
        if hit: return rd(hit[0])
    raise SystemExit(f"license missing in {folder}")
apache = rd(idf / "LICENSE")
copyright_rst = rd(idf / "docs/en/COPYRIGHT.rst")
hal = copyright_rst.split("Xtensa libhal MIT License")[1].split("TinyBasic Plus MIT License")[0].strip("= \n")
A = "Apache License 2.0, full text at the end of this file."
BSD3 = """Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
following conditions are met:
* Redistributions of source code must retain the above copyright notice, this list of conditions and the following
  disclaimer.
* Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
  disclaimer in the documentation and/or other materials provided with the distribution.
* Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products
  derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE."""
parts = [
 ("Waveshare ESP32-S3-Touch-AMOLED-2.41-V2 examples", "Display start-up sequence and pin assignment in main/hw/board.c are based on these examples.\nhttps://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.41-V2\n" + A),
 ("Bosch eBike Live Data Interface, live_data.proto", "Field numbers and types in main/core/ldi.* follow this definition (SPDX: Apache-2.0).\n" + A),
 ("ha-bosch-ebike (used as reference for the Bluetooth sequence)", "https://github.com/Xunil99/ha-bosch-ebike\n\n" + rd(root / "tools/licenses/ha-bosch-ebike.txt")),
 ("bosch-ldi (used as reference)", "https://github.com/coloboxp/bosch-ldi\n\n" + rd(root / "tools/licenses/bosch-ldi.txt")),
 ("ESP-IDF including Bluetooth controller, PHY and coexistence libraries", "Copyright (C) 2015-2026 Espressif Systems (Shanghai) CO LTD\nhttps://github.com/espressif/esp-idf\n" + A),
 ("Apache Mynewt NimBLE", rd(c / "bt/host/nimble/nimble/NOTICE") + "\n" + A),
 ("TinyCrypt", rd(c / "bt/host/nimble/nimble/ext/tinycrypt/LICENSE")),
 ("Mbed TLS (used under the Apache License 2.0)", "Copyright The Mbed TLS Contributors\n" + A),
 ("FreeRTOS kernel", rd(c / "freertos/FreeRTOS-Kernel/LICENSE.md")),
 ("TLSF allocator", head(c / "heap/tlsf/tlsf.c") + "\n\n" + BSD3),
 ("Xtensa HAL and headers", hal),
 ("Newlib", one(c / "newlib", "COPYING.NEWLIB", "**/COPYING.NEWLIB")),
 ("GCC runtime libraries (libgcc, libstdc++), GPL-3.0 with GCC Runtime Library Exception 3.1", "The exception permits distributing the compiled program under other terms.\n\n" + rd(tc / "gcc/COPYING.RUNTIME")),
 ("LVGL 9.3.0", rd(root / "components/lvgl/LICENCE.txt")),
 ("Barlow Semi Condensed (converted font files in main/ui/fonts)", rd(nm / "@fontsource/barlow-semi-condensed/LICENSE")),
 ("esptool-js 0.8.0 (installer)", "Copyright Espressif Systems (Shanghai) CO LTD\nhttps://github.com/espressif/esptool-js\n" + A),
 ("esp-flasher-stub (installer, used under the MIT License)", one(nm / "esp-flasher-stub", "LICENSE-MIT", "LICENSE*")),
 ("pako (installer)", one(nm / "pako", "LICENSE*") + "\n\nPortions derived from zlib:\n\n" + rd(nm / "pako/lib/zlib/README")),
 ("Apache License 2.0", apache),
]
line = "=" * 78
txt = "THIRD-PARTY NOTICES\n\nLicenses of the components contained in the source code, the firmware and the installer.\n\n"
txt += "\n\n".join(f"{line}\n{t}\n{line}\n\n{b}" for t, b in parts if b) + "\n"
(root / "THIRD_PARTY_NOTICES.txt").write_text(txt, "utf-8")
print(len(parts), "components,", len(txt) // 1024, "KB")
