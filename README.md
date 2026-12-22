<div align="center">

<img src="docs/images/app-icon.png" width="96" alt="Blue Hey Skydive cursor icon">

# Hey Skydive for Mac

**Anay Pandit’s edition** · [@anaypandit](https://github.com/anaypandit) · **v1.5.4**

Say **“Hey Skydive”** or teach your Mac a phrase of your own to start ChatGPT’s Skydive voice.

[Download for Apple silicon](https://github.com/anaypandit/hey-skydive/releases/latest) · [First launch](#first-launch) · [Voice Setup](#voice-setup) · [Build from source](#build-from-source)

<img src="docs/images/listening.png" alt="Light panel in Listening mode with Hey Skydive, More sensitive and Automatic input" width="48%"> <img src="docs/images/custom-panel.png" alt="Dark panel configured for the custom phrase Hey Nova and a Bluetooth headset" width="48%">

<sub>Example settings in light and dark mode. All pictures use isolated app views and sample devices.</sub>

</div>

Ask a question, tell Skydive **“stop listening,”** and come back hands-free. Hey Skydive listens for your chosen phrase locally while ChatGPT is open. When it hears a match, it asks Skydive to start voice and waits for confirmation. Once Skydive takes over, the helper releases the microphone.

## What Anay added

[Anay Pandit](https://github.com/anaypandit) designed and developed this edition so you can choose your own phrase, train it in your own voice and manage it from one panel.

| Feature | In this edition |
| --- | --- |
| [Personal wake detection](Sources/NeuralWake.hpp) | A local neural matcher checks pronunciation every 80 ms, without waiting for a quiet gap. Three spoken examples and a fourth check personalize it. |
| [Custom phrases](Sources/Custom.hpp) | Type your own English wake phrase and train it from the menu bar. |
| [First-run setup](Sources/VoiceSetup.inc) | A guided walkthrough starts when the mic is ready. You can skip, retrain or delete your profile. |
| [Native Mac interface](Sources/Panel.inc) | A new app icon and cursor, animated glass panel, live status badge, blue setup mic and separate power button. |
| [Audio handling](Sources/Listener.mm) | Automatic input follows the system device, including AirPods. On supported built-in speaker routes, the helper requests echo cancellation. |
| [Voice recovery](Sources/VoiceControl.mm) | More Skydive controls are recognized, cold launches have time to finish, and a stalled start gets one guarded retry. |
| [Testing](docs/testing.md) | New tests cover enrollment, changing audio buffers, background noise, wake timing and recovery. |

This work builds on [casperamy’s original v1.3](https://github.com/casperamy/hey-skydive/tree/6ce9361a7e0e9c09c44514cf65fb577a4a2b64ec), which introduced the menu bar helper, preset keyword detection, input and login settings, and Skydive voice controls. [Compare this edition with v1.3](https://github.com/anaypandit/hey-skydive/compare/6ce9361a7e0e9c09c44514cf65fb577a4a2b64ec...main).

## Install

You need an **Apple silicon Mac with macOS 26 or later**, the ChatGPT desktop app, and [access to Skydive](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows). The helper recognizes English control labels.

1. In ChatGPT, open **Skydive** and finish its own setup. Check that you can start and stop voice, then leave voice off and ChatGPT open.
2. Open [Releases](https://github.com/anaypandit/hey-skydive/releases), download the **Mac ZIP**, and unzip it. Move **Hey Skydive.app** to Applications and open it. The source archives contain the project files.
3. Look for the outlined cursor in the menu bar. Click it for settings or right-click it for the menu of commands.

The downloadable build is ad hoc signed and has no Apple notarization. macOS may block it. You can also [review the code and build it locally](#build-from-source).

## First launch

<p align="center"><img src="docs/images/welcome.png" width="520" alt="First launch explains microphone use and offers Keep Paused or Enable Listening"></p>

Choose **Enable Listening** to continue. macOS may ask for two permissions.

| Permission | What the helper does |
| --- | --- |
| Microphone | Checks the selected input for the wake phrase on this Mac. |
| Accessibility or app control | Reads Skydive’s voice controls and presses an explicit start action. If macOS offers a choice, restrict control to Skydive. |

**Voice Setup opens automatically** once the permissions are ready, ChatGPT is open, Skydive voice is off and the mic is available. Choosing **Keep Paused** defers setup until you enable listening.

## Voice Setup

<p align="center"><img src="docs/images/setup.png" alt="Voice Setup introduction offering Start Setup or Skip for Now" width="29%"> <img src="docs/images/training.png" alt="Waiting for the third example of Hey Skydive" width="35%"> <img src="docs/images/verify.png" alt="A fourth pronunciation tests the three examples" width="35%"></p>

1. Choose **Start Setup**. Speak from your usual distance, using the mic you plan to keep.
2. Say the phrase **three times**, pausing for a second between examples. Follow the progress bar.
3. Say it **once more** to check the match. A successful check saves the three patterns locally. Skydive stays off during training.

Use the **blue mic** next to the power icon to return to setup. If you choose **Skip for Now**, the generic detector works immediately and the invitation stays dismissed.

<details>
<summary><strong>See a successful check, retrain or forget a profile</strong></summary>

<p align="center"><img src="docs/images/ready.png" alt="Confirmation that the phrase passed the test" width="39%"> <img src="docs/images/manage.png" alt="Saved Hey Nova profile with Set Up Again and Forget Voice controls" width="39%"></p>

Each macOS user has one profile. **Set Up Again** replaces it only after a successful test. **Forget Voice** deletes it. Switching to a different phrase leaves the profile on disk and uses the generic detector until you switch back or retrain.

</details>

## Everyday use

| What you want to do | How it works |
| --- | --- |
| Start a question | Wait for **Listening**. Say “Hey Skydive,” pause for voice to open, then ask your question. |
| Bring Skydive back | Leave ChatGPT running. If Skydive is hidden or closed, the helper tries to reopen it and find Start Voice. |
| Finish a conversation | Tell Skydive “stop listening” or select **Session → Stop Voice**. Wait for **Listening** before the next wake phrase. |
| Avoid waking during a call | Turn off the top switch. This pauses the helper. Stop any active Skydive session separately. |
| Start at sign-in | Turn on **Open at login**. The helper waits for ChatGPT before using the mic. |
| Quit the helper | Click the power icon at the top right. This leaves ChatGPT and Skydive running. |

<details>
<summary><strong>Compare Voice active and Paused</strong></summary>

<p align="center"><img src="docs/images/active.png" alt="Voice active while Skydive has the microphone" width="48%"> <img src="docs/images/paused.png" alt="Paused with the header listening switch off" width="48%"></p>

**Voice active** means Skydive has taken over. Repeating the wake phrase will not start a second session. **Paused** means the helper is switched off. It also stops capturing while the Mac is asleep or locked, or when ChatGPT closes.

</details>

### Choose your own phrase

Pick **Hey Skydive**, **Computer**, **Hey Sky**, **Jarvis** or **Skydive** in the Wake word menu. The helper listens for one selected phrase at a time.

For a custom phrase, choose **Add Custom Wake Word…**, enter something distinctive like **Hey Nova**, and select **Save and Use**. Use at least three English letters, with spaces allowed, up to 48 characters. Click the blue mic to teach it your pronunciation.

<details>
<summary><strong>Edit or remove a custom wake word</strong></summary>

<p align="center"><img src="docs/images/custom.png" alt="Custom wake word editor showing Hey Nova, Save and Use, Remove and Cancel" width="360"></p>

Choose **Edit Custom Wake Word…** to change or remove the saved phrase. Removing the selected custom phrase switches back to **Computer**. Use **Forget Voice** separately if you also want to delete the pronunciation profile.

</details>

### Microphones and sensitivity

- **Automatic** follows the Mac’s default input. To hear output in AirPods while using your laptop mic, select the built-in microphone explicitly.
- **Bluetooth or USB** inputs can be selected by name. A pinned mic stays selected if disconnected. Reconnect it or pick another input. For a closed laptop, use an external mic.
- **More sensitive** is the default. Try **Balanced** or **Fewer false triggers** if conversation or playback wakes the app. A longer phrase can help.
- With built-in speakers and the default built-in microphone, the helper requests macOS echo cancellation. Playback, recordings and other people can still trigger a wake.

<details>
<summary><strong>See an unavailable microphone and troubleshoot missed wakes</strong></summary>

<p align="center"><img src="docs/images/missing-mic.png" alt="Choose a mic status when a pinned microphone is unavailable" width="390"></p>

| Symptom | Try this |
| --- | --- |
| **Choose a mic** | Reconnect the selected device or choose **Automatic**. |
| Voice Setup has not appeared | Enable listening, open ChatGPT, stop Skydive voice and check both permissions. The blue mic opens setup manually. |
| The phrase works only sometimes | Retrain from your normal position. Leave a short pause after the phrase before asking your question. |
| The phrase registers but voice stays off | Start voice in Skydive manually once. Check its own microphone access and the helper’s Accessibility access. Check for an expired temporary grant. |
| The app asks again after an update | A locally signed rebuild can require fresh macOS approval. Check **System Settings → Privacy & Security**. |

</details>

## Privacy and limitations

Wake detection runs on the Mac without an API key. The helper does not save microphone recordings, send audio over the network or transcribe conversations. Voice Setup stores pronunciation features in `~/Library/Application Support/Hey Skydive/WakeProfile.plist`. They personalize a phrase and do not authenticate the speaker.

After activation, ChatGPT handles the voice session. [OpenAI explains Skydive’s permissions and usage limits](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows). Stopping voice does not necessarily stop an ongoing task. Recognition and activation can both fail, particularly after changes to the microphone, noise level or Skydive’s controls.

## Build from source

Install current Apple Command Line Tools with the macOS 27 SDK and Python 3. Quit any running copy of Hey Skydive before replacing it.

```sh
git clone https://github.com/anaypandit/hey-skydive.git
cd hey-skydive
./build.sh --install
```

[build.sh](build.sh) downloads pinned dependencies, verifies their SHA-256 hashes and installs the app in `~/Applications`. Run `./build.sh` alone to build in `.build` without installing.

The personalized detector compares rolling [openWakeWord](https://github.com/dscripka/openWakeWord) speech features with three examples. Untrained phrases use [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx). The helper checks Skydive’s voice state before and after requesting a start. It can retry once if the same app still offers **Start Voice** and its mic remains idle.

[Setup and removal](docs/guide.md) · [Tests and limitations](docs/testing.md) · [MIT license](LICENSE) · [Third-party notices](THIRD_PARTY.md)

Design and development of this edition by **Anay Pandit**. Original helper by **casperamy**. The bundled openWakeWord models are subject to [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/), including noncommercial use restrictions. This project is independent of OpenAI.
