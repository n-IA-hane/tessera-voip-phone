# VoIP Stack Phone

Make and receive audio calls on a Tessera screen. Tap a contact to call, see who is available and answer incoming calls from any page.

![Four sizes of the Phone contacts tile on a Tessera screen](docs/screenshots/dashboard.png)

On this Waveshare ESP32-P4 10.1-inch screen, the same **Phone contacts** tile appears in four sizes. Each tile shows as many contacts as fit. The screen shows live call states for 15 demo contacts.

## Before you start

- Install [VoIP Stack](https://github.com/n-IA-hane/esphome-intercom) in Home Assistant.
- Set up a Tessera screen with a microphone, speaker and PSRAM. Check that the screen is online in the ESPHome integration in the same Home Assistant instance.
- The screen needs local network access to the PBX for calls (SIP and RTP) and contacts (LDAP). Tessera needs internet access to download the plugin and build dependencies.

## Set up

1. In Tessera, open **Plugins > Add with a link** and select **Release**.
2. Paste the following URL into **GitHub link** and select **Read the plugin**.

   ```text
   https://github.com/n-IA-hane/tessera-voip-phone
   ```

3. Choose your screen and confirm the installation. Tessera downloads the latest stable release, builds the firmware and installs it. Wait for the screen to reconnect.
4. In Home Assistant open **Settings > Devices & services > VoIP Stack**. Look for the screen's SIP account and check that it is connected. Home Assistant supplies the phone credentials through the screen's existing ESPHome API.
5. In the screen's **Layout** editor add **Plugins > Phone contacts** and save. Give the tile a few rows to show more contacts.

The phone and ringtone are included in the plugin. Tessera handles the build without custom YAML or a separate firmware checkout. **Calls can arrive before you add the tile.** Adding or moving the tile only changes the layout. To remove the phone, uninstall the plugin from the screen and let Tessera update its firmware.

## Use the phone

- Tap a name to call. Tap **+N** for the full, scrollable list. A small tile with only the line status opens the same list.
- The call popup shows the caller, call controls and elapsed time. The top bar shows the current call.
- The phone settings show the line status and let you change **Answer automatically** and **Do not disturb**.
- **Not registered** means the phone has no active PBX registration. Check the screen's ESPHome connection and its SIP account first. **No contacts yet** means the phone is registered but its directory is empty.

## Answer a call

When Reception calls, the popup shows who is calling over the current page. Tap **Answer** or **Decline**.

![Incoming audio call from Reception with Answer and Decline controls](docs/screenshots/incoming-call.png)

## Open the full directory

Tap **+12** on the 2×2 tile to see the other twelve contacts alongside the three already visible. The back arrow returns to the dashboard.

![All 15 contacts with live status, including ringing, on hold and in a call](docs/screenshots/contacts.png)

## Compatibility

The plugin uses the board's own audio devices. The directory holds up to 64 entries and the phone requests live status for up to 16 contacts. Echo cancellation depends on the screen. Calls are audio only.

Incoming audio calls were tried on the Waveshare ESP32-P4 10.1-inch screen. The Guition JC4880P443 and CrowPanel 10.1-inch profiles were checked through ESPHome source generation only. Other boards with the required hardware have not been tested.

Tessera uses the editor language for the plugin page and the firmware language for the screen. English is the fallback. Italian is also available.

The bundled [ESPHome VoIP Stack](https://github.com/n-IA-hane/esphome-voip-stack) revision is recorded in [VOIP_STACK_VERSION](components/VOIP_STACK_VERSION).
