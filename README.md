<div align="center">

<img src="docs/images/app-icon.png" width="88" alt="Hey Skydive icon">

# Hey Skydive for Mac

Start ChatGPT’s Skydive voice with **“Hey Skydive”** or a phrase of your own.

<a href="https://github.com/anaypandit/hey-skydive/releases/latest/download/Hey-Skydive.dmg"><img src="docs/images/download-mac.png" width="226" height="50" alt="Download Hey Skydive for Mac (DMG)"></a>

<sub>Apple silicon · macOS 26 or later · Requires ChatGPT with Skydive</sub>

Mac blocked the app? [Find Open Anyway](#if-macos-blocks-the-app)

[Get started](#get-started) · [Choose a phrase](#choose-a-wake-phrase) · [Release notes](https://github.com/anaypandit/hey-skydive/releases/latest)

<img src="docs/images/menu-bar/listening.png" width="48%" alt="Skydive with Require Hey on. Say Hey Skydive."> <img src="docs/images/menu-bar/custom-phrase.png" width="48%" alt="Custom word Nova with Require Hey off and a Bluetooth headset selected">

</div>

When the panel shows **Listening**, say your wake phrase. Wait for voice to start, ask your question, then say **“stop listening.”** Say the phrase again whenever you’re ready.

Leave ChatGPT open. If you close the Skydive window, Hey Skydive will try to reopen it for you.

## Get started

1. [Download Hey Skydive](https://github.com/anaypandit/hey-skydive/releases/latest/download/Hey-Skydive.dmg) and double-click **Hey-Skydive.dmg**.
2. Drag **Hey Skydive** onto **Applications**. Or select the app, press ⌘C, double-click **Applications** and press ⌘V. Leave the installer window open.
3. Open **Hey Skydive** from **Applications**. If you see the welcome screen, eject the installer and [set up your voice](#voice-setup).

### If macOS blocks the app

Apple hasn’t notarized this release. If macOS says it can’t verify **Hey Skydive**, [continue only if you trust the download](https://support.apple.com/en-us/102445).

1. Click **Done** in the warning.
2. In the installer, double-click **Security** (the System Settings icon). If your Mac asks to open System Settings, click **Open**.
3. Next to **Hey Skydive**, click **Open Anyway** and confirm. Use Touch ID or your Mac password if asked.

<img src="docs/images/setup/open-anyway.png" width="540" alt="Example of the Security section. Open Anyway is on the right of the Hey Skydive warning.">

**Can’t find the button?** Open **System Settings → Privacy & Security** and scroll down to **Security**. If **Open Anyway** is missing, try opening Hey Skydive from Applications first.

When the welcome screen appears, you can eject the installer.

## Voice Setup

Click **Start Setup**. Hey Skydive checks both permissions before it starts listening. If you already granted one, it skips that step.

1. **Microphone** — Click **Allow** when macOS asks.
2. **Skydive access** — Follow the guide beside System Settings. If you see a switch beside **Hey Skydive**, turn it on. If your Mac offers per-app access, use these steps.
   - Click **+** and pick **Hey Skydive** under **Recently Requested**. Click **Choose Apps**. If Hey Skydive is already listed, click its info button.
   - Click **+** again. Drag **Skydive.app** from the guide to the middle of the **file list** in the picker. Click **Add** and confirm on your Mac.
   - For **Skydive** only, change **Ask First** to **Always**. Confirm and click **Done**.
3. **Voice Setup** — The guide closes and the speaking prompts start automatically. Say **“Hey Skydive”** three times, pausing for a second between tries. Say it once more to test it.

<p align="center"><img src="docs/images/setup/welcome.png" width="39%" alt="The three setup steps and blue Start Setup button"> <img src="docs/images/setup/accessibility-guide.png" width="40%" alt="Three steps for allowing Skydive control, with a Skydive.app tile and Copy Path button"></p>

**Prefer the keyboard?** Click **Copy Path** in the guide. In the file picker, press ⇧⌘G, paste with ⌘V or **Edit → Paste** and press Return. Check the selected app and click **Add**. [More help with access](docs/guide.md#allow-control-of-skydive)

<p align="center"><img src="docs/images/setup/permissions.png" width="43%" alt="The menu bar panel can reopen Settings at step two"> <img src="docs/images/setup/first-example.png" width="46%" alt="The first speaking prompt after both permissions are granted"></p>

<p align="center"><img src="docs/images/setup/voice-training.png" width="45%" alt="Listening for the third example"> <img src="docs/images/setup/verify-phrase.png" width="45%" alt="The fourth attempt checks your pronunciation"></p>

### Start Skydive hands-free

The panel opens after Voice Setup. On later launches, Hey Skydive starts quietly. Click its menu bar icon to open the panel. Click **Open ChatGPT** if it’s closed. New to [Skydive](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows)? Start and stop voice there once. Leave ChatGPT open with English controls. When the panel shows **Listening**, say **“Hey Skydive”**.

**No voice profile saved?** Click **Set Up My Voice** to retry, or **Use Built-In** to skip training. Opening the app again brings the panel back.

<details>
<summary>Can I skip setup or try again?</summary>

**Keep Paused** leaves the mic off. To start later, click the menu bar cursor, then the **blue microphone** beside the power button.

**Skip for Now** uses the built-in detector without saving a profile. You can always use the blue microphone to train later. Each Mac user can save one phrase profile. Training the same phrase with a Bluetooth headset adds a separate set of examples for that headset. **Set Up Again** saves changes only after a successful test. **Forget Voice** deletes it.

</details>

<details>
<summary>Updating an existing copy?</summary>

Quit Hey Skydive with the power button. Replace the copy in the folder you already use, either Applications or `~/Applications`. Open that copy again. Your settings and voice profile stay on your Mac. macOS may ask you to approve permissions again.

</details>

## Choose a wake phrase

Click the outlined cursor in the menu bar. Under **Wake word**, pick **Skydive**, **Computer**, **Sky** or **Jarvis**. The **Require “Hey”** switch directly below shows what to say.

| Wake word | Switch on | Switch off |
| --- | --- | --- |
| Skydive | “Hey Skydive” | “Skydive” |
| Computer | “Hey Computer” | “Computer” |
| Nova (custom) | “Hey Nova” | “Nova” |

To add your own, choose **Add Custom Wake Word…**, enter **Nova** or another distinctive word or short phrase, then click **Save and Use**. Use at least three English letters and up to 48 characters including spaces. Leave “Hey” to the switch.

<p align="center"><img src="docs/images/menu-bar/add-wake-word.png" width="44%" alt="Saving Nova as a custom wake word"> <img src="docs/images/menu-bar/manage-profile.png" width="37%" alt="Voice Setup for Hey Nova with Set Up Again and Forget Voice"></p>

Voice Setup trains the full phrase in the preview. Changing the word or switch keeps your saved profile. Switch back to that exact phrase to use it again, or click the blue mic to train the new phrase.

Use **Edit Custom Wake Word…** to change or remove a word. Removing the active custom word selects **Computer** and keeps the switch as you set it.

## Use the menu bar

Click the cursor to open the panel. Click again or outside it to close. Right-click for status and settings.

| Control | What it does |
| --- | --- |
| Top switch | Pause or resume wake detection. |
| Blue microphone | Teach your Mac how you say the selected phrase. |
| Power button | Quit Hey Skydive and leave ChatGPT running. |
| Open at login | Start Hey Skydive when you sign in. It waits for ChatGPT before using the mic. |

<p align="center"><img src="docs/images/menu-bar/voice-active.png" width="48%" alt="Voice active while Skydive uses the mic"> <img src="docs/images/menu-bar/paused.png" width="48%" alt="Paused with the top switch turned off"></p>

**Voice active** means Skydive has the mic. Say **“stop listening”** or choose **Session → Stop Voice** in Skydive to end voice. Hey Skydive then listens for your phrase again.

**Paused** means wake detection is off. To stop both, end voice in Skydive and turn off the top switch.

## Microphones and sensitivity

The **Microphone** menu lists connected microphones, including compatible headsets and iPhone microphones. It hides playback devices, virtual audio drivers and aggregate devices.

**Microphone → Automatic** follows the system input for wake detection and Voice Setup, with one exception. When the default is Bluetooth, it prefers the built-in Mac mic if available to preserve stereo playback. Select a headset by name to use its microphone. Skydive Voice keeps its own input.

| Goal | Setting |
| --- | --- |
| Keep Bluetooth playback clear with the Mac mic | **Microphone → Automatic** |
| Always use the Mac’s mic for wake detection | Select the built-in mic under **Microphone**. |
| Pause and resume with the AirPods stem | If using the headset mic, right-click the menu bar icon and enable **AirPods Play/Pause**. |
| Reduce missed wake phrases | Use **More sensitive** (the default). For “Hey Skydive” this checks the full phrase alongside your voice profile. |
| Reduce accidental starts | **Balanced** or **Fewer false triggers**. A longer phrase can help too. |

**AirPods Play/Pause** is optional. The stem works normally when Hey Skydive uses the Mac mic. When the AirPods mic handles wake detection, a stem press can still cause a macOS mic banner and tone. [How AirPods controls work](docs/guide.md#airpods-playpause).

<details>
<summary>What if the mic is unavailable or voice won’t start?</summary>

<p align="center"><img src="docs/images/menu-bar/missing-microphone.png" width="380" alt="Choose a mic appears when the selected microphone is disconnected"></p>

- **Choose a mic** — Reconnect the device or choose **Automatic**. With the lid closed or no built-in mic available, choose a wired or USB mic for quiet AirPods playback controls.
- **Open ChatGPT** — Launch the desktop app and wait for **Listening**.
- **Allow mic** or **Accessibility** — Click **Open Microphone** or **Open Settings** in the panel to go directly to the permission. Temporary permissions can expire, and an update may need fresh approval.
- **Voice stays off** — Try **Start Voice** in Skydive manually. If an automatic start stalls, Hey Skydive checks that voice is still off before trying once more.

</details>

## Privacy

Your Mac checks for the wake phrase locally. Hey Skydive doesn’t save recordings, transcribe conversations or upload audio. Voice Setup uses your mic even with ChatGPT closed and saves only pronunciation patterns on your Mac. After setup, wake detection runs only while ChatGPT is open and your Mac is awake and unlocked.

Someone nearby or a recording can still trigger the phrase. With the built-in mic and speakers, Hey Skydive requests echo cancellation when available. Once voice starts, [ChatGPT handles the conversation](https://help.openai.com/en/articles/20001745-using-skydive-on-mac-and-windows).

## Build from source

Install Apple Command Line Tools with the macOS 27 SDK and Python 3. Quit Hey Skydive before replacing an installed copy.

```sh
git clone https://github.com/anaypandit/hey-skydive.git
cd hey-skydive
./build.sh --install
```

The [build script](build.sh) verifies the downloads and installs the app in `~/Applications`. Run `./build.sh` to build without installing.

[Project layout](docs/guide.md#project-layout) · [Setup and removal](docs/guide.md) · [Tests and limitations](docs/testing.md) · [License](LICENSE) · [Third-party notices](THIRD_PARTY.md)

The bundled openWakeWord models have [noncommercial terms](https://creativecommons.org/licenses/by-nc-sa/4.0/). Hey Skydive is independent of OpenAI.
