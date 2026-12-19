# Changelog

## 2026.12.2

- Add a **Speed dial** tile to any page. Set its destination to a room's extension or SIP username and tap once to call. Thanks to [apaneiro for the idea](https://github.com/n-IA-hane/tessera-voip-phone/issues/1).
- Existing **Phone contacts** tiles keep their layout and behavior.

## 2026.12.1

- Choose **External SIP PBX** per screen to register an extension with the ESPHome **set_account** action. This option adds G.722 and keeps the external account separate from automatic VoIP Stack setup.
- Existing screens keep automatic setup by default.

## 2026.12.0

- Install the phone through Tessera using the existing ESPHome API and the bundled VoIP Stack components.
- Keep each contact tied to its account when the directory changes. Ignore taps on contacts that disappeared.
- Show the full directory even if it arrives after the contacts card opens. Adjust the scroll position when the list gets shorter.
- Use English as the default language with an Italian translation.

## 0.1.0
- First version with live contact status, one-tap calls, a call popup, a ringtone, a top bar indicator and automatic enrollment through Home Assistant.
