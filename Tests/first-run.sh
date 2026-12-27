#!/bin/bash
# Requires an interactive macOS session. Only synthetic frames reach this test.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ -e .build/c-api.h && -e .build/onnxruntime_c_api.h && -e ".build/Hey Skydive.app/Contents/Resources/unigram.txt" ]] || ./build.sh
stage=$(mktemp -d "$PWD/.build/setup.XXXXXXXX")
trap 'find "$stage" -depth -delete' EXIT
export HEY_SETUP_TEST_DIR="$stage"
python3 - <<'PY'
import os
stage=os.environ['HEY_SETUP_TEST_DIR']
s=open("Sources/App/Main.mm").read()
store=open("Sources/VoiceProfile/VoiceProfile.h").read()
start=store.index("    NSURL *base=")
store=store[:start]+'    return [NSURL fileURLWithPath:[NSProcessInfo.processInfo.environment[@"HEY_SETUP_TEST_DIR"] stringByAppendingPathComponent:@"profile.plist"]];\n'+store[store.index("}",start):]
open(stage+"/TestStore.h","w").write(store)
s=s.replace("VoiceProfile/VoiceProfile.h","TestStore.h")
s=s[:s.index('static NSUserDefaults *prefs')]+'#include "Setup/MockDevices.inc"\n'+s[s.index("static AVCaptureDevice *selectedMic"):]
s=s.replace('#import "Skydive/SkydiveAccess.h"','').replace('#import "Audio/HeadsetPlayback.h"', '')
s=s[:s.index('static BOOL openPrivacyPane')] + s[s.index('#include "Setup/AccessibilityGuide.inc"'):]
s=s.replace('[AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeAudio]','(id)systemMic').replace('[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]','(micPermission ? AVAuthorizationStatusAuthorized : AVAuthorizationStatusDenied)')
s=s.replace('#import "Audio/SpeakerInput.h"','static bool onSpeakers=false; static BOOL speakerRoute(AVCaptureDevice *d){return onSpeakers;}')
s=s.replace('skydiveMic()', 'voiceState').replace('availableMicrophones()', 'microphones()')
s=s.replace('#include "App/MenuBarPanel.inc"', '#include "App/MenuBarPanel.inc"\n#include "Setup/FirstRunTests.inc"')
s=s[:s.index('int main()')]+ 'int main(){ @autoreleasepool {return [[App new] testSetup];} }'
open(stage+"/test-setup.mm","w").write(s)
PY
clang++ -std=c++17 -O2 -ISources -ITests -I"$stage" -I.build -fobjc-arc "$stage/test-setup.mm" -framework Cocoa -framework QuartzCore -framework AVFoundation -framework CoreAudio -framework ServiceManagement -framework Accelerate -o "$stage/test-setup"
"$stage/test-setup"
