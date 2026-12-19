// From https://github.com/n-IA-hane/tessera-voip-phone
// If my work has helped you, please consider a donation.
// Your support helps me maintain this project and build new ones.
// https://github.com/sponsors/n-IA-hane

#include "voip_phone.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string_view>

#include "esphome/core/hal.h"

namespace esphome::voip_phone {

using tessera::Font;
using tessera::Tone;
namespace ui = tessera::ui;

static constexpr uint32_t ICON_PHONE = 0xF03F2;    // phone
static constexpr uint32_t ICON_SCREEN = 0xF061A;   // chip: another ESP phone
static constexpr uint32_t ICON_BROWSER = 0xF0379;  // monitor: a phone in a browser
static constexpr uint32_t ICON_PERSON = 0xF0004;   // account: an outside contact
static constexpr uint32_t ICON_GROUP = 0xF0849;    // account-group
static constexpr uint32_t ICON_AUTOMATION = 0xF06A9;  // robot
static constexpr uint32_t ICON_SERVICE = 0xF0493;  // cog: a queue, paging, a conference
static constexpr uint32_t RING_EVERY_MS = 3000;
#ifdef USE_VOIP_HA_AUTO_REGISTER
static constexpr const char *ACCOUNT = "ha";
#else
static constexpr const char *ACCOUNT = "pbx";
#endif

static std::string text_of(std::string_view view) { return {view.data(), view.size()}; }

static void hide(lv_obj_t *part, bool hidden) {
  lv_obj_set_hidden(part, hidden);
}

// A place a finger may hit, in the pixels of the room it was made in.
struct Area {
  int x{0}, y{0}, w{0}, h{0};
  bool holds(const tessera::Point &at) const { return at.x >= x && at.x < x + w && at.y >= y && at.y < y + h; }
};

// A key: a rounded block that lights under a finger, with one line of words or an icon in its middle.
struct Key {
  lv_obj_t *block{nullptr};
  lv_obj_t *words{nullptr};
  Area area;

  void make(lv_obj_t *parent, Font font, theme::Role fill, theme::Role ink) {
    block = ui::block(parent, fill);
    ui::takes_taps(block);
    words = ui::label(block, font, ink);
    lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
  }
  void place(const Area &at) {
    area = at;
    lv_obj_set_pos(block, at.x, at.y);
    lv_obj_set_size(block, at.w, at.h);
    lv_obj_set_width(words, at.w);
    lv_obj_center(words);
  }
  bool hit(const tessera::Point &at) const { return !lv_obj_is_hidden(block) && area.holds(at); }
};

// The contacts as keys, one line each: a dot that tells the state, the name, and the state in words where the key is
// wide enough. Wide rooms take several columns. On a tile the list shows what fits and ends in a key that counts the
// rest and opens the card; on the card it scrolls under the finger, as Tessera's own long lists do.
class ContactList {
 public:
  static constexpr int MOST = 64;  // what the PBX directory sends at most

  ContactList(VoipPhone *plugin, bool scrolls) : plugin_(plugin), scrolls_(scrolls) {}

  void make(lv_obj_t *parent, int width, int height) {
    width_ = width;
    height_ = height;
    gap_ = ui::px(6);
    pad_ = ui::px(12);
    icon_w_ = ui::line_height(Font::ICON_SMALL);
    columns_ = std::clamp(width_ / std::max(1, ui::mm(46)), 1, 4);
    cell_w_ = (width_ - (columns_ - 1) * gap_) / columns_;
    // A wide key holds the state beside the name; a narrow one puts it under the name.
    beside_ = cell_w_ >= ui::mm(44);
    const int name_h = ui::line_height(Font::BODY_LARGE), state_h = ui::line_height(Font::BODY);
    row_h_ = beside_ ? std::max(ui::mm(8), name_h + ui::px(12)) : std::max(ui::mm(9), name_h + state_h + ui::px(10));
    const int fit_rows = std::max(0, (height_ + gap_) / (row_h_ + gap_));

    lv_obj_t *room = parent;
    if (scrolls_) {
      box_ = lv_obj_create(parent);
      lv_obj_remove_style_all(box_);
      lv_obj_set_pos(box_, 0, 0);
      lv_obj_set_size(box_, width_, height_);
      // The box itself takes no tap: a key's tap goes to the nearest part that does, which must be the card's room.
      lv_obj_set_clickable(box_, false);
      lv_obj_set_scrollable(box_, true);
      lv_obj_set_scroll_dir(box_, LV_DIR_VER);
      lv_obj_set_scrollbar_mode(box_, LV_SCROLLBAR_MODE_ACTIVE);
      room = box_;
    }
    const int count = static_cast<int>(plugin_->contact_count());
    const int cells = scrolls_ ? std::min(MOST, std::max(count + columns_, columns_ * fit_rows)) : columns_ * fit_rows;
    cells_.resize(std::max(0, cells));
    const int name_x = pad_ + icon_w_ + ui::px(8);
    const int state_w = beside_ ? ui::mm(22) : std::max(1, cell_w_ - name_x - pad_);
    const int name_w = std::max(1, cell_w_ - name_x - pad_ - (beside_ ? state_w + ui::px(8) : 0));
    const int name_y = beside_ ? (row_h_ - name_h) / 2 : (row_h_ - name_h - state_h) / 2;
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i) {
      Cell &cell = cells_[i];
      cell.area = {(i % columns_) * (cell_w_ + gap_), (i / columns_) * (row_h_ + gap_), cell_w_, row_h_};
      cell.key = ui::block(room, theme::RAISED);
      ui::takes_taps(cell.key);
      lv_obj_set_pos(cell.key, cell.area.x, cell.area.y);
      lv_obj_set_size(cell.key, cell.area.w, cell.area.h);
      cell.icon = ui::label(cell.key, Font::ICON_SMALL, theme::MUTED);
      lv_obj_set_width(cell.icon, icon_w_);
      lv_obj_set_style_text_align(cell.icon, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(cell.icon, pad_, (row_h_ - icon_w_) / 2);
      cell.name = ui::label(cell.key, Font::BODY_LARGE, theme::INK);
      lv_obj_set_width(cell.name, name_w);
      lv_obj_set_pos(cell.name, name_x, name_y);
      cell.state = ui::label(cell.key, Font::BODY, theme::MUTED);
      lv_obj_set_width(cell.state, state_w);
      if (beside_) {
        lv_obj_set_style_text_align(cell.state, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(cell.state, cell_w_ - pad_ - state_w, (row_h_ - state_h) / 2);
      } else {
        lv_obj_set_pos(cell.state, name_x, name_y + name_h);
      }
    }
    empty_ = ui::label(parent, Font::BODY_LARGE, theme::MUTED);
    lv_obj_set_width(empty_, width_);
    lv_obj_set_style_text_align(empty_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(empty_, 0, std::max(0, (height_ - ui::line_height(Font::BODY_LARGE)) / 2));
    show(count);
  }

  // Whether the room holds at least one key; a smaller tile shows the line alone and opens the card.
  bool fits() const { return !cells_.empty(); }

  // False only when a growing directory needs a new card. Tessera creates keys in open(), never in on_tick().
  bool show() { return show(static_cast<int>(plugin_->contact_count())); }
  bool show(int count) {
    const int room = static_cast<int>(cells_.size());
    if (scrolls_ && count > room && room < MOST) return false;
    // A tile that cannot show everyone gives its last key to the count of the rest.
    const bool counting = !scrolls_ && count > room && room > 0;
    const int contacts = counting ? room - 1 : std::min(count, room);
    for (int i = 0; i < room; ++i) {
      Cell &cell = cells_[i];
      const bool rest = counting && i == room - 1;
      const bool there = i < contacts || rest;
      hide(cell.key, !there);
      cell.rest = rest;
      if (i >= contacts) {
        cell.stable_id.clear();
        cell.account.clear();
      }
      if (!there) continue;
      hide(cell.icon, rest);
      if (rest) {
        ui::set_text(cell.name, "+" + std::to_string(count - contacts));
        ui::set_color(cell.name, theme::MUTED);
        ui::set_text(cell.state, "");
        continue;
      }
      const ContactView view = plugin_->contact(static_cast<size_t>(i));
      cell.stable_id.assign(view.stable_id);
      cell.account.assign(view.account);
      ui::set_text(cell.name, view.name);
      ui::set_color(cell.name, view.away ? theme::MUTED : theme::INK);
      ui::set_text(cell.state, view.state);
      ui::set_tone(cell.state, view.tone, theme::MUTED);
      ui::set_text(cell.icon, ui::icon(view.icon));
      ui::set_tone(cell.icon, view.tone, theme::MUTED);
    }
    if (box_ != nullptr && contacts < shown_) lv_obj_readjust_scroll(box_, LV_ANIM_OFF);
    shown_ = contacts;
    hide(empty_, count > 0 || room == 0);
    if (count == 0) ui::set_text(empty_, plugin_->text(plugin_->registered() ? "no_contacts" : "offline"));
    return true;
  }

  void theme() {
    ui::set_color(empty_, theme::MUTED);
    show();
  }

  // A tap in the room: a contact's key calls it. True when the tap asked for the whole list (the key of the rest).
  bool tap(tessera::Point at) {
    if (box_ != nullptr) at.y += lv_obj_get_scroll_y(box_);
    for (const Cell &cell : cells_) {
      if (lv_obj_is_hidden(cell.key) || !cell.area.holds(at)) continue;
      if (cell.rest) return true;
      plugin_->dial(cell.stable_id, cell.account);
      return false;
    }
    return false;
  }

 private:
  struct Cell {
    lv_obj_t *key{nullptr}, *icon{nullptr}, *name{nullptr}, *state{nullptr};
    Area area;
    tessera::Text stable_id, account;
    bool rest{false};
  };

  VoipPhone *plugin_;
  bool scrolls_;
  tessera::List<Cell> cells_;
  int shown_{0};
  lv_obj_t *box_{nullptr}, *empty_{nullptr};
  int width_{0}, height_{0}, gap_{0}, pad_{0}, icon_w_{0}, row_h_{0}, columns_{1}, cell_w_{0};
  bool beside_{false};
};

// The tile: the contacts when it has room for a key, else the phone and its line. During a call a tap shows the call.
class ContactsTile : public tessera::Tile {
 public:
  explicit ContactsTile(VoipPhone *plugin) : plugin_(plugin), list_(plugin, false) {}

  void create(const tessera::TileContext &c) override {
    tile_ = c.tile;
    title_ = c.name != nullptr ? c.name : "";
    list_.make(c.parent, c.width, c.height);
    if (list_.fits()) return;
    icon_ = ui::label(c.parent, Font::ICON, theme::ACCENT);
    lv_obj_set_width(icon_, c.width);
    lv_obj_set_style_text_align(icon_, LV_TEXT_ALIGN_CENTER, 0);
    ui::set_text(icon_, ui::icon(ICON_PHONE));
    line_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_width(line_, c.width);
    lv_obj_set_style_text_align(line_, LV_TEXT_ALIGN_CENTER, 0);
    const int icon_h = ui::line_height(Font::ICON), line_h = ui::line_height(Font::BODY);
    const int top = std::max(0, (c.height - icon_h - line_h) / 2);
    lv_obj_set_pos(icon_, 0, top);
    lv_obj_set_pos(line_, 0, top + icon_h);
    draw_();
  }
  void on_tick(uint32_t) override { draw_(); }
  void on_theme() override {
    list_.theme();
    if (icon_ != nullptr) ui::set_color(icon_, theme::ACCENT);
    if (line_ != nullptr) ui::set_color(line_, theme::MUTED);
  }
  void on_tap() override {
    if (plugin_->phase() != Phase::IDLE) {
      plugin_->show_call();
    } else if (!list_.fits() || list_.tap(tessera::tap_point())) {
      tessera::open_card(plugin_->plugin_id(), "contacts", "", tile_,
                         title_.empty() ? plugin_->text("contacts") : roomy::plain(title_));
    }
  }

 private:
  void draw_() {
    if (list_.fits()) {
      list_.show();
    } else if (line_ != nullptr) {
      ui::set_text(line_, plugin_->line_text());
    }
  }

  VoipPhone *plugin_;
  ContactList list_;
  lv_obj_t *icon_{nullptr}, *line_{nullptr};
  tessera::Text title_;
  int tile_{-1};
};

// The whole tile is one key. Only the destination is dialed, even if the tile is renamed or the directory changes.
class SpeedDialTile : public tessera::Tile {
 public:
  explicit SpeedDialTile(VoipPhone *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    const auto target = voip_stack::Phonebook::trim(c.options["destination"] | "");
    if (voip_stack::sip_valid_username(target)) destination_.assign(target);
    named_ = c.name != nullptr && *c.name != '\0' && target != c.name;

    // Stack the handset and text when possible. A short tile puts them side by side.
    const int gap = ui::px(4), small = ui::line_height(Font::ICON_SMALL), body = ui::line_height(Font::BODY);
    const Font font = c.height >= ui::line_height(Font::TITLE) ? Font::TITLE : Font::BODY;
    const int title_h = ui::line_height(font);
    const bool stacked = c.height >= small + gap + title_h;
    const bool detail = !destination_.empty() && c.height >= small + gap + title_h + body;
    const int text_h = title_h + (detail ? body : 0);
    const Font handset = c.height >= ui::line_height(Font::ICON) + gap + text_h ? Font::ICON : Font::ICON_SMALL;
    const int icon_h = ui::line_height(handset);
    const int top = std::max(0, (c.height - text_h - (stacked ? icon_h + gap : 0)) / 2);
    const bool beside = !stacked && c.height >= small && c.width >= 2 * small + gap;
    if (stacked || beside) {
      icon_ = ui::label(c.parent, handset, theme::ACCENT);
      lv_obj_set_width(icon_, stacked ? c.width : small);
      lv_obj_set_style_text_align(icon_, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(icon_, 0, stacked ? top : (c.height - small) / 2);
      ui::set_text(icon_, ui::icon(ICON_PHONE));
    }

    const int x = beside ? small + gap : 0;
    const int y = top + (stacked ? icon_h + gap : 0);
    title_ = ui::label(c.parent, font, theme::INK);
    lv_obj_set_width(title_, c.width - x);
    lv_obj_set_style_text_align(title_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(title_, x, y);
    ui::marquee(title_);
    // Tessera can supply its generic tile name. Keep the actual destination visible even on a single line.
    std::string title = named_ ? c.name : target;
    if (destination_.empty()) title = plugin_->text("set_destination");
    else if (named_ && !detail) title += " (" + target + ")";
    ui::set_text(title_, title);
    if (detail) {
      detail_ = ui::label(c.parent, Font::BODY, theme::MUTED);
      lv_obj_set_width(detail_, c.width);
      lv_obj_set_style_text_align(detail_, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(detail_, 0, y + title_h);
      ui::marquee(detail_);
    }
    draw_();
  }
  void on_tick(uint32_t) override { draw_(); }
  void on_theme() override { draw_(); }
  void on_tap() override {
    if (plugin_->phase() != Phase::IDLE) {
      plugin_->show_call();
    } else {
      plugin_->speed_dial(destination_);
    }
  }

 private:
  void draw_() {
    const bool busy = plugin_->phase() != Phase::IDLE;
    const bool ready = !destination_.empty() && plugin_->registered();
    if (icon_ != nullptr) ui::set_tone(icon_, busy ? Tone::BUSY : Tone::NORMAL, ready ? theme::ACCENT : theme::MUTED);
    ui::set_color(title_, ready ? theme::INK : theme::MUTED);
    if (detail_ != nullptr) {
      ui::set_color(detail_, theme::MUTED);
      if (busy) ui::set_text(detail_, plugin_->text("st_busy"));
      else if (!ready) ui::set_text(detail_, plugin_->text("offline"));
      else ui::set_text(detail_, named_ ? destination_.c_str() : plugin_->text("call"));
    }
  }

  VoipPhone *plugin_;
  tessera::Text destination_;
  lv_obj_t *icon_{nullptr}, *title_{nullptr}, *detail_{nullptr};
  bool named_{false};
};

// The card: every contact, with the room of a whole card and a list that scrolls.
class ContactsCard : public tessera::Card {
 public:
  explicit ContactsCard(VoipPhone *plugin) : plugin_(plugin), list_(plugin, true) {}
  void open(const tessera::CardContext &c) override {
    tile_ = c.tile;
    list_.make(c.parent, c.width, c.height);
  }
  void on_tick(uint32_t) override {
    if (!list_.show())
      tessera::open_card(plugin_->plugin_id(), "contacts", "", tile_, tile_ < 0 ? plugin_->text("contacts") : "");
  }
  void on_theme() override { list_.theme(); }
  void on_tap() override {
    if (plugin_->phase() != Phase::IDLE) {
      plugin_->show_call();
    } else {
      list_.tap(tessera::tap_point());
    }
  }

 private:
  VoipPhone *plugin_;
  ContactList list_;
  int tile_{-1};
};

// The call: who it is with, how it stands, and the keys that answer or end it.
class CallPopup : public tessera::Popup {
 public:
  CallPopup(VoipPhone *plugin, std::function<void()> dismissed) : plugin_(plugin), dismissed_(std::move(dismissed)) {}

  void open(const tessera::PopupContext &c) override {
    const int disc = c.key > 0 ? c.key : ui::px(ui::large() ? 60 : 40);
    ripple_ = ui::block(c.parent, theme::ACCENT);
    lv_obj_set_size(ripple_, disc, disc);
    lv_obj_set_style_radius(ripple_, LV_RADIUS_CIRCLE, 0);
    disc_ = ui::block(c.parent, theme::ACCENT);
    lv_obj_set_size(disc_, disc, disc);
    lv_obj_set_style_radius(disc_, LV_RADIUS_CIRCLE, 0);
    lv_obj_t *icon = ui::label(disc_, Font::ICON_SMALL, theme::ON_ACCENT);
    lv_obj_set_width(icon, disc);
    lv_obj_set_style_text_align(icon, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(icon);
    ui::set_text(icon, ui::icon(ICON_PHONE));
    icon_ = icon;

    const int name_x = disc + ui::px(12);
    name_ = ui::label(c.parent, Font::TITLE, theme::INK);
    lv_obj_set_width(name_, std::max(1, c.width - name_x - c.corner));
    lv_obj_set_pos(name_, name_x, std::max(0, (disc - ui::line_height(Font::TITLE)) / 2));
    ui::marquee(name_);

    const int state_y = disc + ui::px(10);
    state_ = ui::label(c.parent, Font::BODY_LARGE, theme::INK_SOFT);
    lv_obj_set_width(state_, c.width);
    lv_obj_set_pos(state_, 0, state_y);

    const int keys_y = state_y + ui::line_height(Font::BODY_LARGE) + ui::px(14);
    const int key_h = std::max(ui::mm(10), ui::line_height(Font::BODY_LARGE) + ui::px(16));
    const int gap = ui::px(10);
    const int half = (c.width - gap) / 2;
    whole_ = {0, keys_y, c.width, key_h};
    left_ = {0, keys_y, half, key_h};
    right_ = {half + gap, keys_y, c.width - half - gap, key_h};
    answer_.make(c.parent, Font::BODY_LARGE, theme::ACCENT, theme::ON_ACCENT);
    answer_.place(left_);
    ui::set_fill(answer_.block, Tone::GOOD, theme::ACCENT);
    end_.make(c.parent, Font::BODY_LARGE, theme::ACCENT, theme::ON_ACCENT);
    end_.place(right_);
    ui::set_fill(end_.block, Tone::ALERT, theme::ACCENT);
    show(true);
  }

  void on_interval(uint32_t) override { show(false); }
  void on_theme() override {
    ui::set_color(name_, theme::INK);
    ui::set_color(state_, theme::INK_SOFT);
    ui::set_color(icon_, theme::ON_ACCENT);
    ui::set_color(answer_.words, theme::ON_ACCENT);
    ui::set_color(end_.words, theme::ON_ACCENT);
    show(true);
  }
  void on_tap() override {
    const tessera::Point at = tessera::tap_point();
    if (answer_.hit(at)) {
      plugin_->answer();
    } else if (end_.hit(at)) {
      plugin_->end();
    }
  }
  void on_dismiss() override {
    if (dismissed_) dismissed_();
  }

 private:
  void show(bool force) {
    const CallView view = plugin_->call_view();
    ui::set_text(name_, view.name);
    if (view.phase == Phase::TALKING) {
      char buffer[16];
      snprintf(buffer, sizeof(buffer), "%02u:%02u", static_cast<unsigned>(view.seconds / 60),
               static_cast<unsigned>(view.seconds % 60));
      ui::set_text(state_, buffer);
    } else {
      const char *key = view.phase == Phase::INCOMING ? "incoming" : view.phase == Phase::OUTGOING ? "calling" : "connecting";
      ui::set_text(state_, plugin_->text(key));
    }
    if (!force && view.phase == phase_) return;
    phase_ = view.phase;
    const bool incoming = phase_ == Phase::INCOMING;
    const bool waiting = incoming || phase_ == Phase::OUTGOING;
    hide(answer_.block, !incoming);
    ui::set_text(answer_.words, plugin_->text("answer"));
    end_.place(incoming ? right_ : whole_);
    ui::set_text(end_.words, plugin_->text(incoming ? "decline" : "hang_up"));
    const Tone tone = phase_ == Phase::TALKING ? Tone::GOOD : Tone::ACCENT;
    ui::set_fill(disc_, tone, theme::ACCENT);
    ui::set_fill(ripple_, tone, theme::ACCENT);
    hide(ripple_, !waiting);
    if (waiting) {
      ui::animate(ripple_, tessera::Motion::RIPPLE, 1600);
    } else {
      ui::still(ripple_);
    }
  }

  VoipPhone *plugin_;
  std::function<void()> dismissed_;
  lv_obj_t *ripple_{nullptr}, *disc_{nullptr}, *icon_{nullptr}, *name_{nullptr}, *state_{nullptr};
  Key answer_, end_;
  Area whole_, left_, right_;
  Phase phase_{Phase::IDLE};
};

void VoipPhone::setup() {
  add_tile("contacts", [this]() { return new ContactsTile(this); });
  add_tile("speed_dial", [this]() { return new SpeedDialTile(this); });
  add_card("contacts", [this]() { return new ContactsCard(this); });
  add_bar_item("line", [this]() {
    tessera::BarItem item;
    item.shown = phase_ != Phase::IDLE;
    item.icon = ICON_PHONE;
    item.text = peer_();
    item.tone = phase_ == Phase::TALKING ? Tone::GOOD : Tone::BUSY;
    return item;
  });
#ifdef USE_ESPHOME_VOIP_BLF
  // A contact's state changed: draw the lists again now instead of at the next second.
  phone_->add_on_blf_state_callback([](const voip_stack::BlfStateInfo &) { tessera::refresh(); });
#endif
}

void VoipPhone::loop() { player_.loop(); }

Phase VoipPhone::read_phase_() const {
  if (phone_ == nullptr) return Phase::IDLE;
  if (phone_->is_ringing()) return Phase::INCOMING;
  if (phone_->is_calling()) return Phase::OUTGOING;
  if (phone_->is_in_call()) return Phase::TALKING;
  if (phone_->is_active()) return Phase::CONNECTING;
  return Phase::IDLE;
}

void VoipPhone::on_interval(uint32_t now_ms) {
  const Phase next = read_phase_();
  if (next != phase_) changed_(next, now_ms);
  if (phase_ == Phase::INCOMING && audio_held_ && !phone_->is_auto_answer() && now_ms - last_ring_ms_ >= RING_EVERY_MS) {
    last_ring_ms_ = now_ms;
    player_.play(ring_);
  }
}

void VoipPhone::changed_(Phase next, uint32_t now_ms) {
  const Phase before = phase_;
  phase_ = next;
  if (next == Phase::IDLE) {
    player_.stop();
    release_audio_();
    popup_dismissed_ = false;
    tessera::close_popup(this);
    tessera::refresh();
    return;
  }
  if (before == Phase::IDLE) {
    popup_dismissed_ = false;
    last_ring_ms_ = now_ms - RING_EVERY_MS;
    // A doorbell or a call between screens holds the speaker and the microphone: this call cannot have them.
    if (!claim_audio_()) {
      if (next == Phase::INCOMING) {
        phone_->decline_call("busy");
      } else {
        phone_->call_toggle();
      }
      tessera::refresh();
      return;
    }
  }
  if (next != Phase::INCOMING) player_.stop();
  if (next == Phase::TALKING) talking_since_ms_ = now_ms;
  if (!popup_dismissed_) show_call();
  tessera::refresh();
}

bool VoipPhone::claim_audio_() {
  using tessera::audio::Role;
  using tessera::audio::Side;
  if (audio_held_) return true;
  audio_held_ = tessera::audio::claim(Side::BOTH, Role::CALL, 1, [this]() {
    // Something more urgent took the audio: the call ends here.
    audio_held_ = false;
    player_.stop();
    if (phone_->is_ringing()) {
      phone_->decline_call("busy");
    } else if (phone_->is_active()) {
      phone_->call_toggle();
    }
  });
  return audio_held_;
}

void VoipPhone::release_audio_() {
  if (!audio_held_) return;
  audio_held_ = false;
  tessera::audio::release(tessera::audio::Side::BOTH, tessera::audio::Role::CALL, 1);
}

void VoipPhone::before_update() {
  player_.stop();
  if (phone_ != nullptr && phone_->is_ringing()) {
    phone_->decline_call("busy");
  } else if (phone_ != nullptr && phone_->is_active()) {
    phone_->call_toggle();
  }
}

bool VoipPhone::settings(tessera::SettingsPage &page) {
  page.info(text("line"), [this]() { return line_text(); });
  page.toggle(text("auto_answer"), [this]() { return phone_->is_auto_answer(); },
              [this](bool on) { phone_->set_auto_answer(on); });
  page.toggle(text("dnd"), [this]() { return phone_->is_do_not_disturb(); },
              [this](bool on) { phone_->set_do_not_disturb(on); });
  return true;
}

bool VoipPhone::registered() const { return phone_ != nullptr && phone_->is_registered(ACCOUNT); }

std::string VoipPhone::line_text() const {
  if (phase_ != Phase::IDLE) return peer_();
  return text(registered() ? "ready" : "offline");
}

std::string VoipPhone::peer_() const {
  if (phone_ == nullptr) return "";
  std::string name = phase_ == Phase::INCOMING ? phone_->get_caller() : phone_->get_active_peer_name();
  if (name.empty()) name = phone_->get_active_peer_name();
  if (name.empty()) name = phone_->get_current_destination();
  return name;
}

// Where a kind of contact stands in the list: the PBX's own phones, then what rings several or runs something (ring
// groups, queues, paging, automations), then the outside contacts.
static int group_of(voip_stack::ContactKind kind) {
  using voip_stack::ContactKind;
  switch (kind) {
    case ContactKind::ESP:
    case ContactKind::SIP_ACCOUNT:
    case ContactKind::BROWSER:
      return 0;
    case ContactKind::GROUP:
    case ContactKind::SERVICE:
    case ContactKind::AUTOMATION:
      return 1;
    default:
      return 2;
  }
}

// The contacts in the order the lists show them; the directory's own order is kept inside each group.
size_t VoipPhone::contact_count() const {
  order_.clear();
  if (phone_ == nullptr) return 0;
  const size_t count = phone_->get_contact_count();
  order_.reserve(count);
  for (int group = 0; group < 3; ++group) {
    for (size_t i = 0; i < count; ++i) {
      const voip_stack::ContactEntry *entry = phone_->get_contact(i);
      if (entry != nullptr && group_of(entry->kind) == group) order_.push_back(static_cast<uint16_t>(i));
    }
  }
  return order_.size();
}

const voip_stack::ContactEntry *VoipPhone::entry_(size_t position) const {
  if (phone_ == nullptr || position >= order_.size()) return nullptr;
  return phone_->get_contact(order_[position]);
}

ContactView VoipPhone::contact(size_t index) const {
  ContactView view;
  const voip_stack::ContactEntry *entry = entry_(index);
  if (entry == nullptr) return view;
  view.stable_id = entry->stable_id();
  view.account = phone_->get_contact_account_view(*entry);
  view.name = text_of({entry->name.data(), entry->name.size()});
  using voip_stack::ContactKind;
  switch (entry->kind) {
    case ContactKind::ESP: view.icon = ICON_SCREEN; break;
    case ContactKind::BROWSER: view.icon = ICON_BROWSER; break;
    case ContactKind::CONTACT: view.icon = ICON_PERSON; break;
    case ContactKind::GROUP: view.icon = ICON_GROUP; break;
    case ContactKind::AUTOMATION: view.icon = ICON_AUTOMATION; break;
    case ContactKind::SERVICE: view.icon = ICON_SERVICE; break;
    default: view.icon = ICON_PHONE; break;
  }
#ifdef USE_ESPHOME_VOIP_BLF
  using voip_stack::BlfState;
  const voip_stack::BlfStatus status = phone_->get_contact_blf(view.stable_id, view.account);
  const bool quiet = !status.available || status.state == BlfState::IDLE || status.state == BlfState::UNKNOWN;
  if (status.presence == voip_stack::PresenceState::CLOSED && quiet) {
    view.state = text("st_away");
    view.away = true;
    return view;
  }
  if (!status.available) return view;
  switch (status.state) {
    case BlfState::IDLE:
      view.state = text("st_idle");
      view.tone = Tone::GOOD;
      break;
    case BlfState::RINGING:
      view.state = text("st_ringing");
      view.tone = Tone::BUSY;
      break;
    case BlfState::CALLING:
      view.state = text("st_calling");
      view.tone = Tone::BUSY;
      break;
    case BlfState::ACTIVE:
      view.state = text("st_busy");
      view.tone = Tone::ALERT;
      break;
    case BlfState::HELD:
      view.state = text("st_hold");
      view.tone = Tone::BUSY;
      break;
    default:
      break;
  }
#endif
  return view;
}

void VoipPhone::dial(std::string_view stable_id, std::string_view account) {
  if (phone_ == nullptr || phase_ != Phase::IDLE || stable_id.empty() || account.empty()) return;
  // call_contact also accepts a SIP route. A different contact may have inherited that route since the last paint.
  const size_t count = phone_->get_contact_count();
  for (size_t i = 0; i < count; ++i) {
    const auto *entry = phone_->get_contact(i);
    if (entry != nullptr && entry->stable_id() == stable_id && phone_->get_contact_account_view(*entry) == account) {
      phone_->call_contact(text_of(stable_id), account);
      return;
    }
  }
}

void VoipPhone::speed_dial(std::string_view destination) {
  // The SIP state can change between Tessera's interval ticks. Never switch lines or fall back to a selected contact.
  if (destination.empty() || phase_ != Phase::IDLE || !registered() || phone_->is_active()) return;
  phone_->start_call_on_line(text_of(destination), ACCOUNT, false, false);
}

CallView VoipPhone::call_view() const {
  CallView view;
  view.phase = phase_;
  view.name = peer_();
  if (phase_ == Phase::TALKING) view.seconds = (millis() - talking_since_ms_) / 1000;
  return view;
}

void VoipPhone::show_call() {
  if (phase_ == Phase::IDLE || tessera::popup_shown(this)) return;
  popup_dismissed_ = false;
  tessera::show_popup(this, [this]() { return new CallPopup(this, [this]() { popup_dismissed_ = true; }); });
}

void VoipPhone::answer() {
  if (phone_ != nullptr && phone_->is_ringing()) phone_->answer_call();
}

void VoipPhone::end() {
  if (phone_ == nullptr) return;
  if (phone_->is_ringing()) {
    phone_->decline_call();
  } else if (phone_->is_active()) {
    phone_->call_toggle();
  }
}

}  // namespace esphome::voip_phone
