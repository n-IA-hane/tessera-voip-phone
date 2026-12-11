# VoIP phone

Turns a Tessera screen into a phone of [VoIP Stack](https://github.com/n-IA-hane/esphome-intercom), the PBX inside
Home Assistant: the contacts of the PBX with their live state, a call with one tap, and incoming calls in a popup.

The screen is a standard SIP phone. It uses the screen's own microphone and speaker, with its echo cancellation.

## Set up

1. Install the VoIP Stack integration in Home Assistant.
2. Add the plugin to a screen in Tessera. The screen builds once.
3. Home Assistant finds the screen and enrolls it as a phone account by itself: there is no username or password to
   fill in.
4. In Layout, place the **Phone contacts** tile from the library's Plugins group. Give it a few rows to show the list;
   a small tile shows the line and opens the contacts as a card.

## What it shows

- **Phone contacts**: the PBX directory, a page at a time, with a dot that tells who is available, ringing or in a
  call. A tap on a contact calls it.
- **A call**: who it is with, how long it has lasted, and Answer, Decline or Hang up.
- **Top bar**: the call that is going on.
- **Settings**: answer automatically, do not disturb.

## Limits

- Audio only: no video yet.
- It needs a screen with a microphone, a speaker and PSRAM.
- The SIP phone opens network connections of its own and registers actions with the native API, which a plugin of the
  Tessera index may not do. Add it with a link or from a folder.

The firmware components in `components/voip_stack`, `components/ldap_directory` and `components/phone_client` are
copied from https://github.com/n-IA-hane/esphome-voip-stack at the release named in `components/VOIP_STACK_VERSION`;
`tools/sync_firmware.sh` copies them again.
