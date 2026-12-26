// From https://github.com/n-IA-hane/tessera-voip-phone
// If my work has helped you, please consider a donation.
// Your support helps me maintain this project and build new ones.
// https://github.com/sponsors/n-IA-hane

#pragma once

#include <string>
#include <string_view>

#include "esphome/core/component.h"
#include "esphome/components/font/font.h"
#include "esphome/components/ldap_directory/ldap_directory.h"
#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/components/smart_display/plugin_sound.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/components/voip_stack/voip_stack.h"

namespace esphome::voip_phone {

// Where the phone's own call stands, as the screen shows it.
enum class Phase : uint8_t { IDLE, INCOMING, OUTGOING, CONNECTING, TALKING };

// What the call popup draws now.
struct CallView {
  Phase phase{Phase::IDLE};
  std::string name;
  uint32_t seconds{0};  // how long the two have been talking
};

// One contact of the PBX directory as a row shows it.
struct ContactView {
  // Borrowed from the directory only while painting. Each key keeps its own copy.
  std::string_view stable_id, account;
  std::string name;
  uint32_t icon{0};                           // what kind of contact it is, from Tessera's icon set
  std::string state;                          // "" when the PBX tells nothing about it
  tessera::Tone tone{tessera::Tone::NORMAL};  // the colour of its icon and state: NORMAL is plain
  bool away{false};                           // not reachable now: the name goes soft
  bool choices{false};                        // has more destinations than the one a tap calls
};

// The plugin: it never speaks SIP itself. The voip_stack component of plugin.yaml owns the account, the signaling and
// the audio; this component reads its state from the screen's loop, draws it and passes the taps on.
class VoipPhone : public Component, public tessera::Plugin {
 public:
  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_phone(voip_stack::VoipStack *phone) { phone_ = phone; }
  void set_directory(ldap_directory::LdapDirectory *directory) { directory_ = directory; }
  void set_icons(font::Font *icons) { icons_ = icons; }
  void set_speaker(speaker::Speaker *speaker) { player_.set_speaker(speaker); }
  void set_ring_sound(const tessera::Sound &sound) { ring_ = sound; }

  // tessera::Plugin
  void on_interval(uint32_t now_ms) override;
  void before_update() override;
  bool settings(tessera::SettingsPage &page) override;

  // Positions in contact_count() order are only for drawing. A tap uses the identity drawn on the key.
  Phase phase() const { return phase_; }
  bool registered() const;
  std::string line_text() const;
  size_t contact_count() const;
  ContactView contact(size_t index) const;
  void dial(std::string_view stable_id, std::string_view account);
  void speed_dial(std::string_view destination);
#ifdef USE_LDAP_DIRECTORY_BROWSE
  // The PBX's whole phonebook and the numbers of one contact, read by the card. Null without a directory.
  ldap_directory::LdapDirectory *directory() const { return directory_; }
#endif
  CallView call_view() const;
  const lv_font_t *icon_font() const { return icons_->get_lv_font(); }
  void show_call();
  void answer();
  void end();

 private:
  Phase read_phase_() const;
  void changed_(Phase next, uint32_t now_ms);
  std::string peer_() const;
  const voip_stack::ContactEntry *entry_(size_t position) const;
  bool claim_audio_();
  void release_audio_();

  voip_stack::VoipStack *phone_{nullptr};
  ldap_directory::LdapDirectory *directory_{nullptr};
#ifdef USE_LDAP_DIRECTORY_BROWSE
  tessera::Text browse_scope_;  // the page the lists last drew
  bool browse_busy_{false};
#endif
  font::Font *icons_{nullptr};
  tessera::SoundPlayer player_;
  tessera::Sound ring_{};
  Phase phase_{Phase::IDLE};
  uint32_t talking_since_ms_{0};
  uint32_t last_ring_ms_{0};
  bool audio_held_{false};
  bool popup_dismissed_{false};
  mutable tessera::List<uint16_t> order_;  // list position to directory index, filled by contact_count()
};

}  // namespace esphome::voip_phone
