# SPDX-License-Identifier: Apache-2.0
"""Builds the single-file installer.
Usage: python3 installer/build.py <de|en> <merged firmware .bin> <output .html> [folder with node_modules]
Needs: npm i esptool-js@0.8.0 esbuild"""
import base64, gzip, html, os, pathlib, re, subprocess, sys
here = pathlib.Path(__file__).resolve().parent
lang, fw, out = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
node = pathlib.Path(sys.argv[4] if len(sys.argv) > 4 else here).resolve() / "node_modules"
js = subprocess.run([str(node / ".bin/esbuild"), str(here / "install.js"), "--bundle", "--minify", "--format=iife", "--target=chrome100"],
                    env={**os.environ, "NODE_PATH": str(node)}, capture_output=True, text=True, check=True).stdout
ver = re.search(r'PROJECT_VER "([^"]+)"', (here.parent / "CMakeLists.txt").read_text()).group(1)
page = (here / f"page.{lang}.html").read_text("utf-8")
page = page.replace("@VER@", ver).replace("@NOTICES@", html.escape((here.parent / "THIRD_PARTY_NOTICES.txt").read_text("utf-8")))
page = page.replace("@FW@", base64.b64encode(gzip.compress(fw.read_bytes(), 9, mtime=0)).decode()).replace("@JS@", js.replace("</script", "<\\/script"))
out.write_text(page, "utf-8")
print(out.name, len(page) // 1024, "KB")
