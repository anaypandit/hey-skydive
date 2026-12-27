# Using Hey Skydive

[OpenAI says background listening counts toward usage](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows). Hey Skydive lets you stop voice between conversations and restart it hands-free. Any usage savings are unmeasured.

> **Two different listeners.** When you say “stop listening,” you're talking to Skydive. The helper can still use your mic. To stop the helper too, turn off **Listen for wake word** in the menu bar panel or quit it.

## Try it

1. With ChatGPT open and Skydive hidden, say your selected wake phrase once. Pause until you see the Skydive mic turn on.
2. Ask a question. While Skydive shows Stop Voice or reports active audio input, the helper pauses wake detection.
3. Tell Skydive **“stop listening.”** Once Skydive returns to its idle voice state, the helper starts listening for the wake word again. Wait for **Listening** in the helper panel before the next request.

There are no simulated keystrokes. [VoiceControl.mm](../Sources/Skydive/VoiceControl.mm) uses macOS Accessibility to find an explicit Start Voice or unmute control in Skydive. If needed, it asks macOS to reopen the Skydive app. It checks the target process and input activity again before acting. A start is confirmed when Skydive reports microphone activity or offers a stop or mute control. If the first request goes unanswered, the helper can retry once after three seconds. It requires three fresh idle checks, an enabled Start Voice menu item, the same process and valid permissions. A timed-out Accessibility call prevents a retry.

## Before installing

- Use an Apple silicon Mac with macOS 26 or newer. Building requires current Command Line Tools with the macOS 27 SDK. Skydive has its own [availability and setup requirements](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows).
- Before trying your first hands-free start, open Skydive in ChatGPT once, complete its microphone setup and leave ChatGPT running. Your keyboard shortcut can be set to anything.
- The helper matches English control labels. On an unsupported build or another language it may be unable to find Start Voice. If the control is missing, the helper leaves the frontmost app alone.
- Read [how the microphone and permissions work](#privacy-and-permissions). This app can activate from another voice or a recording. Keep it paused around sensitive conversations.

## Install the Mac app

[Download Hey-Skydive.dmg](https://github.com/anaypandit/hey-skydive/releases/latest/download/Hey-Skydive.dmg) and open it. Drag **Hey Skydive** onto **Applications**. You can also select the app, press ⌘C, double-click **Applications** and press ⌘V. Leave the installer open and launch Hey Skydive from Applications. For an update, quit the helper first and replace the copy you normally use.

Apple hasn’t notarized this release. If macOS can’t verify Hey Skydive, click **Done**. Only proceed if you trust the download. Double-click **Security** in the installer and click **Open** if prompted. The shortcut takes you to the Security section of System Settings. [Find Open Anyway](../README.md#if-macos-blocks-the-app) next to Hey Skydive and confirm. Eject the installer once the app opens. [Apple explains the warning](https://support.apple.com/en-us/102445).

## Build from source

Download this repository and open Terminal in the project directory. Install Apple's command line tools with `xcode-select --install` if needed. Inspect [the build script](../build.sh) before running it.

```sh
./build.sh --install
```

The script fetches pinned dependencies over HTTPS, checks their SHA-256 hashes, builds locally and opens `~/Applications/Hey Skydive.app`. The app is ad hoc signed on your Mac. You can run `./build.sh` alone to compile without installing or opening anything.

## Set up your voice

Click **Start Setup**. If Skydive voice is active, stop it first.

1. Allow **Microphone**.
2. The app opens System Settings and a floating guide if it needs permission to control Skydive. [Allow control of Skydive](#allow-control-of-skydive). If you close the guide, use **Open Settings** in the panel to reopen it.
3. Once both permissions are in place, the guide closes and Voice Setup starts automatically, even if ChatGPT is closed. Say the phrase three times, then once more to test it.

**Keep Paused** leaves the helper off. **Skip for Now** during training uses the generic detector. Click the blue mic beside the power icon to start later. An existing profile stays on your Mac when you update.

After the test, the menu bar panel opens automatically. Open the app again from Applications to bring the panel back. If an earlier version quit during training, **Set Up My Voice** retries the prompts. **Use Built-In** keeps the generic detector.

- **Open Microphone** takes you to the permission switch for Hey Skydive. Turn it on to continue.
- **Open ChatGPT** launches the desktop app. Leave it running.
- **Open Settings** reopens the permission screen and the floating guide.

## Allow control of Skydive

On macOS 27.3 or later, **System & App Protection Override** lets you [limit control to one app](https://support.apple.com/en-us/149699). The first list asks **which app needs permission**. The second asks **which app it can control**.

1. Click **+** and choose **Hey Skydive** under **Recently Requested**. If it’s missing, use **Choose App…** and select Hey Skydive from Applications. Click **Choose Apps**. If Hey Skydive is already listed, click its info button instead.
2. Click **+** in the window for Hey Skydive. Drag **Skydive.app** from the guide to the middle of the file picker’s list. Check that **Skydive** is selected, click **Add** and confirm on your Mac.
3. Next to **Skydive**, change **Ask First** to **Always** so the wake phrase can start voice hands-free. Confirm and click **Done**.

**Without dragging** — Click **Copy Path**. In the file picker, press ⇧⌘G, paste with ⌘V or **Edit → Paste** and press Return. Then click **Add**. If the guide is waiting for Skydive, open Skydive in ChatGPT first.

**Older Macs** — In **Accessibility**, turn on **Hey Skydive**. If it’s missing, click **+**, select **Hey Skydive.app** in the file picker and click **Open**. This permission can apply across apps. If an old entry stops working after an update, remove that entry and add the new copy.

macOS may ask you to confirm or reopen the app. Wait for **Listening** before saying your phrase. **Open at login** is optional.

## Controls

- **Wake word** selects Skydive, Computer, Sky, Jarvis or one custom phrase. Use **Add Custom Wake Word…** to enter a word like Nova or a short phrase like Blue Moon.
- **Require “Hey”** adds “Hey” before the selected word. The preview shows the full phrase. With the switch off, the word alone is enough. The same setting appears in the right-click menu. Changing words keeps the switch in place. An update preserves your previous phrase, and a fresh install starts with “Hey Skydive”.
- Voice Setup uses the full phrase. If the switch is on, include “Hey” in each example. Changing the switch pauses a profile for the previous phrase. Switch back to reuse it. A short word can also trigger inside a longer sentence.
- **Sensitivity** lets you trade missed words against false triggers. For **Hey Skydive**, try **More sensitive** if the helper misses your voice. This lowers the required match score for a personal profile. At this setting, “Hey Skydive” also runs the built-in full phrase detector alongside your profile. Both checks share one wake per utterance.
- **Microphone → Automatic** follows the Mac’s current default input for wake detection and Voice Setup, including Bluetooth headsets. If the default is unavailable or virtual, Automatic falls back to the built-in microphone when available. The helper leaves the system input, output and Skydive’s own audio settings alone.
- **AirPods Play/Pause** is an optional setting in the right-click menu. [See how the stem and wake microphone work together](#airpods-playpause).
- **Closed lid or no built-in mic** — [Apple disconnects the built-in mic when the lid closes](https://support.apple.com/guide/security/hardware-microphone-disconnect-secbbd20b00b/web). If Automatic would need it, wake detection waits until it’s available. You can choose a headset or USB mic as the system input. Selecting a mic by name always pins it, including a Bluetooth mic. If you disconnect it, the helper waits for you to reconnect or change the selection.
- **Speaker echo** — When the Mac’s default built-in mic and built-in output are both in use, the helper requests macOS voice processing. It falls back to direct mic input if processing is unavailable. Nearby voices and leaked playback can still trigger it.
- **Voice Setup** takes three examples and one additional check. Leave about a second between repetitions. A successful setup saves a phrase-specific feature profile in `~/Library/Application Support/Hey Skydive/WakeProfile.plist`. Use **Forget Voice** in Voice Setup to remove it. Switching phrases disables the stored profile without deleting it. If you train the same phrase again with a Bluetooth headset, the profile keeps separate examples and the device identifier for that headset. Other microphones use the original examples. Training a different phrase replaces the profile. Other people and recordings can activate it.
- **Quit Hey Skydive** is the small power icon at the top right. Use the switch beside it to pause listening while keeping the helper open.

To uninstall, choose **Forget Voice** if you have a profile, disable **Open at Login**, quit from the menu bar panel, delete the app and remove its permission entries.

## AirPods Play/Pause

Choose **Microphone → Automatic**. Right-click the menu bar icon, select **AirPods Play/Pause** and confirm. Select it again to turn it off.

- **During playback**, sustained audio going to the default Bluetooth output moves wake detection to the Mac’s built-in mic if available. Allow a second or two for the switch. The stem controls media directly. Wake detection stays on the Mac mic for one minute after audio stops, then follows Automatic again. Apps that keep audio streams open can extend that time.
- **During Voice**, Skydive chooses its own microphone. Hey Skydive leaves the system input, output and AirPods call controls unchanged. It stops handling gestures during Voice Setup and yields when another app is using a mic.
- **When the headset mic is listening for the wake phrase**, macOS treats the mute gesture as a mic command. This includes a headset selected by name, a closed laptop or a Mac without a built-in mic. The optional feature uses [Apple’s mute handler](https://developer.apple.com/documentation/avfaudio/avaudioapplication/setinputmutestatechangehandler%28_%3A%29) to briefly mute the wake listener, send Play/Pause to the current media player and immediately resume wake listening. A system banner and tone can occur. Use the menu bar switch to pause wake detection.

Playback detection uses Core Audio activity and device routes. It does not capture output or read media titles. The headset-mic fallback uses the private macOS MediaRemote framework. Compatibility depends on macOS and the player. The helper never changes notification settings or sends simulated keystrokes.

## Privacy and permissions

The helper processes microphone buffers in memory using [openWakeWord](https://github.com/dscripka/openWakeWord) speech features for enrolled phrases. The built-in detector uses [sherpa-onnx](https://k2-fsa.github.io/sherpa/onnx/kws/index.html). It doesn't save audio, transcribe conversations, send audio over the network or read screen contents. Preferences such as the selected microphone and phrase are stored on this Mac. ChatGPT handles the session after activation under its own settings and data policies.

Accessibility is a broad system permission. This helper uses it to read Skydive’s Session menu and relevant button labels and invoke a voice-start action. It checks ChatGPT, the login session, current input device and permissions first. Wake detection pauses when ChatGPT closes or the session locks or sleeps. Training requires both permissions but can run while ChatGPT is closed. It cannot start Skydive during training.

[Core Audio activity](../Sources/Skydive/SkydiveState.h) indicates an active input stream. It cannot prove whether Skydive is interpreting particular speech. The helper checks Skydive and its agent separately from other apps. macOS can attribute a stream to a shared system service, so the helper also uses Skydive’s own Session menu and named buttons. If an audio query fails, it waits. It never treats another app’s use of the mic as evidence that Skydive is listening. A text-only task with the mic off can still be switched to voice. If an update changes the process identifier, labels or audio behavior, the handoff may fail. There is no automatic timeout that mutes a voice session.

## Package a Mac release

Run `./build.sh` followed by `./Packaging/build-dmg.sh` on an Apple silicon Mac. The second command installs the pinned packaging dependencies in a project virtual environment, builds a read-only disk image and verifies the app on the mounted volume and after copying it. It leaves the original app signature intact.

Attach `.build/Hey-Skydive.dmg` to the matching GitHub release. Keep that filename so the README download button follows the latest release. The optional ZIP can remain available for existing links.

## Project layout

| Folder | What it contains |
| --- | --- |
| [Sources/App](../Sources/App) | App entry point, menu bar panel and listening badge |
| [Sources/Setup](../Sources/Setup) | Permission prompts, Accessibility guide and voice setup |
| [Sources/Audio](../Sources/Audio) | Microphone capture, speaker routing and noise filtering |
| [Sources/WakeWord](../Sources/WakeWord) | Wake phrase selection, tokenization and detection |
| [Sources/VoiceProfile](../Sources/VoiceProfile) | Voice profiles, audio features and pronunciation matching |
| [Sources/Skydive](../Sources/Skydive) | Accessibility access, session state and voice controls |
| [Resources](../Resources) | App metadata and icons |
| [Packaging](../Packaging) | Model vocabulary, installer artwork and disk image scripts |
| [Tests](../Tests) | Test scripts and cases grouped by the feature they cover |

## Development

```sh
./Tests/run.sh
./Tests/voice-examples.sh
```

Tests exercise voice-state decisions and local synthetic speech from macOS `say`. They do not open the microphone. See [test results and live checks](testing.md) for the known false triggers and what still needs real-world testing.

[MIT license](../LICENSE) for the helper. See [third-party dependencies](../THIRD_PARTY.md) for the libraries and model downloaded at build time.
