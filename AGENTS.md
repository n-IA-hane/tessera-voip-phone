# voip_phone: a plugin for Tessera

This repository is one plugin for Tessera, the ESP32 touch screens for Home Assistant. Its rules, its docs and its
tools live in the plugins repository: clone it beside this one, then read its AGENTS.md before you change anything.

```sh
git clone https://github.com/MaxGramser/tessera-plugins ../tessera-plugins
```

- The rules and the order to read the docs in: `../tessera-plugins/AGENTS.md`.
- Check the plugin, after every change: `python3 ../tessera-plugins/tools/check.py .` (must print `voip_phone: ok`).
- See what it draws on every kind of screen, after every change to its C++, its manifest or `preview.yaml`:
  `python3 ../tessera-plugins/tools/preview.py . --strict` (`--setup` once first; `../tessera-plugins/docs/PREVIEW.md`).
  The first build of each screen takes minutes. Read the findings it prints, `.preview/summary.json` and the pictures in
  `.preview/`, fix what it says, and run it again until it ends without a warning.
- Then make its picture on the Plugins page: `python3 ../tessera-plugins/tools/store_image.py .` writes `store.png`
  (`../tessera-plugins/docs/PUBLISHING.md`, "The picture on the Plugins page"). Look at it, commit it, and it reaches
  the app with your next release.

## VoIP Stack Phone

- Work on `dev`. Keep the plugin ID `voip_phone` and the tile ID `contacts` stable across upgrades.
- Write documentation, release notes and screenshot captions in English only. Capture the screen with the English firmware and English tile labels. Keep Italian interface strings in `translations/it.json`.
- Edit the UI in `components/voip_phone`. Make SIP, directory and client changes in the source ESPHome VoIP Stack repository. Update the bundle with `tools/sync_firmware.sh <checkout> <commit>` and verify `components/VOIP_STACK_VERSION`. Users install the committed bundle directly through Tessera.
- Run `python3 -m unittest discover -s tests` with a C++17 compiler and PyYAML. Set `VOIP_STACK_SOURCE` to a local source checkout to verify the pinned bundle byte for byte. Check a fresh installation with Tessera's own compiler before testing calls separately on the screen. Its desktop preview skips microphone and speaker plugins.
