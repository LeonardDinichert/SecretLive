# SecretLive

<img src="assets/secretlive-logo.svg" alt="SecretLive shield and camera logo" width="92">

**[Download the free Mac alpha](https://github.com/LeonardDinichert/SecretLive/releases/tag/v0.1.0-alpha.1)** · macOS 13+ · Intel and Apple silicon · [Windows and Linux source builds](#build-and-install)

Your game can stay live while your hand cam goes dark. SecretLive is a free, local OBS Studio plugin. Add a filter to a camera, a microphone, or both. When the desktop reports a focused password field, the selected picture turns black and the selected audio goes silent. The rest of the scene keeps playing.

**Public alpha.** This third-party plugin was developed largely with AI coding assistance and is not affiliated with the OBS Project.  An initial local test with OBS on macOS worked. Windows and Linux desktop testing and first-keystroke timing checks are still pending. [Review the test evidence](docs/TESTS.md) and rehearse offline with dummy input before using this plugin.

## Set up a private test

1. Close OBS and install the plugin for your platform using the instructions below. Start OBS with a disposable scene collection. Keep streaming off.
2. Add a webcam above a background source. Right-click the webcam, open Filters, and add **SecretLive - Video** under Effect Filters. Use SDR sources for this alpha.
3. Open the microphone's Filters and add **SecretLive - Audio**. For a camera with embedded audio, add both filters to that source or route its microphone separately and filter that input. A second copy of a mic, a different camera, desktop loopback or an unfiltered screen capture can still leak information.
4. Use the cut and automatic mode buttons in either filter to test all protected sources together. Click **Check current status** to refresh the snapshot. Check the OBS preview and mixer. If OBS lists the filter hotkeys under Settings → Hotkeys, assign separate shortcuts for cut and return to automatic mode.
5. Open `fixture.html` from the unzipped folder or your local `tests` directory. Record a local rehearsal with dummy letters. Follow the [acceptance checklist](docs/TESTS.md) for each app you plan to use. Check the recorded file before going live.

| Desired effect | Filter to enable |
| --- | --- |
| Hide the webcam while leaving sound alone | Video on that camera |
| Silence typing while keeping the picture | Audio on every mic that can hear the keyboard |
| Both | Both of the above |

The OBS eye switch bypasses a filter and exposes its source. Remove all SecretLive filters to stop the focus monitor. A manual cut is shared across active filters and resets when OBS exits. Return to automatic mode only when the scene is safe. The detector still takes precedence over a manual release.

## Build and install

### macOS 13+ · Intel and Apple silicon

Unzip `SecretLive-macOS.zip` and read `INSTALL.txt`. The included `fixture.html` is an offline test page. macOS may block this unnotarized build. To rebuild, use Xcode Command Line Tools and run `bash scripts/build-macos.sh`. The script uses the local OBS header cache or fetches headers from OBS Studio tag 31.0.2. Set `OBS_HEADERS` to an existing libobs include directory for an offline build.

Copy the bundle into `~/Library/Application Support/obs-studio/plugins/` while OBS is closed. Create the folder if absent. The local build is ad hoc signed. It has no Developer ID or notarization. Under System Settings → Privacy & Security → Accessibility, permit OBS Studio to inspect focused controls. This grants broad access to OBS and all code running inside it. Only use trusted plugins. Relaunch OBS. If access is denied or revoked, expect a cut.

### Windows 10/11 · x64

Use Visual Studio 2022 x64 Developer PowerShell with Desktop development with C++, Windows SDK and Git. Run `./scripts/build-windows.ps1`. For a custom OBS installation pass `-ObsDll` with the full path to the installed x64 obs.dll. The script builds an import library from that DLL and uses OBS 31.0.2 headers unless `OBS_HEADERS` is set.

For OBS 33, copy the generated `build/secretlive` folder into `C:\ProgramData\obs-studio\plugins\`. For OBS 31–32, place the DLL at `C:\ProgramData\obs-studio\plugins\secretlive\bin\64bit\secretlive.dll` and create a sibling data directory at `secretlive\data`. Use a normal desktop session. Elevated apps and the secure desktop may be inaccessible.

### Linux · native OBS

Use a native OBS installation, its matching libobs development package and a working AT-SPI desktop session. On Ubuntu install `g++ pkg-config libobs-dev libglib2.0-dev libatspi2.0-dev`. Run `bash scripts/build-linux.sh` and copy `build/secretlive` into `~/.config/obs-studio/plugins/`. The shared object goes under `secretlive/bin/64bit/`. This build does not target Flatpak or Snap. Focus an ordinary accessible field after launch so the first AT-SPI focus event can be verified.

On every platform check Help → Log Files in OBS if the filters are missing. If the plugin does not load, OBS may pass the raw sources through. To uninstall, stop streaming, remove the filters, quit OBS and remove only the SecretLive plugin folder or bundle.

## How it works

- One background worker polls macOS Accessibility and Secure Input, Windows UI Automation, or the focused AT-SPI object on Linux. The worker waits 25 ms between samples. The APIs themselves add latency. It requests focus and control metadata only. There is no keyboard hook, OCR, model, cloud service or telemetry.
- A fresh ordinary focus signal permits output for up to 150 ms. Unknown focus, a password indication or a manual cut invalidates queued media. A watchdog in each media callback checks freshness. Missing permission can keep the sources cut indefinitely.
- Both filters introduce a nominal 200 ms delay. The video filter keeps a bounded GPU texture pool, up to 192 MiB of pixel data per filter. At high resolutions it can drop frames. Audio uses a fixed, in-memory sample buffer. The buffers are logically invalidated on a cut. They are not secure-erasure mechanisms.
- Automatic recovery requires 750 ms of stable ordinary focus followed by fresh buffered media, about 950 ms total. A single protected channel can be out of sync with an unprotected one. Test your mix and adjust the rest of the production if needed.
- The plugin does not take over the physical devices. Other applications, independent captures, recordings made before the filters, unfiltered copies and additional sources remain outside its scope.

## Where protection can fail

Custom-rendered or mislabeled fields, games, terminal prompts, remote desktops, password reveal controls and very brief focus changes may never report a password. A wrong ordinary signal differs from an unavailable signal. Only the latter automatically causes a cut. Some desktop environments keep reporting the previous focus. Manual lock is the fallback for these cases. A detector that reports late can miss the first movement or sound. Actions before the buffer window, stored frames upstream and audio already sent cannot be withdrawn. Camera and microphone hardware continue capturing while the filter is active.

For real credentials, keep hands and keyboard out of frame, use autofill or passkeys where available, and use a verified manual cut before starting. Treat the automatic feature as a backup.

[Research notes](docs/RESEARCH.md) · [Test evidence and release criteria](docs/TESTS.md)

## License

SecretLive is licensed under the GNU General Public License, version 2 or (at your option) any later version. See [LICENSE](LICENSE). SPDX-License-Identifier: GPL-2.0-or-later.
