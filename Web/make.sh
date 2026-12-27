#!/bin/sh
# Builds the browser test page: sh Web/make.sh out   (needs clang, wasi-libc and libc++ for wasm32)
set -e
here=$(cd "$(dirname "$0")" && pwd); out=${1:-out}; mkdir -p "$out"; tmp=$(mktemp -d)
clang++ --target=wasm32-wasi -O3 -std=c++17 -fno-exceptions -mexec-model=reactor -Wl,--strip-all -o "$tmp/e.wasm" "$here/web.cpp"
c++ -std=c++17 -o "$tmp/dump" "$here/dump.cpp" && "$tmp/dump" > "$tmp/spec.json"
python3 - "$here/page.html" "$tmp" "$out/index.html" <<'P'
import base64, json, pathlib, sys
page, tmp, out = map(pathlib.Path, sys.argv[1:])
d = json.loads((tmp / 'spec.json').read_text()); d['wasm'] = base64.b64encode((tmp / 'e.wasm').read_bytes()).decode()
out.write_text(page.read_text().replace('/*DATA*/', 'const SHPITZ=' + json.dumps(d) + ';'))
P
rm -r "$tmp"
