# VoIP Stack Phone

Turn a Tessera screen into a phone. Call a room with [one tap](#call-a-room-with-one-tap), see who is available in the directory and answer incoming calls from any page.

![Incoming audio call from Reception with Answer and Decline buttons, over the contact tiles](docs/screenshots/incoming-call.png)

When someone calls, a popup appears over the current page with the caller's name. Tap **Answer** or **Decline**. You can also [answer automatically](#answer-automatically) on the receiving screen.

![Four sizes of the Phone contacts tile on a Tessera screen](docs/screenshots/dashboard.png)

The **Phone contacts** tile in four sizes on a Waveshare ESP32-P4 10.1-inch screen. A larger tile shows more contacts.

## Choose your setup

The phone needs a PBX, the telephone server that connects the calls. Pick one of these three setups:

| Setup | Use it when | What you do |
| --- | --- | --- |
| **A. VoIP Stack** (default) | You use [VoIP Stack](https://github.com/n-IA-hane/esphome-intercom) in Home Assistant. | Install the plugin. Nothing else. |
| **B. VoIP Stack and a second PBX** | You use VoIP Stack and also want an extension on another PBX, such as Asterisk or FreeSWITCH. | Install the plugin, then [add the second line](#b-add-a-second-pbx-next-to-voip-stack). |
| **C. Another PBX only** | You do not use VoIP Stack. | Install the plugin with **External SIP PBX** turned on, then [send the account to the screen](#c-use-another-pbx-without-voip-stack). |

If you are not sure, use setup A.

## Before you start

- The screen needs a microphone, a speaker and PSRAM.
  Tessera offers the phone only for screens that have all three. The Guition 4-inch (ESP32-S3-4848S040) has no
  microphone. The Guition speaker plugin adds sound, so the phone still does not appear for that screen.
- The screen must be online in the ESPHome integration of Home Assistant. All three setups need this, including setup C.
- The screen must reach the PBX on your local network.
- Tessera needs internet access to download the plugin and build the firmware.

## Set up

1. In Tessera, open **Plugins > Add with a link** and select **Release**.
2. Paste this address into **GitHub link** and select **Read the plugin**:

   ```text
   https://github.com/n-IA-hane/tessera-voip-phone
   ```

3. Choose your screen.
   - For setup A or B, leave **External SIP PBX** off.
   - For setup C, turn **External SIP PBX** on.
4. Confirm. Tessera builds the firmware and updates the screen. Wait until the screen is back online.
5. In **Layout**, add **Plugins > Phone contacts** for the directory or [**Plugins > Speed dial**](#call-a-room-with-one-tap) for one phone. You can use both on the same page. Save the layout.

The plugin includes the phone and the ringtone. You do not write any YAML for setup A.

**Calls can arrive before you add a tile.** To remove the phone, remove the plugin from the screen and let Tessera update the firmware.

## Call a room with one tap

Say the living room phone has extension `202`. Put its call button next to the lights on the Living Room page.

1. In **Layout**, open the page and add **Plugins > Speed dial**.
2. Set **Name** to `Living Room`. Under **Options**, enter `202` in **Destination**. You can also use the phone's SIP username. Keep any leading zeros.
3. Save the layout. Tap **Living Room** on the screen to call immediately, even with an empty directory.

Add a tile for each room you want to call. Each tile dials its own **Destination**. If the extension changes, update that field. Changing **Name** only changes the label.

Speed dial uses VoIP Stack in setups A and B and your own PBX in setup C. A missing destination or an unregistered line prevents a call. During a call, tap the tile to bring back the call controls.

## A. VoIP Stack

There is nothing to configure. Home Assistant finds the screen and creates its phone account by itself.

To check it, open **Settings > Devices & services > VoIP Stack** in Home Assistant. The screen appears there as a phone account. On the screen, the phone line shows **Ready**.

## B. Add a second PBX next to VoIP Stack

The screen keeps its VoIP Stack account and gets a second extension on another PBX. Leave **External SIP PBX** off for this setup.

You need three things from the other PBX: its address, the extension number and the extension password.

1. In Tessera, open the screen's **⋯** menu and choose **Override YAML**.
2. Add this block and replace the three example values with your own:

   ```yaml
   voip_stack:
     registration:
       accounts:
         - account_id: external
           registrar: pbx.example.org
           username: "201"
           password: "the-extension-password"
           transport: udp
   ```

   | Line | Meaning |
   | --- | --- |
   | `account_id` | The name of this line on the screen. Keep `external`. |
   | `registrar` | The address of the other PBX: a host name or an IP address. |
   | `username` | The extension number. |
   | `password` | The password of that extension. |
   | `transport` | `udp` or `tcp`, whichever your PBX uses. Most use `udp`. |

   If the file already holds other settings, keep them. If it already has a `voip_stack:` section, put `registration:` inside that section instead of adding a second one.

3. Choose **Save & check**. When Tessera reports the file as valid, build and install the firmware.

After the update the screen registers both lines at every start.

What to expect with two lines:

- **Calls to your second extension ring on the screen** like any other call.
- **The contact list still comes from VoIP Stack only.** Tapping a contact calls it through VoIP Stack.
- **To call a number on the second PBX**, use Home Assistant. Open **Developer tools > Actions**, type `start_call_on_line` and choose the action of your screen. Set `dest` to the number to call, for example `"202"`, `line` to `external`, and both video options to `false`.
- **The second PBX must accept L16 audio**, the uncompressed format this setup uses. If the PBX rejects calls because no audio format matches, enable L16 on the extension. If your PBX cannot do that, use setup C, which uses G.722.

To keep the password out of this file, add `pbx_password: "the-extension-password"` to the ESPHome `secrets.yaml` and write `password: !secret pbx_password` in the block above.

To remove the second line, delete the block from the Override YAML, then build and install again. The VoIP Stack account stays.

## C. Use another PBX without VoIP Stack

The screen registers to your own PBX only. You do not need the VoIP Stack integration, but the screen must still be in the ESPHome integration of Home Assistant, because that is how you send it the account.

### 1. Turn the option on

Turn **External SIP PBX** on when you install the plugin. If the plugin is already installed, open the screen's **Plugins** tab in Tessera, open **VoIP Stack Phone**, turn **External SIP PBX** on under **When building** and choose **Save and build**.

### 2. Prepare the extension on your PBX

Create an extension for the screen and enable the **G.722** audio format on it. This setup uses G.722 only.

### 3. Send the account to the screen

1. In Home Assistant, open **Developer tools > Actions**.
2. Type `set_account` in the action field and choose the action of your screen. Its name starts with `esphome.` followed by the name of the screen, for example `esphome.kitchen_set_account`.
3. Switch to YAML mode, paste this text and replace the three example values with your own:

   ```yaml
   action: esphome.kitchen_set_account
   data:
     account_id: pbx
     registrar: "pbx.example.org"
     username: "201"
     password: "the-extension-password"
     port: 5060
     transport: udp
     domain: ""
     auth_username: ""
     proxy: ""
     proxy_port: 5060
     expires: 3600
     persist: true
   ```

4. Choose **Perform action**.

The screen saves the account and registers again by itself after every restart. You only do this once.

You always change these lines:

| Line | Meaning |
| --- | --- |
| `action` | The action of your own screen, as chosen in step 2. |
| `registrar` | The address of your PBX: a host name or an IP address. |
| `username` | The extension number. |
| `password` | The password of that extension. |

You can leave the other lines as they are. Home Assistant needs all of them to be present, so do not delete any.

| Line | Change it when |
| --- | --- |
| `account_id` | Never. Keep `pbx`. |
| `port` | Your PBX listens on a port other than 5060. |
| `transport` | Your PBX uses `tcp` instead of `udp`. |
| `domain` | Your PBX uses a SIP domain different from its address. Empty means "same as `registrar`". |
| `auth_username` | Your PBX uses a login name different from the extension number. Empty means "same as `username`". |
| `proxy`, `proxy_port` | Your PBX is reached through an outbound proxy. Empty means no proxy. |
| `expires` | You want the screen to renew its registration more or less often. The value is in seconds. |
| `persist` | Never. `true` makes the screen remember the account. |

### 4. Check that it works

The phone line on the screen shows **Ready**. Call the extension from another phone: the screen rings.

If the line stays on **Not registered**, check the address, the extension number and the password, and that the extension exists on the PBX.

### 5. Add contacts

Without VoIP Stack the contact list starts empty. You have two ways to fill it:

- **A few numbers by hand.** Run the screen's `add_contact` action with `entry: "202"`. The number appears in the list and a tap calls it. These contacts are lost when the screen restarts, so use a Home Assistant automation to add them again when the screen comes back online.
- **A directory from your PBX.** If your PBX offers an LDAP directory, run the screen's `configure_ldap_directory` and `configure_ldap_credentials` actions. Use a separate directory login, not the extension password. Each directory entry needs a full SIP address in its `labeledURI` field.

The coloured status next to each contact only appears if your PBX supports status subscriptions (BLF).

### Change or remove the account

End any call first.

- **To change the account:** run `unregister_account` with `account_id: pbx`, wait until the line shows **Not registered**, then run `set_account` again with the new values.
- **To delete the account:** run `unregister_account` with `account_id: pbx`, wait until the line shows **Not registered**, then run `reset_account` with `account_id: pbx`.
- **To go back to VoIP Stack:** turn **External SIP PBX** off under **When building** and choose **Save and build**. The two setups keep their accounts separately, so the VoIP Stack account comes back by itself.

## Use the phone

- Tap a **Speed dial** tile to call its destination.
- In **Phone contacts**, tap a name to call. Tap **+N** to open the full list and scroll through it. A tile too small to show names opens the same list.
- **During a call:** a popup shows who you are talking to, the call controls and the elapsed time. The top bar shows the call on every page.

What the messages mean:

| Message | Meaning | What to check |
| --- | --- | --- |
| **Ready** | The phone is registered and can call. | Nothing. |
| **Not registered** | The phone has no connection to the PBX. | That the screen is online in ESPHome, then its account. |
| **No contacts yet** | The phone is registered but its contact list is empty. | Setup A: that other phones exist in VoIP Stack. Setup C: [add contacts](#5-add-contacts). |
| **Set destination** | The Speed dial tile needs a valid destination. | In **Layout**, enter an extension or SIP username in **Destination**. |

## Answer automatically

To call the living room and start talking without anyone tapping **Answer**, change the setting on the **living room screen**. This can open the room microphone for any caller who can reach a registered line on that screen. Enable it only where everyone in the room expects this.

1. On the Tessera overview, hold the top bar for about a second and a half to open **Settings**.
2. Select **Plugins > VoIP Stack Phone**. On version 2026.12.1, look for `voip_phone`.
3. Check that **Phone line** shows **Ready** and **Do not disturb** is off. Turn on **Answer automatically**.
4. Call the room's extension from another phone. To return to manual answering, turn the same switch off.

The switch applies to incoming calls through the screen's registered PBX accounts. It leaves direct IP calls unchanged. With the standard plugin configuration, automatic answering is off after each reboot.

## Open the full directory

A small tile shows only the first contacts and a **+N** button with the number of contacts left. Tap it to see them all. The back arrow returns to the dashboard.

![All 15 contacts with live status, including ringing, on hold and in a call](docs/screenshots/contacts.png)

## Find a number in the phonebook

The tile and its list show the contacts chosen for this screen, in the order set in Home Assistant. With setup A or B the full list also starts with **Phonebook**:

1. Tap **+N** on **Phone contacts**, then **Phonebook**. When every contact fits on the tile and a key is free, that key is **Phonebook** itself. If neither shows, make the tile one row taller.
2. Turn the pages with **Next page** and **Previous page**.
3. Tap a name to call. A contact with several numbers uses its preferred one. If it has none, the screen asks which number to call.

An arrow at the end of a row means the contact has more numbers. Tap the arrow to see them all and pick one. A star marks the number a tap on the name uses. The back arrow goes back one step at a time, and the phonebook closes by itself after 45 seconds.

**Phonebook** and the arrows appear when your VoIP Stack integration provides them. They are not available with **External SIP PBX**.

## Limits

- Calls are audio only.
- The contact list holds up to 64 contacts. The phonebook has no such limit. The phone follows the live status of up to 16 of them.
- The plugin uses the microphone and speaker of the board. Echo cancellation depends on the screen.

## Tested screens

The **Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1 (chip v1.3)** placed and received calls with setup A. It also cancelled a ringing call and dialed again. A second tap on **Speed dial** during a call kept the same call open. Audio packets flowed both ways.

The test triggered the tile's tap handler through a diagnostic control with the speaker muted. Finger taps, sound quality and Speed dial with setups B and C remain untested.

The **Guition JC4880P443** and **CrowPanel 10.1-inch** passed firmware generation checks only. Other screens remain untested.

## Languages

The plugin page follows the language of the Tessera editor. The phone on the screen follows the language of the firmware. English and Italian are available, with English as the fallback.

## Versions

The bundled [ESPHome VoIP Stack](https://github.com/n-IA-hane/esphome-voip-stack) revision is recorded in [VOIP_STACK_VERSION](components/VOIP_STACK_VERSION).
