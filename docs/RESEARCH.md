# Research notes · 20 December 2026

The scenario is a viewer observing a physical keyboard or hearing key taps. This work makes no claim about the performance of a particular model. All tests use dummy media.

## Related work

| Project | Documented trigger and response | Difference for the proposed use |
| --- | --- | --- |
| [StreamShield](https://github.com/mahdy-gribkov/stream-shield) | Detects sensitive input fields and masks their region in screen capture. | The published overview focuses on the captured screen. Hands and audio can come from separate sources. |
| [Censr](https://blackbeaconstudios.net/censr/) | Advertises local detection and redaction of visible secrets in the OBS picture. | A hidden password can still be entered on a visible keyboard. |
| [StreamSafe](https://getstreamsafe.com/obs/) | Switches scenes or hides a browser source on a browser warning or block page. | A normal login page may never trigger a warning. |
| [Kloot Cover](https://www.kloot.gg/features/cover) | Provides a manual privacy overlay for OBS. | Requires an operator action and targets the picture. |

Searches of public GitHub repositories, OBS forums and product pages combined password focus, keyboard, webcam, stream privacy, automatic mute and OBS. I found no documented product in that search offering the same combination of password focus, source-specific video and audio cuts and three desktop platforms. This is a limited prior-art search. The table reports published descriptions. Competitors were not installed or benchmarked.

## Implementation references

- [Apple secure text field subrole](https://developer.apple.com/documentation/applicationservices/kaxsecuretextfieldsubrole) and [AXUIElement](https://developer.apple.com/documentation/applicationservices/axuielement_h)
- [Microsoft UI Automation IsPassword](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-get_currentispassword)
- [GNOME Accessible interface](https://gnome.pages.gitlab.gnome.org/at-spi2-core/devel-docs/doc-org.a11y.atspi.Accessible.html) and [Registry protocol](https://github.com/GNOME/at-spi2-core/blob/main/xml/Registry.xml)
- [OBS source API](https://docs.obsproject.com/reference-sources), [31.0.2 graphics delay reference](https://github.com/obsproject/obs-studio/blob/31.0.2/plugins/obs-filters/gpu-delay.c), [plugin locations](https://obsproject.com/kb/plugins-guide) and [OBS 33 changes](https://obsproject.com/kb/legacy-plugin-developer-info)

Native source filters let OBS keep its scene, transitions and existing mute settings. They also allow delayed media to be discarded inside the source pipeline. A desktop-wide virtual device would require every consuming application to select the protected device.
