#!/usr/bin/env bash
# Build Go codegen tools, regenerate samples, golden-diff, and compile-check outputs.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TOOLS="$ROOT/tools"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT

echo "==> Building gencfg / genmsg / genstat"
(cd "$TOOLS/gencfg" && go build -o "$WORKDIR/gencfg" .)
(cd "$TOOLS/genmsg" && go build -o "$WORKDIR/genmsg" .)
(cd "$TOOLS/genstat" && go build -o "$WORKDIR/genstat" .)

echo "==> Regenerating samples into temp dir"
# gencfg
cp "$TOOLS/gencfg/CfgLoader_h.tpl" "$TOOLS/gencfg/sample.cfg" "$WORKDIR/"
(cd "$WORKDIR" && ./gencfg sample.cfg Sample)
diff -u "$TOOLS/gencfg/SampleCfgLoader.h" "$WORKDIR/SampleCfgLoader.h"

# genmsg
cp "$TOOLS/genmsg/Struct_h.tpl" "$TOOLS/genmsg/struct.xml" "$WORKDIR/"
(cd "$WORKDIR" && ./genmsg struct.xml Struct_h.tpl Struct.h)
diff -u "$TOOLS/genmsg/Struct.h" "$WORKDIR/Struct.h"

# genstat (reads ./stat.xml and writes ./StatMng.h)
cp "$TOOLS/genstat/StatMng_h.tpl" "$TOOLS/genstat/stat.xml" "$WORKDIR/"
(cd "$WORKDIR" && ./genstat)
diff -u "$TOOLS/genstat/StatMng.h" "$WORKDIR/StatMng.h"

echo "==> Compile-checking generated headers"
CXX="${CXX:-g++}"
cat > "$WORKDIR/codegen_smoke.cpp" << 'CPP'
#include "fakengine.h"
#include "SampleCfgLoader.h"
#include "Struct.h"
#include "StatMng.h"

int main()
{
    CSampleCfgLoader cfg;
    Fproto::NetMsg msg;
    CGameStatMng stat;
    (void)cfg;
    (void)msg;
    (void)stat;
    return 0;
}
CPP

"$CXX" -std=c++17 -c "$WORKDIR/codegen_smoke.cpp" \
    -I"$WORKDIR" \
    -I"$ROOT/fakengine" \
    -o "$WORKDIR/codegen_smoke.o"

echo "==> Codegen golden diff + compile check OK"
