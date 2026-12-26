// Exercise the plugin's actual drawing and tap paths with the bundled phonebook.
#include <cassert>
#include <deque>
#include <functional>
#include <memory>
#include <memory_resource>
#include <tuple>

#define USE_ESP32
#define USE_ESPHOME_VOIP_CONTACT_METADATA
#define USE_ESPHOME_VOIP_DIRECTORY
#define USE_ESPHOME_VOIP_BLF
#ifdef USE_VOIP_HA_AUTO_REGISTER  // What ldap_directory defines when Home Assistant manages it.
#define USE_LDAP_DIRECTORY_QUICK_DIAL
#define USE_LDAP_DIRECTORY_BROWSE
#endif
#include "../components/voip_stack/phonebook.h"
#include "../components/voip_stack/sip_blf.h"

struct lv_font_t {};
namespace esphome {
struct Component {
  virtual void setup() = 0;
  virtual void loop() = 0;
  virtual float get_setup_priority() const = 0;
};
namespace setup_priority { constexpr float DATA = 0; }
namespace speaker { struct Speaker {}; }
namespace font { struct Font { lv_font_t face; const lv_font_t *get_lv_font() const { return &face; } }; }
uint32_t millis() { return 0; }

namespace voip_stack {
struct VoipStack {
  Phonebook book;
  const ContactEntry *extra{nullptr};  // Simulate a future provider exceeding the current directory limit.
  size_t counts{0};
  std::vector<std::pair<std::string, std::string>> calls;
  std::vector<std::pair<std::string, std::string>> outgoing;
  std::string registered_line;
  bool calling{false}, auto_answer{false};
  size_t get_contact_count() { ++counts; return book.size() + (extra != nullptr); }
  const ContactEntry *get_contact(size_t i) const { return i == book.size() ? extra : book.at(i); }
  std::string_view get_contact_account_view(const ContactEntry &entry) const { return entry.account_id; }
  bool call_contact(const std::string &id, std::string_view account) {
    calls.emplace_back(id, account);
    return book.find_id(id, account) != nullptr;
  }
  BlfStatus get_contact_blf(std::string_view, std::string_view) const { return {}; }
  template<class F> void add_on_blf_state_callback(F) {}
  void start_call_on_line(const std::string &target, const std::string &line, bool send_video, bool receive_video) {
    assert(!send_video && !receive_video);
    outgoing.emplace_back(target, line);
    calling = true;
  }
  bool is_registered(const std::string &line) const { return line == registered_line; }
  bool is_ringing() const { return false; }
  bool is_calling() const { return calling; }
  bool is_in_call() const { return false; }
  bool is_active() const { return calling; }
  bool is_auto_answer() const { return auto_answer; }
  bool is_do_not_disturb() const { return false; }
  void set_auto_answer(bool enabled) { auto_answer = enabled; }
  void set_do_not_disturb(bool) {}
  void answer_call() {}
  void decline_call(const char * = nullptr) {}
  void call_toggle() {}
  std::string get_caller() const { return {}; }
  std::string get_active_peer_name() const { return {}; }
  std::string get_current_destination() const { return {}; }
};
}  // namespace voip_stack
}  // namespace esphome

namespace esphome::ldap_directory {
// The states the real directory goes through, without its worker and network.
struct LdapDirectory {
#ifdef USE_LDAP_DIRECTORY_BROWSE
  struct Choice { std::string_view user, label; bool account, original; };
  struct Person { voip_stack::ContactEntry entry; std::vector<Choice> choices; size_t preferred{SIZE_MAX}; };
  using Call = std::tuple<std::string, std::string, size_t>;
  bool available{true}, open{false}, busy{false}, error{false}, before{false}, after{false};
  std::string quick, scope;
  std::vector<Person> page;
  Person favorite;
  std::vector<Call> calls;
  int serial{0}, turns{0};

  bool browse_available() const { return available; }
  bool browsing() const { return open; }
  bool browse_busy() const { return busy; }
  bool browse_error() const { return error; }
  bool quick_choices_open() const { return !quick.empty(); }
  std::string_view browse_scope() const { return scope; }
  bool browse_has_previous() const { return before && !busy; }
  bool browse_has_next() const { return after && !busy; }
  size_t browse_count() const { return !quick.empty() ? 1 : busy || error ? 0 : page.size(); }
  const Person &person(size_t i) const { return quick.empty() ? page.at(i) : favorite; }
  const voip_stack::ContactEntry *browse_contact(size_t i) const {
    return i < browse_count() ? &person(i).entry : nullptr;
  }
  size_t choice_count(size_t i) const { return person(i).choices.size(); }
  Choice choice(size_t i, size_t n) const { return person(i).choices.at(n); }
  size_t preferred_choice(size_t i) const { return person(i).preferred; }
  void open_quick_choices(std::string_view id, std::string_view line) {
    assert(!open && line == "ha" && id == favorite.entry.stable_id());
    quick = id;
    open = true;
    scope = "quick:" + std::to_string(++serial);
  }
  void load() { open = busy = true; error = false; scope = "ldap:" + std::to_string(++serial); }
  void browse_open() { load(); }
  void browse_previous() { --turns; load(); }
  void browse_next() { ++turns; load(); }
  void browse_close() {
    open = busy = error = before = after = false;
    quick.clear();
    scope.clear();
  }
  void browse_call(std::string_view id, std::string_view from, size_t option = SIZE_MAX) {
    if (from != scope) return;
    calls.emplace_back(id, from, option);
    browse_close();
  }
#endif
};
}  // namespace esphome::ldap_directory

// Keep only the LVGL attributes observed by the tests.
struct lv_obj_t {
  std::deque<lv_obj_t> children;
  std::string text;
  const lv_font_t *font{nullptr};
  bool hidden{false}, clickable{true}, scrollable{false};
  int scroll_y{0}, x{0}, y{0}, width{0}, height{0};
};
constexpr int LV_TEXT_ALIGN_CENTER = 0, LV_TEXT_ALIGN_RIGHT = 1, LV_RADIUS_CIRCLE = 2;
constexpr int LV_DIR_VER = 1, LV_SCROLLBAR_MODE_ACTIVE = 2, LV_ANIM_OFF = 0;
lv_obj_t *lv_obj_create(lv_obj_t *parent) { return &parent->children.emplace_back(); }
void lv_obj_set_hidden(lv_obj_t *obj, bool hide) { obj->hidden = hide; }
bool lv_obj_is_hidden(lv_obj_t *obj) { return obj->hidden; }
void lv_obj_set_clickable(lv_obj_t *obj, bool enabled) { obj->clickable = enabled; }
void lv_obj_set_scrollable(lv_obj_t *obj, bool enabled) { obj->scrollable = enabled; }
void lv_obj_set_scroll_dir(lv_obj_t *, int dir) { assert(dir == LV_DIR_VER); }
void lv_obj_set_scrollbar_mode(lv_obj_t *, int) {}
int lv_obj_get_scroll_y(lv_obj_t *obj) { return obj->scroll_y; }
void lv_obj_set_style_text_font(lv_obj_t *obj, const lv_font_t *font, int) { obj->font = font; }
void lv_obj_scroll_to_y(lv_obj_t *obj, int y, int) { obj->scroll_y = y; }
void lv_obj_readjust_scroll(lv_obj_t *obj, int) {
  int bottom = 0;
  for (const auto &child : obj->children)
    if (!child.hidden) bottom = std::max(bottom, child.y + child.height);
  obj->scroll_y = std::min(obj->scroll_y, std::max(0, bottom - obj->height));
}
void lv_obj_remove_style_all(lv_obj_t *) {}
void lv_obj_set_width(lv_obj_t *obj, int w) { obj->width = w; }
void lv_obj_set_size(lv_obj_t *obj, int w, int h) { obj->width = w; obj->height = h; }
void lv_obj_set_pos(lv_obj_t *obj, int x, int y) { obj->x = x; obj->y = y; }
void lv_obj_center(lv_obj_t *) {}
void lv_obj_set_style_radius(lv_obj_t *, int, int) {}
void lv_obj_set_style_text_align(lv_obj_t *, int, int) {}

namespace theme { enum Role { INK, INK_SOFT, RAISED, MUTED, ACCENT, ON_ACCENT }; }
namespace roomy {
template<class T> std::string plain(const T &s) { return {s.data(), s.size()}; }
}
namespace tessera {
using Text = std::pmr::string;
template<class T> using List = std::pmr::vector<T>;
struct Point { int x, y; };
Point tap;
Point tap_point() { return tap; }
enum class Font { ICON_SMALL, ICON, BODY_LARGE, BODY, TITLE };
enum class Tone { NORMAL, ACCENT, GOOD, ALERT, BUSY };
enum class Motion { RIPPLE };
namespace ui {
int px(int n) { return n; }
int mm(int n) { return n * 5; }
int line_height(Font font) { return font == Font::ICON ? 32 : font == Font::TITLE ? 20 : 16; }
bool large() { return false; }
lv_obj_t *block(lv_obj_t *parent, theme::Role) {
  auto *obj = lv_obj_create(parent);
  obj->clickable = false;
  return obj;
}
void takes_taps(lv_obj_t *obj) { obj->clickable = true; }
lv_obj_t *label(lv_obj_t *parent, Font font, theme::Role role) {
  auto *obj = block(parent, role);
  obj->height = line_height(font);
  return obj;
}
void set_text(lv_obj_t *obj, const std::string &text) { obj->text = text; }
std::string icon(uint32_t n) { return std::to_string(n); }
void set_fill(lv_obj_t *, Tone, theme::Role) {}
void set_color(lv_obj_t *, theme::Role) {}
void set_tone(lv_obj_t *, Tone, theme::Role) {}
void animate(lv_obj_t *, Motion, int) {}
void still(lv_obj_t *) {}
void marquee(lv_obj_t *) {}
}  // namespace ui

struct TileOptions {
  const char *destination;
  const TileOptions &operator[](std::string_view key) const { assert(key == "destination"); return *this; }
  const char *operator|(const char *fallback) const { return destination ? destination : fallback; }
};
struct TileContext { lv_obj_t *parent; int width, height, tile; const char *name; TileOptions options{}; };
struct CardContext { lv_obj_t *parent; int width, height; const char *entity = ""; int tile = -1; };
struct PopupContext { lv_obj_t *parent; int width, key, corner; };
struct Tile {
  virtual ~Tile() = default;
  virtual void create(const TileContext &) = 0;
  virtual void on_tick(uint32_t) = 0;
  virtual void on_theme() = 0;
  virtual void on_tap() = 0;
};
struct Card {
  virtual ~Card() = default;
  virtual bool on_back() { return false; }
  virtual void open(const CardContext &) = 0;
  virtual void on_tick(uint32_t) = 0;
  virtual void on_theme() = 0;
  virtual void on_tap() = 0;
};
struct Popup {
  virtual void open(const PopupContext &) = 0;
  virtual void on_interval(uint32_t) = 0;
  virtual void on_theme() = 0;
  virtual void on_tap() = 0;
  virtual void on_dismiss() = 0;
};
struct BarItem { bool shown; uint32_t icon; std::string text; Tone tone; };
struct SettingsPage {
  std::function<bool()> read_answer;
  std::function<void(bool)> write_answer;
  template<class F> void info(const char *, F) {}
  template<class F, class G> void toggle(const char *label, F read, G write) {
    if (std::string_view(label) == "auto_answer") {
      read_answer = read;
      write_answer = write;
    }
  }
};
struct Plugin {
  virtual void on_interval(uint32_t) = 0;
  virtual void before_update() = 0;
  virtual bool settings(SettingsPage &) = 0;
  std::function<Tile *()> make_speed_dial;
  template<class F> void add_tile(std::string_view id, F make) {
    if (id == "speed_dial") make_speed_dial = make;
  }
  template<class F> void add_card(const char *, F) {}
  template<class F> void add_bar_item(const char *, F) {}
  const char *text(const char *key) const { return key; }
  const char *plugin_id() const { return "voip_phone"; }
};
int opened = 0;
int popups = 0;
std::function<void(int, const std::string &)> on_open;
bool open_card(const char *, const char *id, const std::string &, int tile, const std::string &title = "") {
  assert(std::string_view(id) == "contacts");
  ++opened;
  if (on_open) on_open(tile, title);
  return true;
}
void close_popup(Plugin *) {}
bool popup_shown(Plugin *) { return false; }
template<class F> void show_popup(Plugin *, F) { ++popups; }
void refresh() {}
struct Sound {};
struct SoundPlayer {
  void set_speaker(esphome::speaker::Speaker *) {}
  void loop() {}
  void play(Sound) {}
  void stop() {}
};
namespace audio {
enum class Role { CALL };
enum class Side { BOTH };
template<class F> bool claim(Side, Role, int, F) { return true; }
void release(Side, Role, int) {}
}
}  // namespace tessera

#include "../components/voip_phone/voip_phone.cpp"

using namespace esphome::voip_phone;
using namespace esphome::voip_stack;

esphome::font::Font icons;

ContactEntry entry(std::string name, ContactKind kind, std::string id, std::string account = "ha") {
  ContactEntry e;
  e.name = name;
  e.kind = kind;
  e.route = "sip:" + name + "@pbx.test";
  e.id = id;
  e.account_id = account;
  return e;
}

void test_answer_automatically() {
  VoipStack phone;
  VoipPhone plugin;
  plugin.set_icons(&icons);
  plugin.set_phone(&phone);
  tessera::SettingsPage page;
  assert(plugin.settings(page));
  assert(page.read_answer && page.write_answer);
  assert(!page.read_answer());
  page.write_answer(true);
  assert(phone.is_auto_answer() && page.read_answer());
  page.write_answer(false);
  assert(!phone.is_auto_answer() && !page.read_answer());
}

void test_speed_dial() {
#ifdef USE_VOIP_HA_AUTO_REGISTER
  const std::string line = "ha";
#else
  const std::string line = "pbx";
#endif
  VoipStack phone;
  phone.registered_line = line;
  VoipPhone plugin;
  plugin.set_icons(&icons);
  plugin.set_phone(&phone);
  plugin.setup();
  assert(plugin.make_speed_dial);

  // The name and options live only during create(). A second tile must keep its own destination.
  lv_obj_t living, study;
  std::unique_ptr<tessera::Tile> first(plugin.make_speed_dial()), second(plugin.make_speed_dial());
  char number[] = " 00202 ";
  first->create({&living, 160, 90, 0, "Living Room", {number}});
  number[1] = '9';
  second->create({&study, 130, 26, 1, "", {"Study Phone"}});
  assert(living.children[1].text == "Living Room" && living.children[2].text == "00202");
  assert(study.children.back().text == "Study Phone");
  // The app can supply the generic tile name even if the user left Name empty.
  lv_obj_t compact;
  SpeedDialTile unnamed(&plugin);
  unnamed.create({&compact, 120, 26, 2, "Speed dial", {"203"}});
  assert(compact.children.back().text == "Speed dial (203)");
  first->on_tap();  // Works even with no directory.
  assert(phone.outgoing.size() == 1 && phone.outgoing.back() == std::make_pair(std::string("00202"), line));
  second->on_tap();  // The SIP state changed before Tessera's next tick.
  assert(phone.outgoing.size() == 1);
  plugin.on_interval(250);
  first->on_tick(1);
  assert(living.children.back().text == "st_busy" && tessera::popups == 1);
  second->on_tap();  // Restore the existing call.
  assert(tessera::popups == 2 && phone.outgoing.size() == 1);
  phone.calling = false;
  plugin.on_interval(500);

  // No fallback to a different registered line, a selected contact, or the tile's name.
  phone.registered_line = "external";
  phone.book.replace_all({entry("Study Phone", ContactKind::SIP_ACCOUNT, "someone-else")});
  first->on_tap();
  first->on_tick(2);
  assert(living.children.back().text == "offline" && phone.outgoing.size() == 1);
  phone.registered_line = line;
  first->on_theme();
  assert(living.children.size() == 3 && living.children.back().text == "00202");
  for (const char *invalid : {"", "  ", "202\r\nUnexpected", "202\x7f"}) {
    lv_obj_t room;
    SpeedDialTile unset(&plugin);
    unset.create({&room, 120, 80, 2, "Living Room", {invalid}});
    assert(room.children.back().text == "set_destination");
    unset.on_tap();
  }
  assert(phone.outgoing.size() == 1);
  second->on_tap();
  assert(phone.outgoing.size() == 2 && phone.outgoing.back() == std::make_pair(std::string("Study Phone"), line));
  assert(phone.calls.empty() && tessera::opened == 0);

  // Short, narrow and tall tiles keep every label inside the drawing area without overlap.
  for (int w : {32, 90, 320}) {
    for (int h : {16, 20, 36, 40, 56, 76, 240}) {
      lv_obj_t room;
      SpeedDialTile tile(&plugin);
      tile.create({&room, w, h, 0, "", {"202"}});
      int bottom = 0, right = 0;
      for (const auto &part : room.children) {
        assert(part.width > 0 && part.x >= 0 && part.x + part.width <= w);
        assert(part.height > 0 && part.y >= 0 && part.y + part.height <= h);
        assert(part.y >= bottom || part.x >= right);
        bottom = part.y + part.height;
        right = part.x + part.width;
      }
    }
  }
}

#ifdef USE_LDAP_DIRECTORY_BROWSE
void test_phonebook() {
  using esphome::ldap_directory::LdapDirectory;
  using Call = LdapDirectory::Call;
  VoipStack phone;
  LdapDirectory book;
  VoipPhone plugin;
  plugin.set_icons(&icons);
  plugin.set_phone(&phone);
  plugin.set_directory(&book);
  auto desk = entry("Desk", ContactKind::SIP_ACCOUNT, "desk");
  auto anna = entry("Anna", ContactKind::CONTACT, "anna");
  auto radio = entry("Radio", ContactKind::MEDIA_PLAYER, "radio");
  // Positions chosen in Home Assistant win over the grouping by kind.
  anna.quick_dial_position = 2;
  radio.quick_dial_position = 1;
  anna.dial_choices = "n+3901\twork\nn+3902\tcell\n";
  anna.provider = &book;
  phone.book.replace_directory(&book, {desk, anna, radio});

  constexpr int W = 240, ROW = 51;  // the name over the state, 45 and a gap of 6
  lv_obj_t room;
  auto card = std::make_unique<ContactsCard>(&plugin);
  card->open({&room, W, 86});
  auto &box = room.children.front();
  auto &keys = box.children;
  auto name = [&](int i) { return keys[i].hidden ? std::string("-") : keys[i].children[1].text; };
  auto state = [&](int i) { return keys[i].children[2].text; };
  auto icon = [&](int i) { return std::stoul(keys[i].children[0].text); };
  auto arrow = [&](int i) { return !keys[i].children[3].hidden; };
  auto tap = [&](int row, bool more = false) {
    box.scroll_y = row * ROW;
    tessera::tap = {more ? W - 3 : 10, 10};
    card->on_tap();
  };
  assert(name(0) == "phonebook" && name(1) == "Radio" && name(2) == "Anna" && name(3) == "Desk" && name(4) == "-");
  assert(arrow(2) && !arrow(0) && !arrow(1) && !arrow(3));

  // A favorite still takes one tap. Its arrow lists the other numbers.
  tap(2);
  assert(phone.calls.size() == 1 && phone.calls.back().first == "anna" && !book.open);
  book.favorite = {anna, {{"+3901", "work", false, false}, {"+3902", "cell", false, false}}, 1};
  tap(2, true);
  assert(phone.calls.size() == 1 && book.quick == "anna" && box.scroll_y == 0);
  assert(name(0) == "Anna" && name(1) == "+3901" && state(1) == "number_work" && state(2) == "number_cell");
  assert(icon(1) == 0xF00D6 && icon(2) == 0xF011C && name(3) == "-");  // briefcase, cellphone
  assert(!arrow(1) && arrow(2) && keys[2].children[3].text == std::to_string(0xF04CE));  // the preferred one's star
  tap(2);
  assert(book.calls.back() == Call("anna", "quick:1", 1) && name(0) == "phonebook");
  tap(2, true);
  assert(card->on_back() && !book.open && name(0) == "phonebook" && !card->on_back());

  // The phonebook: loading, a page, and the keys that turn it.
  tap(0);
  assert(book.busy && name(0) == "-" && room.children.back().text == "loading" && !room.children.back().hidden);
  book.busy = false;
  book.after = true;
  auto shop = entry("Shop", ContactKind::CONTACT, "shop");
  shop.number = "055";
  auto carla = entry("Carla", ContactKind::SIP_ACCOUNT, "carla");
  auto dario = entry("Dario", ContactKind::CONTACT, "dario");
  book.page = {{shop, {}},
               {carla, {{"carla", "201", true, false}, {"+3903", "home", false, false}}, 0},
               {dario, {{"+3904", "fax", false, false}, {"+3905", "", false, false}}}};
  card->on_tick(1);
  assert(name(0) == "Shop" && state(0) == "055" && !arrow(0));
  assert(name(1) == "Carla" && state(1) == "201" && arrow(1));
  assert(name(2) == "Dario" && state(2) == "choose_number" && name(3) == "next_page" && name(4) == "-");
  tap(3);
  assert(book.turns == 1 && book.busy);
  book.busy = false;
  book.before = true;
  book.after = false;
  card->on_tick(2);
  assert(name(0) == "previous_page" && name(3) == "Dario" && name(4) == "-");

  // No preferred number: ask, never guess. Back returns to the same page.
  const auto calls = book.calls.size();
  const auto scope = book.scope;
  tap(3);
  assert(book.calls.size() == calls && name(0) == "Dario" && state(1) == "number_fax" && state(2) == "number_other");
  tap(0);
  assert(book.open && name(0) == "previous_page");
  tap(3);
  assert(card->on_back() && book.open && name(0) == "previous_page");
  // A preferred number is one tap, and its arrow still offers the rest.
  tap(2, true);
  assert(name(1) == "carla (201)" && state(1) == "number_sip" && state(2) == "number_home");
  assert(card->on_back());
  tap(2);
  assert(book.calls.back() == Call("carla", scope, 0));

  // A page that changed since it was drawn never takes the call of the old one.
  tap(0);
  book.busy = false;
  card->on_tick(3);
  const auto before = book.calls.size();
  book.scope = "ldap:new";
  tap(0);
  assert(book.calls.size() == before);
  tap(0);
  assert(book.calls.size() == before + 1 && book.calls.back() == Call("shop", "ldap:new", SIZE_MAX));

  tap(0);
  book.busy = false;
  book.error = true;
  card->on_tick(4);
  assert(name(0) == "try_again" && name(1) == "-");
  tap(0);
  assert(book.busy && !book.error);
  book.busy = false;
  book.page.clear();
  card->on_tick(5);
  assert(name(0) == "-" && room.children.back().text == "no_entries");
  // A full page fits the keys made when the card opened.
  for (int i = 0; i < 32; ++i) book.page.push_back({entry("P" + std::to_string(i), ContactKind::CONTACT, std::to_string(i)), {}});
  book.before = book.after = true;
  const int opened = tessera::opened;
  card->on_tick(6);
  assert(tessera::opened == opened && name(33) == "next_page");
  card.reset();
  assert(!book.open);

  // A tile only calls, without arrows. A free key leads straight to the phonebook.
  lv_obj_t tile_room;
  ContactsTile tile(&plugin);
  tile.create({&tile_room, W, 4 * 46, 0, "Test"});
  assert(tile_room.children[0].children[1].text == "Radio");
  tessera::tap = {W - 3, 46 + 10};
  tile.on_tap();
  assert(phone.calls.back().first == "anna" && !book.open);
  assert(tile_room.children[3].children[1].text == "phonebook");
  tessera::tap = {10, 3 * 46 + 10};
  tile.on_tap();
  assert(tessera::opened == opened + 1 && book.busy);
  book.browse_close();
  tessera::opened = opened;
  lv_obj_t full_room;
  ContactsTile full(&plugin);
  full.create({&full_room, W, 3 * 46, 0, "Test"});  // Every key has its contact.
  assert(full_room.children[2].children[1].text == "Desk");
  // Without a directory to browse, the contacts stay as they were.
  book.available = false;
  lv_obj_t plain;
  ContactsCard contacts(&plugin);
  contacts.open({&plain, W, 86});
  assert(plain.children.front().children[0].children[1].text == "Radio");
}
#endif

int main() {
  test_answer_automatically();
#ifdef USE_LDAP_DIRECTORY_BROWSE
  test_phonebook();
#endif
  test_speed_dial();
  VoipStack phone;
  VoipPhone plugin;
  plugin.set_icons(&icons);
  plugin.set_phone(&phone);
  auto kitchen = entry("Kitchen", ContactKind::ESP, "kitchen-with-long-stable-id", "home-account-number-one");
  auto office = entry("Office", ContactKind::SIP_ACCOUNT, "office");
  auto queue = entry("Queue", ContactKind::SERVICE, "queue");
  auto outside = entry("Outside", ContactKind::CONTACT, "outside");
  phone.book.replace_all({outside, kitchen, queue, office});

  lv_obj_t room;
  ContactsCard card(&plugin);
  card.open({&room, 240, 86});  // Two 40-pixel rows separated by 6 pixels.
  auto &box = room.children.front();
  assert(box.scrollable && !box.clickable);
  auto &keys = box.children;
  assert(keys[0].clickable && keys[0].children[1].text == "Kitchen");
  assert(keys[1].children[1].text == "Office");
  assert(keys[2].children[1].text == "Queue");
  assert(keys[3].children[1].text == "Outside");

  // The directory, and even a second view, can refresh before this card repaints.
  phone.book.replace_all({office, kitchen, queue, outside});
  lv_obj_t tile_room;
  ContactsTile tile(&plugin);
  tile.create({&tile_room, 240, 86, 0, "Test"});
  tessera::tap = {10, 10};
  card.on_tap();
  assert(phone.calls.size() == 1 && phone.calls.back() == std::make_pair(kitchen.id, kitchen.account_id));

  kitchen.account_id = "other";
  phone.book.replace_all({kitchen});
  card.on_tap();  // The same ID on a different account must not be called.
  tile.on_tap();  // Office is gone.
  assert(phone.calls.size() == 1);
  tessera::tap = {10, 50};
  tile.on_tap();
  assert(tessera::opened == 1 && phone.calls.size() == 1);

  phone.book.replace_all({office, kitchen, queue, outside});
  card.on_tick(1);
  box.scroll_y = 46;
  card.on_tap();
  assert(phone.calls.size() == 2 && phone.calls.back() == std::make_pair(queue.id, queue.account_id));
  phone.book.replace_all({outside});
  card.on_tick(2);
  assert(box.scroll_y == 0 && keys[1].hidden);
  card.on_tap();
  assert(phone.calls.size() == 2);

  // Without a contact ID, the URI itself is the original stable ID.
  outside.id.clear();
  phone.book.replace_all({outside});
  card.on_tick(3);
  outside.id = "new-owner";
  phone.book.replace_all({outside});
  assert(phone.book.find_id(outside.route, "ha") != nullptr);  // URI fallback would select the replacement.
  tessera::tap = {10, 10};
  card.on_tap();
  assert(phone.calls.size() == 2);
  card.on_tick(4);
  card.on_tap();
  assert(phone.calls.size() == 3 && phone.calls.back() == std::make_pair(outside.id, outside.account_id));

  // Open before the first directory arrives, then populate both columns without reopening.
  phone.book.clear();
  lv_obj_t wide_room;
  ContactsCard wide(&plugin);
  wide.open({&wide_room, 480, 86});
  auto second = entry("Study", ContactKind::SIP_ACCOUNT, office.id, "second");
  phone.book.replace_all({office, second});
  wide.on_tick(5);
  tessera::tap = {260, 10};
  wide.on_tap();
  assert(phone.calls.size() == 4 && phone.calls.back() == std::make_pair(second.id, second.account_id));

  // Empty scope would act as a wildcard in Phonebook::find_id.
  second.account_id.clear();
  phone.book.replace_all({second});
  wide.on_tick(6);
  tessera::tap = {10, 10};
  wide.on_tap();
  assert(phone.calls.size() == 4);

  // An empty card only prepares the visible keys. The first large sync must make the last row reachable.
  assert(tessera::opened == 1);
  phone.book.clear();
  lv_obj_t small_room, full_room;
  ContactsCard small(&plugin), full(&plugin);
  small.open({&small_room, 240, 86, "", 7});
  assert(small_room.children.front().children.size() == 2);
  std::vector<ContactEntry> entries;
  for (size_t i = 0; i < Phonebook::MAX_CONTACTS; ++i)
    entries.push_back(entry("Desk" + std::to_string(i), ContactKind::ESP, "id" + std::to_string(i)));
  phone.book.replace_all(entries);
  tessera::on_open = [&](int tile, const std::string &title) {
    assert(tessera::opened == 2 && tile == 7 && title.empty());  // Tessera supplies this tile's title.
    full.open({&full_room, 240, 86, "", tile});
    full.on_tick(7);  // Tessera also ticks a new card before open_card returns.
  };
  small.on_tick(7);
  assert(tessera::opened == 2);
  auto &full_box = full_room.children.front();
  assert(full_box.children.size() == entries.size());
  assert(full_box.children.back().children[1].text == entries.back().name);
  full_box.scroll_y = full_box.children.back().y + full_box.children.back().height - full_box.height;
  tessera::tap = {10, 50};
  full.on_tap();
  assert(phone.calls.size() == 5 && phone.calls.back().first == entries.back().id);
  phone.extra = &office;
  phone.counts = 0;
  full.on_tick(8);
  assert(tessera::opened == 2 && phone.counts == 1);

  // Without a source tile, keep the translated stock title.
  phone.extra = nullptr;
  phone.book.clear();
  lv_obj_t detached_room;
  ContactsCard detached(&plugin);
  detached.open({&detached_room, 240, 86});
  tessera::on_open = [](int tile, const std::string &title) {
    assert(tile == -1 && title == "contacts");
  };
  phone.book.replace_all({office, kitchen, outside});
  detached.on_tick(9);
  assert(tessera::opened == 3);
}
