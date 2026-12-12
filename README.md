# VoIP Stack Phone

Make and receive audio calls on a Tessera screen. Tap a contact to call, see who is available and answer incoming calls from any page.

![Four sizes of the Phone contacts tile on a Tessera screen](docs/screenshots/dashboard.png)

On this Waveshare ESP32-P4 10.1-inch screen, the same **Phone contacts** tile appears in four sizes. Each tile shows as many contacts as fit. The screen shows live call states for 15 demo contacts.

## Before you start

- Choose [VoIP Stack](https://github.com/n-IA-hane/esphome-intercom) in Home Assistant (the default) or an existing SIP PBX such as Asterisk or FreeSWITCH. For an external PBX, enable G.722 on the extension. You do not need the VoIP Stack integration.
- Set up a Tessera screen with a microphone, speaker and PSRAM. Check that the screen is online in the ESPHome integration in the same Home Assistant instance.
- The screen needs local network access to the PBX for calls (SIP and RTP) and contacts (LDAP). Tessera needs internet access to download the plugin and build dependencies.

## Set up

1. In Tessera, open **Plugins > Add with a link** and select **Release**.
2. Paste the following URL into **GitHub link** and select **Read the plugin**.

   ```text
   https://github.com/n-IA-hane/tessera-voip-phone
   ```

3. Choose your screen. For your own PBX, turn on **External SIP PBX**. Leave it off for automatic setup with VoIP Stack. Confirm the installation and wait for the screen to reconnect.
4. With VoIP Stack, check the screen's account under **Settings > Devices & services > VoIP Stack**. With an external PBX, follow the steps below.
5. In the screen's **Layout** editor add **Plugins > Phone contacts** and save. Give the tile a few rows to show more contacts.

The phone and ringtone are included in the plugin. Tessera handles the build without custom YAML or a separate firmware checkout. **Calls can arrive before you add the tile.** Adding or moving the tile only changes the layout. To remove the phone, uninstall the plugin from the screen and let Tessera update its firmware.

## External SIP PBX

In Home Assistant, open **Developer tools > Actions** and select the screen’s ESPHome **set_account** action. Use the actual action name for your screen. Keep the account ID `pbx` and replace the example server, extension and password:

```yaml
action: esphome.kitchen_set_account
data:
  account_id: pbx
  registrar: "pbx.example.org"
  port: 5060
  domain: ""
  username: "201"
  auth_username: ""
  password: "replace-with-the-extension-password"
  proxy: ""
  proxy_port: 5060
  transport: udp
  expires: 3600
  persist: true
```

Use your PBX's SIP domain and authentication ID if different. Transport can be `udp` or `tcp`. The screen stores the account locally. Keep credentials out of shared YAML and screenshots. When the line shows **Ready**, call the extension from another phone.

To call out, run the screen’s **add_contact** action with `entry: "202"` and tap **202**. Manual contacts last until restart. To restore them, run the action when the screen reconnects. For a directory, use **configure_ldap_directory** and **configure_ldap_credentials** with separate LDAP credentials and full SIP addresses in `labeledURI`. Live status depends on the PBX's dialog subscriptions.

To switch back, turn off **External SIP PBX** and rebuild. The two modes keep separate saved accounts. Before changing or deleting credentials, end any call, run **unregister_account** with `account_id: pbx` and wait for the line to go offline. Then run **set_account** again to change them or **reset_account** with `account_id: pbx` to forget them.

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
