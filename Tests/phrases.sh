#!/bin/bash
# Synthetic speech only. No microphone, saved profile or live Skydive session.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ -f ".build/Hey Skydive.app/Contents/Resources/unigram.txt" && -x .build/check ]] || ./build.sh
mkdir -p .build/phrases
for voice in Samantha Daniel Karen; do
  for word in Skydive Sky Computer Jarvis Nova 'Blue Moon'; do
    for phrase in "$word" "Hey $word"; do
      file=".build/phrases/$voice-$phrase.wav"
      if [[ ! -s "$file" ]]; then
        say -v "$voice" -o "$file" --file-format=WAVE --data-format=LEI16@16000 "$phrase"
      fi
    done
  done
done
lib=$(mktemp -d "$PWD/.build/phrases-lib.XXXXXXXX")
trap 'find "$lib" -depth -delete' EXIT
tar -xjf .build/lib.tar.bz2 -C "$lib" --strip-components 1
clang++ -std=c++17 -O2 -ISources -I.build Tests/WakeWord/WakePhraseTests.cpp "$lib"/lib/*.a \
  -framework Foundation -framework Accelerate -framework CoreML -o .build/phrase-test
.build/phrase-test '.build/Hey Skydive.app/Contents/Resources' .build/phrases
