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

// Each one also has its line in plugin.yaml's font, which draws the lists.
static constexpr uint32_t ICON_PHONE = 0xF03F2;    // phone
static constexpr uint32_t ICON_DESK = 0xF01C3;     // deskphone: a SIP account
static constexpr uint32_t ICON_SCREEN = 0xF061A;   // chip: another ESP phone
static constexpr uint32_t ICON_BROWSER = 0xF0379;  // monitor: a phone in a browser
static constexpr uint32_t ICON_PERSON = 0xF0004;   // account: an outside contact
static constexpr uint32_t ICON_GROUP = 0xF0849;    // account-group
static constexpr uint32_t ICON_AUTOMATION = 0xF06A9;  // robot
static constexpr uint32_t ICON_SERVICE = 0xF0493;  // cog: a queue, paging, a conference
static constexpr uint32_t ICON_PLAYER = 0xF04C3;   // speaker: a media player
#ifdef USE_LDAP_DIRECTORY_BROWSE
static constexpr uint32_t ICON_BOOK = 0xF05D2;      // card-account-details
static constexpr uint32_t ICON_RETRY = 0xF0450;     // refresh
static constexpr uint32_t ICON_PREVIOUS = 0xF004D;  // arrow-left
static constexpr uint32_t ICON_NEXT = 0xF0054;      // arrow-right
static constexpr uint32_t ICON_BACK = 0xF0141;      // chevron-left
static constexpr uint32_t ICON_MORE = 0xF0142;      // chevron-right
static constexpr uint32_t ICON_STAR = 0xF04CE;
static constexpr uint32_t ICON_WORK = 0xF00D6;      // briefcase
static constexpr uint32_t ICON_HOME = 0xF02DC;
static constexpr uint32_t ICON_CELL = 0xF011C;  // cellphone
static constexpr uint32_t ICON_FAX = 0xF0212;
#endif
static constexpr uint32_t RING_EVERY_MS = 3000;
#ifdef USE_VOIP_HA_AUTO_REGISTER
static constexpr const char *ACCOUNT = "ha";
#else
static constexpr const char *ACCOUNT = "pbx";
#endif

static std::string text_of(std::string_view view) { return {view.data(), view.size()}; }

static uint32_t icon_of(voip_stack::ContactKind kind) {
  using voip_stack::ContactKind;
  switch (kind) {
    case ContactKind::ESP: return ICON_SCREEN;
    case ContactKind::SIP_ACCOUNT: return ICON_DESK;
    case ContactKind::BROWSER: return ICON_BROWSER;
    case ContactKind::CONTACT: return ICON_PERSON;
    case ContactKind::GROUP: return ICON_GROUP;
    case ContactKind::AUTOMATION: return ICON_AUTOMATION;
    case ContactKind::SERVICE: return ICON_SERVICE;
    case ContactKind::MEDIA_PLAYER: return ICON_PLAYER;
    default: return ICON_PHONE;
  }
}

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

// What a key of the list does.
enum class Act : uint8_t { NONE, CALL, REST, BOOK, RETRY, PREVIOUS, NEXT, ENTRY, BACK, NUMBER };

// One key's content. A phonebook row keeps the page it was drawn from in `account`.
struct Row : ContactView {
  Act act{Act::CALL};
  uint8_t option{0};    // which of the contact's numbers
  bool preferred{false};  // the number a tap on the contact calls: a star at the end of its key
};

// The contacts as keys, one line each: a dot that tells the state, the name, and the state in words where the key is
// wide enough. Wide rooms take several columns. On a tile the list shows what fits and ends in a key that counts the
// rest and opens the card; on the card it scrolls under the finger, as Tessera's own long lists do. The card also
// leads to the PBX's whole phonebook, page by page, and to every number of a contact.
class ContactList {
 public:
  static constexpr int MOST = 64;       // what the PBX directory sends at most
  static constexpr int PAGE_KEYS = 34;  // a page of the phonebook (32) and its two keys to turn it

  ContactList(VoipPhone *plugin, bool scrolls) : plugin_(plugin), scrolls_(scrolls) {}

  void make(lv_obj_t *parent, int width, int height) {
    width_ = width;
    height_ = height;
    gap_ = ui::px(6);
    pad_ = ui::px(12);
    icon_w_ = ui::line_height(Font::ICON_SMALL);
    columns_ = std::clamp(width_ / std::max(1, ui::mm(46)), 1, 4);
    cell_w_ = (width_ - (columns_ - 1) * gap_) / columns_;
    int least = 0;
#ifdef USE_LDAP_DIRECTORY_BROWSE
    // Keys are only made here, so a card that can show the phonebook makes room for a page now.
    if (scrolls_ && plugin_->directory() != nullptr) {
      least = PAGE_KEYS;
      most_ = MOST + 1;  // the key of the phonebook
      more_w_ = std::max(ui::mm(9), icon_w_);
    }
#endif
    // A wide key holds the state beside the name; a narrow one puts it under the name.
    beside_ = cell_w_ >= ui::mm(more_w_ > 0 ? 54 : 44);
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
    const int count = count_();
    const int cells =
        scrolls_ ? std::min(most_, std::max({count + columns_, columns_ * fit_rows, least})) : columns_ * fit_rows;
    cells_.resize(std::max(0, cells));
    const int name_x = pad_ + icon_w_ + ui::px(8);
    const int name_y = beside_ ? (row_h_ - name_h) / 2 : (row_h_ - name_h - state_h) / 2;
    for (int i = 0; i < static_cast<int>(cells_.size()); ++i) {
      Cell &cell = cells_[i];
      cell.area = {(i % columns_) * (cell_w_ + gap_), (i / columns_) * (row_h_ + gap_), cell_w_, row_h_};
      cell.key = ui::block(room, theme::RAISED);
      ui::takes_taps(cell.key);
      lv_obj_set_pos(cell.key, cell.area.x, cell.area.y);
      lv_obj_set_size(cell.key, cell.area.w, cell.area.h);
      cell.icon = ui::label(cell.key, Font::ICON_SMALL, theme::MUTED);
      lv_obj_set_style_text_font(cell.icon, plugin_->icon_font(), 0);
      lv_obj_set_width(cell.icon, icon_w_);
      lv_obj_set_style_text_align(cell.icon, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(cell.icon, pad_, (row_h_ - icon_w_) / 2);
      cell.name = ui::label(cell.key, Font::BODY_LARGE, theme::INK);
      lv_obj_set_pos(cell.name, name_x, name_y);
      cell.state = ui::label(cell.key, Font::BODY, theme::MUTED);
      if (beside_) {
        lv_obj_set_style_text_align(cell.state, LV_TEXT_ALIGN_RIGHT, 0);
      } else {
        lv_obj_set_pos(cell.state, name_x, name_y + name_h);
      }
#ifdef USE_LDAP_DIRECTORY_BROWSE
      if (more_w_ > 0) {
        cell.more = ui::label(cell.key, Font::ICON_SMALL, theme::MUTED);
        lv_obj_set_style_text_font(cell.more, plugin_->icon_font(), 0);
        lv_obj_set_width(cell.more, more_w_);
        lv_obj_set_style_text_align(cell.more, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(cell.more, cell_w_ - more_w_, (row_h_ - icon_w_) / 2);
        hide(cell.more, true);
      }
#endif
      lay_(cell, 0);
    }
    empty_ = ui::label(parent, Font::BODY_LARGE, theme::MUTED);
    lv_obj_set_width(empty_, width_);
    lv_obj_set_style_text_align(empty_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(empty_, 0, std::max(0, (height_ - ui::line_height(Font::BODY_LARGE)) / 2));
    show();
  }

  // Whether the room holds at least one key; a smaller tile shows the line alone and opens the card.
  bool fits() const { return !cells_.empty(); }

  // False only when a growing directory needs a new card. Tessera creates keys in open(), never in on_tick().
  bool show() { return show(count_()); }
  bool show(int count) {
    const int room = static_cast<int>(cells_.size());
    if (scrolls_ && count > room && room < most_) return false;
    // A tile that cannot show everyone gives its last key to the count of the rest.
    const bool counting = !scrolls_ && count > room && room > 0;
    const int rows = counting ? room - 1 : std::min(count, room);
    for (int i = 0; i < room; ++i) {
      Cell &cell = cells_[i];
      const bool rest = counting && i == room - 1;
      const bool there = i < rows || rest;
      hide(cell.key, !there);
      if (i >= rows) {
        cell.stable_id.clear();
        cell.account.clear();
        cell.act = rest ? Act::REST : Act::NONE;
      }
      if (!there) continue;
      hide(cell.icon, rest);
      if (rest) {
        ui::set_text(cell.name, "+" + std::to_string(count - rows));
        ui::set_color(cell.name, theme::MUTED);
        ui::set_text(cell.state, "");
        continue;
      }
      const Row row = row_(i);
      cell.act = row.act;
      cell.option = row.option;
      cell.stable_id.assign(row.stable_id);
      cell.account.assign(row.account);
#ifdef USE_LDAP_DIRECTORY_BROWSE
      const uint32_t mark = row.choices ? ICON_MORE : row.preferred ? ICON_STAR : 0;
      if (cell.mark != mark) lay_(cell, mark);
      cell.choices = row.choices;
#endif
      ui::set_text(cell.name, row.name);
      ui::set_color(cell.name, row.away ? theme::MUTED : theme::INK);
      ui::set_text(cell.state, row.state);
      ui::set_tone(cell.state, row.tone, theme::MUTED);
      ui::set_text(cell.icon, ui::icon(row.icon));
      ui::set_tone(cell.icon, row.tone, theme::MUTED);
      if (cell.more != nullptr) ui::set_color(cell.more, theme::MUTED);
    }
    if (box_ != nullptr && turned_) {
      lv_obj_scroll_to_y(box_, 0, LV_ANIM_OFF);
      turned_ = false;
    } else if (box_ != nullptr && rows < shown_) {
      lv_obj_readjust_scroll(box_, LV_ANIM_OFF);
    }
    shown_ = rows;
    hide(empty_, count > 0 || room == 0);
    if (count == 0) ui::set_text(empty_, plugin_->text(nothing_()));
    return true;
  }

  void theme() {
    ui::set_color(empty_, theme::MUTED);
    show();
  }

  // A tap in the room: a contact's key calls it. True when the tap asked for the card: the key of the rest, or the
  // phonebook's on a tile.
  bool tap(tessera::Point at) {
    if (box_ != nullptr) at.y += lv_obj_get_scroll_y(box_);
    for (const Cell &cell : cells_) {
      if (lv_obj_is_hidden(cell.key) || !cell.area.holds(at)) continue;
      if (cell.act == Act::REST) return true;
#ifdef USE_LDAP_DIRECTORY_BROWSE
      if (cell.act == Act::BOOK && !scrolls_) {
        book_asked_ = true;
        return true;
      }
#endif
      const bool more = cell.choices && at.x >= cell.area.x + cell.area.w - more_w_;
      if (cell.act == Act::CALL && !more) {
        plugin_->dial(cell.stable_id, cell.account);
        return false;
      }
#ifdef USE_LDAP_DIRECTORY_BROWSE
      browse_(cell, more);
      show();
#endif
      return false;
    }
    return false;
  }

#ifdef USE_LDAP_DIRECTORY_BROWSE
  // One step back: from a contact's numbers to its page, from the phonebook to the contacts. False when at the start.
  bool back() {
    auto *book = plugin_->directory();
    if (!scrolls_ || book == nullptr || !book->browsing()) return false;
    if (!picked_.empty() && !book->quick_choices_open()) {
      picked_.clear();
    } else {
      book->browse_close();
    }
    show();
    return true;
  }
  // The card is on the glass: go on to the phonebook if its key opened it.
  void opened() {
    if (book_asked_) plugin_->directory()->browse_open();
    book_asked_ = false;
  }
  void close() {
    if (scrolls_ && plugin_->directory() != nullptr) plugin_->directory()->browse_close();
  }
#endif

 private:
  struct Cell {
    lv_obj_t *key{nullptr}, *icon{nullptr}, *name{nullptr}, *state{nullptr}, *more{nullptr};
    Area area;
    tessera::Text stable_id, account;
    Act act{Act::NONE};
    uint8_t option{0};
    bool choices{false};
    uint32_t mark{0};
  };

  // The words of a key, and the icon at its end: the arrow to the contact's other numbers, the star or none.
  void lay_(Cell &cell, uint32_t mark) {
    cell.mark = mark;
    const int name_x = pad_ + icon_w_ + ui::px(8);
    const int right = mark != 0 ? more_w_ : pad_;
    const int state_w = beside_ ? ui::mm(22) : std::max(1, cell_w_ - name_x - right);
    lv_obj_set_width(cell.name, std::max(1, cell_w_ - name_x - right - (beside_ ? state_w + ui::px(8) : 0)));
    lv_obj_set_width(cell.state, state_w);
    if (beside_) lv_obj_set_pos(cell.state, cell_w_ - right - state_w, (row_h_ - ui::line_height(Font::BODY)) / 2);
#ifdef USE_LDAP_DIRECTORY_BROWSE
    if (cell.more == nullptr) return;
    hide(cell.more, mark == 0);
    if (mark != 0) ui::set_text(cell.more, ui::icon(mark));
#endif
  }

#ifndef USE_LDAP_DIRECTORY_BROWSE
  int count_() { return static_cast<int>(plugin_->contact_count()); }
  Row row_(int i) const { return {plugin_->contact(static_cast<size_t>(i))}; }
  const char *nothing_() const { return plugin_->registered() ? "no_contacts" : "offline"; }
#else
  // How many keys there are now, and what they show: the contacts, a page of the phonebook or a contact's numbers.
  int count_() {
    const auto *book = scrolls_ ? plugin_->directory() : nullptr;
    const bool browsing = book != nullptr && book->browsing();
    const std::string_view scope = browsing ? book->browse_scope() : std::string_view{};
    if (scope != std::string_view(scope_)) {
      scope_.assign(scope);
      picked_.clear();
      turned_ = true;
    }
    if (picked_ != drawn_) {
      drawn_ = picked_;
      turned_ = true;
    }
    if (!browsing) {
      const int contacts = static_cast<int>(plugin_->contact_count());
      const auto *source = plugin_->directory();
      // First on the card. A tile offers it after the contacts, and only where a key is free.
      book_key_ = source != nullptr && source->browse_available() &&
                  (scrolls_ || contacts < static_cast<int>(cells_.size()));
      last_ = contacts;
      return contacts + book_key_;
    }
    if (book->browse_busy()) return 0;
    if (book->browse_error()) return 1;
    person_ = person_row_(*book);
    if (person_ != SIZE_MAX) return 1 + static_cast<int>(book->choice_count(person_));
    return static_cast<int>(book->browse_count()) + book->browse_has_previous() + book->browse_has_next();
  }

  // Whose numbers are open, as a row of the page. SIZE_MAX while the page itself shows.
  size_t person_row_(const ldap_directory::LdapDirectory &book) const {
    if (book.quick_choices_open()) return 0;
    if (picked_.empty()) return SIZE_MAX;
    for (size_t i = 0; i < book.browse_count(); ++i) {
      const auto *entry = book.browse_contact(i);
      if (entry != nullptr && entry->stable_id() == std::string_view(picked_)) return i;
    }
    return SIZE_MAX;
  }

  Row key_(Act act, const char *text, uint32_t icon) const {
    Row row;
    row.act = act;
    row.name = plugin_->text(text);
    row.icon = icon;
    row.tone = Tone::ACCENT;
    return row;
  }

  Row row_(int i) const {
    const auto *book = scrolls_ ? plugin_->directory() : nullptr;
    if (book == nullptr || !book->browsing()) {
      if (book_key_ && i == (scrolls_ ? 0 : last_)) return key_(Act::BOOK, "phonebook", ICON_BOOK);
      Row row{plugin_->contact(static_cast<size_t>(i - (scrolls_ && book_key_)))};
      row.choices = row.choices && scrolls_ && book_key_;
      return row;
    }
    if (book->browse_error()) return key_(Act::RETRY, "try_again", ICON_RETRY);
    if (person_ != SIZE_MAX) return number_(*book, i);
    if (book->browse_has_previous() && i-- == 0) return key_(Act::PREVIOUS, "previous_page", ICON_PREVIOUS);
    if (i >= static_cast<int>(book->browse_count())) return key_(Act::NEXT, "next_page", ICON_NEXT);
    return entry_(*book, static_cast<size_t>(i));
  }

  Row entry_(const ldap_directory::LdapDirectory &book, size_t i) const {
    Row row;
    const auto *entry = book.browse_contact(i);
    if (entry == nullptr) {
      row.act = Act::NONE;
      return row;
    }
    row.act = Act::ENTRY;
    row.stable_id = entry->stable_id();
    row.account = book.browse_scope();
    row.name = roomy::plain(entry->name);
    row.icon = icon_of(entry->kind);
    row.choices = book.choice_count(i) > 1;
    const size_t preferred = row.choices ? book.preferred_choice(i) : SIZE_MAX;
    if (preferred != SIZE_MAX) {
      const auto number = book.choice(i, preferred);
      row.state = text_of(number.account && !number.label.empty() ? number.label : number.user);
    } else {
      row.state = row.choices ? plugin_->text("choose_number") : roomy::plain(entry->number);
    }
    return row;
  }

  Row number_(const ldap_directory::LdapDirectory &book, int i) const {
    Row row;
    const auto *entry = book.browse_contact(person_);
    if (entry == nullptr) {
      row.act = Act::NONE;
      return row;
    }
    row.stable_id = entry->stable_id();
    row.account = book.browse_scope();
    if (i == 0) {
      row.act = Act::BACK;
      row.name = roomy::plain(entry->name);
      row.state = plugin_->text("choose_number");
      row.icon = ICON_BACK;
      return row;
    }
    row.act = Act::NUMBER;
    row.option = static_cast<uint8_t>(i - 1);
    const auto number = book.choice(person_, row.option);
    row.name = text_of(number.user);
    if (number.account && !number.label.empty()) row.name += " (" + text_of(number.label) + ")";
    const char *kind = "number_other";
    row.icon = ICON_PHONE;
    if (number.account || number.original) {
      kind = "number_sip";
      row.icon = ICON_DESK;
    } else if (number.label == "cell") {
      kind = "number_cell";
      row.icon = ICON_CELL;
    } else if (number.label == "work") {
      kind = "number_work";
      row.icon = ICON_WORK;
    } else if (number.label == "home") {
      kind = "number_home";
      row.icon = ICON_HOME;
    } else if (number.label == "fax") {
      kind = "number_fax";
      row.icon = ICON_FAX;
    }
    row.state = plugin_->text(kind);
    row.preferred = book.preferred_choice(person_) == row.option;
    return row;
  }

  // A key that reads the phonebook. The directory checks the page the key was drawn from before it calls.
  void browse_(const Cell &cell, bool more) {
    auto *book = plugin_->directory();
    if (book == nullptr) return;
    const std::string_view id(cell.stable_id), scope(cell.account);
    switch (cell.act) {
      case Act::CALL: book->open_quick_choices(id, scope); break;
      case Act::BOOK:
      case Act::RETRY: book->browse_open(); break;
      case Act::PREVIOUS: book->browse_previous(); break;
      case Act::NEXT: book->browse_next(); break;
      case Act::BACK: back(); break;
      case Act::NUMBER: book->browse_call(id, scope, cell.option); break;
      case Act::ENTRY: {
        if (!cell.choices) {
          book->browse_call(id, scope);
          break;
        }
        if (scope != book->browse_scope()) break;
        size_t preferred = SIZE_MAX;
        for (size_t i = 0; !more && i < book->browse_count(); ++i) {
          const auto *entry = book->browse_contact(i);
          if (entry != nullptr && entry->stable_id() == id) preferred = book->preferred_choice(i);
        }
        if (preferred != SIZE_MAX) {
          book->browse_call(id, scope, preferred);
        } else {
          picked_.assign(id);
        }
        break;
      }
      default: break;
    }
  }

  const char *nothing_() const {
    const auto *book = scrolls_ ? plugin_->directory() : nullptr;
    if (book != nullptr && book->browsing()) return book->browse_busy() ? "loading" : "no_entries";
    return plugin_->registered() ? "no_contacts" : "offline";
  }

  tessera::Text scope_, picked_, drawn_;  // the page and the contact whose numbers are open, and what is drawn of them
  size_t person_{SIZE_MAX};
  int last_{0};  // how many contacts there are
  bool book_key_{false}, book_asked_{false};
#endif

  VoipPhone *plugin_;
  bool scrolls_;
  tessera::List<Cell> cells_;
  int shown_{0}, most_{MOST};
  lv_obj_t *box_{nullptr}, *empty_{nullptr};
  int width_{0}, height_{0}, gap_{0}, pad_{0}, icon_w_{0}, more_w_{0}, row_h_{0}, columns_{1}, cell_w_{0};
  bool beside_{false};
  bool turned_{false};  // another page: start at its top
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
#ifdef USE_LDAP_DIRECTORY_BROWSE
      list_.opened();
#endif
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
#ifdef USE_LDAP_DIRECTORY_BROWSE
  ~ContactsCard() override { list_.close(); }
  bool on_back() override { return list_.back(); }
#endif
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
#ifdef USE_LDAP_DIRECTORY_BROWSE
  // A page of the phonebook came or went: draw it now instead of at the next second.
  if (directory_ != nullptr &&
      (directory_->browse_busy() != browse_busy_ || directory_->browse_scope() != std::string_view(browse_scope_))) {
    browse_busy_ = directory_->browse_busy();
    browse_scope_.assign(directory_->browse_scope());
    tessera::refresh();
  }
#endif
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
    case ContactKind::MEDIA_PLAYER:
      return 1;
    default:
      return 2;
  }
}

// Favorites with a position chosen in Home Assistant come first, in that order and across kinds.
static bool placed(const voip_stack::ContactEntry &entry) {
#ifdef USE_LDAP_DIRECTORY_QUICK_DIAL
  return entry.quick_dial_position != 0;
#else
  (void) entry;
  return false;
#endif
}

// The contacts in the order the lists show them; the directory's own order is kept inside each group.
size_t VoipPhone::contact_count() const {
  order_.clear();
  if (phone_ == nullptr) return 0;
  const size_t count = phone_->get_contact_count();
  order_.reserve(count);
#ifdef USE_LDAP_DIRECTORY_QUICK_DIAL
  for (size_t i = 0; i < count; ++i) {
    const voip_stack::ContactEntry *entry = phone_->get_contact(i);
    if (entry != nullptr && placed(*entry)) order_.push_back(static_cast<uint16_t>(i));
  }
  std::stable_sort(order_.begin(), order_.end(), [this](uint16_t a, uint16_t b) {
    return phone_->get_contact(a)->quick_dial_position < phone_->get_contact(b)->quick_dial_position;
  });
#endif
  for (int group = 0; group < 3; ++group) {
    for (size_t i = 0; i < count; ++i) {
      const voip_stack::ContactEntry *entry = phone_->get_contact(i);
      if (entry != nullptr && !placed(*entry) && group_of(entry->kind) == group) order_.push_back(static_cast<uint16_t>(i));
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
  view.icon = icon_of(entry->kind);
#ifdef USE_LDAP_DIRECTORY_BROWSE
  view.choices = entry->provider == directory_ && !entry->dial_choices.empty();
#endif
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
