#!/bin/bash
# Exercise the panel in a standalone test process without starting the listener.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ -e .build/lib.tar.bz2 && -e .build/c-api.h && -e .build/onnxruntime_c_api.h ]] || ./build.sh
stage=$(mktemp -d "$PWD/.build/panel.XXXXXXXX")
trap 'find "$stage" -depth -delete' EXIT
tar -xjf .build/lib.tar.bz2 -C "$stage" --strip-components 1
python3 - "$stage/PanelTests.mm" <<'PY'
from pathlib import Path
import sys
source = Path("Sources/App/Main.mm").read_text()
marker = '#include "App/MenuBarPanel.inc"'
if source.count(marker) != 1 or source.count('[app run];') != 1:
    sys.exit("Check the panel test entry point in Sources/App/Main.mm")
source = source.replace(marker, marker + '\n#include "App/MenuBarPanelTests.inc"')
Path(sys.argv[1]).write_text(source.replace('[app run];', 'return [delegate checkPanel];'))
PY
clang++ -std=c++17 -O2 -ISources -ITests -I.build -fobjc-arc "$stage/PanelTests.mm" \
    Sources/Audio/Listener.mm Sources/Skydive/VoiceControl.mm "$stage"/lib/*.a \
    -framework Foundation -framework Accelerate -framework CoreML -framework Cocoa \
    -framework QuartzCore -framework ApplicationServices -framework AVFoundation \
    -framework CoreMedia -framework CoreAudio -framework IOKit -framework ServiceManagement \
    -o "$stage/panel-tests"
"$stage/panel-tests"
