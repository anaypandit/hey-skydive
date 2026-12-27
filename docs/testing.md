# What the tests cover

The table below records earlier generic detector checks on a single Apple silicon Mac with macOS 26.1. These synthetic results do not measure personalized accuracy in a room.

## First launch

After building, run `./Tests/first-run.sh` in an interactive macOS session. The test uses simulated devices, isolated preferences, a temporary profile directory and synthetic features. It clicks Start Setup, checks that no audio capture starts before both grants, and verifies automatic progression from microphone approval to the floating access guide and then to speaking prompts with ChatGPT closed. It checks a 90-second delay before the first example and 40 seconds between examples with a simulated clock. It also covers delayed microphone access, deferred setup, upgrading an unfinished invitation, skipping, the fourth check and cancellation with an existing profile. It also checks that regular wake detection still waits for ChatGPT and Accessibility. It does not use the microphone or start Skydive.

The panel tests in the first-run suite check recovery when an older build saved no profile, opening after setup, the microphone and control buttons, returning to the compact listening view, reopening from Finder and cancelling retraining while paused. The tests check the draggable tile’s hit area, the helper URL on older Macs, the Skydive target on newer Macs, a missing target, the fallback after a rejected drop, reopening Settings when the prompt is suppressed, and dismissal of the guide after approval. The suite simulates the permission results. It does not change macOS permissions.

For a live check with fresh permissions, install the downloaded disk image through Finder. Start setup, allow the microphone and [choose Skydive only](guide.md#allow-control-of-skydive). With the second file picker open, drop the tile into its file list. Check that it selects Skydive and enables **Add**. Repeat with **Copy Path** before confirming. Verify the guide closes when access is granted, the speaking prompts follow and the panel opens after the fourth phrase. Pause, resume and reopen the app to check that setup stays complete.

Run `./Tests/voice-examples.sh` to send synthesized speech through the production listener on a background queue. It waits for the audio stack to unwind before processing the queued samples. It checks three examples, a fourth verification, discarded callbacks after replacement and shutdown, and one wake from the trained listener. The test uses a temporary WAV and never opens a microphone.

## Microphone list

The audio tests in `./Tests/run.sh` cover hardware transports and microphone terminal types. The panel test compares both menus with the verified inputs. The first-run test checks that a filtered system default cannot bypass this list and that a saved, unavailable selection stays paused.

For a hardware check, connect an external display and a headset. Open the panel and the right-click menu. Check that each lists **Automatic** and one entry per connected mic. Speakers, output-only displays and aggregate devices should be absent. Select a mic, disconnect it, then reconnect it to verify that the app waits for the chosen mic.

## Automatic microphone switching

The first-run suite simulates a switch from built-in speakers to Bluetooth and Bluetooth LE. It checks that Automatic follows the new default input, releases speaker processing, ignores a stale wake and avoids restarting on each poll. It also covers a closed lid, no built-in mic, manual selection, reconnection and USB input.

Set **Microphone → Automatic**, then connect AirPods and confirm that macOS selects them as the default input. Right-click the menu bar icon to verify the active microphone. Disconnect and reconnect the AirPods to check both directions. Select the Mac’s microphone by name and repeat to confirm the selection stays pinned.

With **AirPods Play/Pause** on and **Automatic** selected, play media through the headphones. Check that the wake microphone moves to the built-in mic and the system default stays on AirPods. Pause and resume from the stem. Check for a single transition per press without a microphone banner or tone. Stop playback for over a minute and check the wake input returns to AirPods. Try a named headset selection and a closed lid separately. The fallback should toggle the current player and rearm wake detection, though macOS can signal the mic change. Verify the app releases its handler during calls.

The first-run suite uses a fake audio application and a simulated clock for gesture handling, call handoff, short sounds, paused media, timeout and opt-out. No system media commands are sent in tests.

The voice example test also runs a full phrase against an unrelated synthetic profile. It checks that **More sensitive** recovers a missed “Hey Skydive”, that **Balanced** keeps the stricter profile match, and that the two detectors agree on a single wake without accepting the bare word.

## Menu bar panel

Run `./Tests/panel.sh` in an interactive macOS session to check the menu bar panel’s position, rounded corners, controls and animations. The test uses a separate process and leaves the listener off.

## Require “Hey”

Run `./Tests/phrases.sh` to check the four presets, a custom word (Nova) and a custom phrase (Blue Moon) using three synthetic voices. It tests the word alone with the switch off, the prefixed phrase with it on, and bare-word rejection with it on. It also tests the prefix check with synthetic voice profiles. These are regression checks using generated clips, not estimates of recognition in a room.

The first-run tests cover settings migration, preview selection, custom word edits, a missing prefix during training, ignoring stale detections and restoring a matching profile. The panel tests check that the switch receives clicks and matches the right-click menu.

## Reproduce the generic detector tests

Run `./build.sh` and `./Tests/run.sh` from the project root. The script generates 270 local WAV files with six macOS voices and caches them in `.build/trials`. It runs each clip through two phrase settings twice, first clean and then with attenuation, synthetic reflections and noise. It uses Balanced sensitivity. Voice availability and synthesis can vary across macOS versions.

| Test | Clean | Simulated room |
| --- | ---: | ---: |
| “Computer” detected | 6/6 | 6/6 |
| False activations on “computers,” “compute,” “commuter” | 4/18 | 4/18 |
| Other clips triggering “Computer” | 0/246 | 0/246 |
| “Hey Sky” detected | 18/18 | 18/18 |
| “Hey Sky” followed immediately by a command | 12/12 | 10/12 |
| Activations on similar phrases including “Hey Skydive” | 27/54 | 29/54 |
| Other clips triggering “Hey Sky” | 0/186 | 0/186 |

On macOS 27.4, the 1.5.9 setup build missed the simulated-room thresholds for the optional “Hey Sky” preset. It recognized 16/18 examples and 9/12 immediate commands. It also fired on 32/54 similar phrases and 1/186 other clips. These checks use the generic detector for the shorter phrase. Use the full “Hey Skydive” phrase when setting up the app.

The earlier “Computer” detector fired on 13 of the 18 similar clips in each condition. Competing token sequences and a slightly longer wait for the word ending reduced that to four. All four remaining false triggers were “computers.” These same six voices informed the tuning. An additional informal check with four other synthetic voices detected “Computer” in three of four clean clips and one of four noisy clips. Speaking clearly and leaving a pause after the wake word helps separate it from the next command. Speech containing the actual word can activate the helper.

[Voice control tests](../Tests/Skydive/VoiceControlTests.mm) cover start and stop labels, hidden panels, visible controls, unknown states, expired requests, stale detections, permission loss, changed sessions, inactive desktops and duplicate suppression. They send no events to Skydive. They include a regression check for an active Stop Voice control when per-process audio looks idle. The separate live checks below require an installed copy.

## Neural profile checks

The stream and noise test commands also run [the neural regression test](../Tests/VoiceProfile/NeuralMatcherTests.cpp). It checks enrollment, irregular input chunks, duplicate suppression, a different phrase and rearming. The background statistics in [SpeechStats.inc](../Sources/VoiceProfile/SpeechStats.inc) come from synthesized speech only. The detector removes features common to ordinary speech before comparing each rolling window with three local examples. Test live with the same microphone and distance used for setup.

## Continuous listening

Run `./Tests/run.sh --stream` to exercise **Hey Skydive** at **More sensitive**. It keeps a single detector running across 18 synthetic positive clips and 60 negative clips, with randomized quiet gaps. It repeats the sequence at three buffer sizes, clean and with simulated room noise. It checks for missed, duplicate and unexpected wakes. The clips also informed tuning, so the results do not predict accuracy with a particular voice or microphone.

Run `./Tests/run.sh --noise` for a larger comparison. Fourteen synthesized voices at three rates give 42 positive clips. The script checks clean speech, simulated reflections and noise, fan-like noise, and reflections with shorter gaps. It tests 156 near matches and unrelated sentences both clean and with simulated room noise. These tests use synthetic microphone input and cannot establish how much speaker echo macOS removes.

## Live checks before relying on a build

Use a non-sensitive desktop and a quiet room. The following checks need a Mac with Skydive access.

1. Hide Skydive, say the selected phrase, then pause. Confirm voice starts. Repeat with Skydive fully quit and ChatGPT still running. The helper must never press a keyboard shortcut.
2. While Skydive listens, look for **Voice active** in the panel. Saying the phrase again should leave the panel alone. Skydive can still hear your speech.
3. Tell Skydive “stop listening.” Wait for the helper to show **Listening**, then repeat step 1. If the helper remains paused, Skydive may still hold the audio stream.
4. Check that turning off **Listen for wake word**, quitting ChatGPT, locking the Mac and disconnecting a pinned input each stop detection. Test again after resuming.
5. Try normal conversation and background TV. If you see unwanted activations, change sensitivity, pick a different phrase or pause the helper.

The app checks the voice controls and microphone input. A text-only task can still be active while the mic is off. The local helper cannot confirm that a particular voice command was understood or that usage has ended.

## Local integration diagnostics

An explicit launch with `--diagnostics` writes the current listener status, whether capture has received a non-silent signal, whether echo cancellation is active, a classification of the voice control and the most recent result to local user defaults. The diagnostics include event counts and whether the latest request retried. Normal quit clears these fields. Adding `--listen-only` suppresses voice starts during a four-minute detection check. Voice starts resume automatically at the end of the check. The optional `--test-voice` launch argument requests one real activation once capture is ready during the first eight seconds. It requires prior setup and all the usual permission and state checks. Neither option is used at login.
