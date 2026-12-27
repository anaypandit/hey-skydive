#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
resources=".build/Hey Skydive.app/Contents/Resources"
[[ -e .build/lib.tar.bz2 && -e "$resources/unigram.txt" ]] || ./build.sh
stage=$(mktemp -d "$PWD/.build/examples.XXXXXXXX")
trap 'find "$stage" -depth -delete' EXIT
tar -xjf .build/lib.tar.bz2 -C "$stage" --strip-components 1
say -v Samantha "Hey Skydive" -o "$stage/example.wav" --file-format=WAVE --data-format=LEI16@16000
say -v Samantha "Skydive" -o "$stage/bare.wav" --file-format=WAVE --data-format=LEI16@16000
clang++ -std=c++17 -O2 -mmacosx-version-min=14.2 -ISources -I.build -fobjc-arc Tests/Setup/VoiceExampleTests.mm "$stage"/lib/*.a \
    -framework Foundation -framework Accelerate -framework CoreML -framework Cocoa -framework AVFoundation \
    -framework CoreMedia -framework CoreAudio -o "$stage/voice-examples"
"$stage/voice-examples" "$resources" "$stage/example.wav" "$stage/bare.wav"
