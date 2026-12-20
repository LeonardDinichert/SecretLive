# SecretLive · Alpha verification

**Release decision: keep local.** The tests validate scheduling and filter logic. A third-party streaming application has not yet loaded the plugin in this environment.

## Results on the development Mac

| Check | Result |
| --- | --- |
| Universal bundle against OBS 31.0.2 headers | Built arm64 and x86_64. Ad hoc signature verified on both architectures. |
| Native arm64 bundle in a stand-in host | Dynamic loading, filter registration, destruction and unload passed. With Accessibility denied, video and audio remained cut for 60 checks. |
| Core with AddressSanitizer and UndefinedBehaviorSanitizer | Passed initialization, loss of focus, manual lock, expiry, recovery, stereo audio at 44.1/48/96 kHz and 100,000 randomized video scheduling steps. |
| Three simulated OBS sessions | All three modes passed. FFmpeg decoded 900 frames and 864,000 mono samples in total. Protected signals were absent and unprotected signals were retained. |
| Linux detector | C++ syntax checked with GNOME AT-SPI constants and GLib headers on macOS. Linux linking and a working accessibility bus remain unverified. |
| Windows | Source and build script prepared. No Windows compiler or desktop test run. |
| Live OBS, positive OS focus, microphone, camera, driver and GPU timing | Pending on all systems. The Mac lacked OBS and the test process lacked Accessibility permission. |

The generated **Review.html** in the local build/test directory reads values embedded from the decoded recordings. Select a mode and move the time slider. The three lossless MKV files in the same folder contain gray test frames and synthetic tones. The unprotected test channel deliberately includes a bright frame or a louder tone. Keep playback volume low.

### Reproduce

On macOS or Linux, build the plugin first, then install FFmpeg and Python 3 and run `bash scripts/test.sh`. The script uses C++17 and enables sanitizers for the core and callback tests. Use `SANITIZE=0` only on systems without sanitizer support. The Windows workflow compiles the plugin and runs the portable core checks. The GitHub workflow has not been run remotely.

The test host uses actual registered filter callbacks with a simulated clock and stand-ins for graphics, OBS and the focus worker. The separate Mac loader test uses the compiled bundle and real permission state. None of these checks exercise OBS's live mixer, GPU rendering or scene composition.

| Test time | Stimulus and expected protected output |
| --- | --- |
| 0–0.95 s | Startup, then normal video and sound once ready |
| 2.00 s | Sensitive marker begins in the input. Previously buffered normal media can still play. |
| 2.12 s | Simulated password detection, 120 ms late. Black and silence begin. |
| 2.70 s | Focus returns to normal. Resume around 3.65 s with no replay of the marker. |
| 4.35–4.70 s | Detector outage. Last good signal expires at 4.49 s. Video cuts at the next 20 ms frame. |
| 5.65–6 s | Fresh normal media resumes. |

## Acceptance checklist before public release

Use an offline recording with dummy letters. Never demonstrate this test with a real account. Record the OS, OBS build, app, source model, sample rate, frame rate and observed outcome.

1. Use a clean test scene. Include a background clock, camera aimed at a dummy keyboard and an isolated microphone track. Ensure no other source sees the keyboard or captures the taps.
2. In each mode, repeat at 30 and 60 fps. Try the [local HTML fixture](../tests/fixture.html) in two browsers and a native password field. Test mouse focus, Tab, paste, quick refocus and the reveal button. Use a visible tap and audible click immediately on focus. Compare with a separate local reference recording. Check the first and last tap frame by frame.
3. Confirm unselected audio or video and the background continue. Existing mute settings must survive recovery. Test a second scene using the same source and an independent source. Check preview, program and every recording track.
4. Start with a password field already focused. Revoke accessibility access or disconnect the accessibility bus. Verify a closed output and safe recovery. Test an inaccessible app and record false positives and negatives. Keep a manual cut for unsupported controls.
5. Test the manual cut before an unsupported prompt. Return to automatic mode while a recognized password field is still active. Output must remain cut. Restart OBS and verify the filters are loaded again.
6. Run a 30-minute recording under realistic load. Measure added latency, A/V drift, dropped frames, CPU and GPU use, and clean shutdown. Check source resize, reconnect and scene collection changes.

Block release for any exposed marker on a protected channel, unintended changes to other sources, crash, unaudited native build or unsupported protection claim. Choose the distribution license and review third-party obligations before publishing.
