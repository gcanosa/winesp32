#pragma once
// Shared by the ui_retro sources: retro tokens (spec §4.1, same values as web/retro.css), widget helpers
// and navigation. Everything here runs in the LVGL task (or under bsp::lock()).

#include <cstdint>
#include <initializer_list>
#include <functional>
#include <string>

#include "countries.h"
#include "i18n.h"
#include "lvgl.h"
#include "pixel_art.h"
#include "lyrics.h"
#include "settings.h"
#include "ui.h"

namespace ui {

inline constexpr uint32_t CHASSIS = 0x29293D, CHASSIS_DK = 0x1E1E2E, LCD = 0x0A0A12, GREEN = 0x00FF41, GHOST = 0x0A1E10,
                          LABEL = 0xB8C0D0, AMBER = 0xFFB000, RED = 0xFF1E1E, WHITE = 0xFFFFFF, SEL_BG = 0x000080,
                          BEV_HI = 0x5A5A7A, BEV_LO = 0x101018, SPEC_LO = 0x00E640, SPEC_MID = 0xFFE600, SPEC_HI = 0xFF1E1E,
                          UNLIT = 0x2A2A40, PLAYED = 0x5E8068;  // PLAYED: episodes heard to the end
// Window chrome (same as web/retro.css): black-edged steel buttons and knobs, gold title-bar ridges, LEDs.
inline constexpr uint32_t EDGE = 0x06060A, BTN_HI = 0x7A7AA0, BTN_TOP = 0x4A4A66, BTN_BOT = 0x2A2A40, BTN_LO = 0x191926,
                          BTN_ON_BOT = 0x262638, TITLE_TOP = 0x34344E, GRIP_HI = 0xCFB573, GRIP_LO = 0x4D3B13,
                          KEY_HI = 0xF2F4FA, KEY_TOP = 0xC2C8D6, KEY_BOT = 0x868CA2, KEY_LO = 0x565C72, KEY_INK = 0x20202E,  // transport keys
                          LED_OFF = 0x0E3018;
inline lv_color_t rgb(uint32_t hex) { return lv_color_hex(hex); }

// Fonts, all but the lyrics ones pixel fonts: Fusion Pixel 12 / 10 px for labels and buttons (LV_SYMBOL icons from
// Montserrat behind it), Unscii for green LCD readouts. Each is a copy of the font with a `fallback` font for accented letters and typographic punctuation (fonts/font_latin_*.c; the pixel
// readouts get font_unscii_latin_*.c, drawn on the same grid), so headlines and stream titles in any Latin-script
// language render. init_fonts() fills them; call it before building any screen.
extern lv_font_t font_ui, font_small, font_mono, font_big, font_words, font_line;  // the last two: lyrics, 16 and 24 px
inline const lv_font_t *const FONT_UI = &font_ui;
inline const lv_font_t *const FONT_SMALL = &font_small;
inline const lv_font_t *const FONT_MONO = &font_mono;
inline const lv_font_t *const FONT_BIG = &font_big;
inline const lv_font_t *const FONT_WORDS = &font_words;
inline const lv_font_t *const FONT_LINE = &font_line;
void init_fonts();

// ------------------------------------------------------------------------------------------------ widgets
// label(), button(), led_button(), pill() keys, titlebar() titles and text_entry() prompts translate their text
// (tr(), i18n.h); list_row() and lv_label_set_text() don't, so names from the network are never altered.
enum class Bevel : uint8_t { Raised, Sunken, Button, Window };  // Button / Window: black edge + 1 px inner bevel

void fill(lv_layer_t *layer, int x, int y, int w, int h, uint32_t color);  // absolute screen coords
lv_obj_t *canvas_obj(lv_obj_t *parent, int w, int h);  // bare object for custom drawing (LV_EVENT_DRAW_MAIN)
lv_area_t coords(lv_event_t *e);                       // the drawing object's screen area
uint32_t lerp(uint32_t a, uint32_t b, float t);        // 0xRRGGBB blend
uint32_t band_color(float frac);                       // EQ slots and curve: green 0, yellow 0.5, red 1, a little muted
void bevel(lv_obj_t *obj, Bevel b, int width = 1);  // pressed/checked raised objects draw sunken
lv_obj_t *screen();                                 // a new chassis-colored screen
lv_obj_t *window(lv_obj_t *parent);                 // the same, as a full-screen object inside parent
lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, Bevel b, int bevel_width = 1);
lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h);  // transparent, not scrollable
lv_obj_t *hbox(lv_obj_t *parent, int gap);  // transparent flex row sized to its content
lv_obj_t *label(lv_obj_t *parent, const char *text, uint32_t color = LABEL, const lv_font_t *font = FONT_UI);
lv_obj_t *button(lv_obj_t *parent, const char *text, int w, int h, const lv_font_t *font = FONT_UI);
lv_obj_t *pill(lv_obj_t *parent, const char *key);  // sunken readout; returns the (green) value label
// Fill: green fill up to the knob. Level: the whole track lit, green -> red with the value (volume). Green: lit green.
// Seek: empty groove, gold knob, hidden while disabled.
enum class Track : uint8_t { Fill, Level, Green, Seek, Balance };
lv_obj_t *slider(lv_obj_t *parent, int w, int min, int max, Track track = Track::Fill);
void follow_finger(lv_obj_t *slider);  // moves from the first touch; not for sliders in a list that scrolls
inline constexpr int VSLIDER_KNOB_H = 16;
lv_obj_t *vslider(lv_obj_t *parent, int h, int min, int max);  // EQ band: slot colored by the value, silver knob
lv_obj_t *led_button(lv_obj_t *parent, const char *text, int w, int h);  // toggle with an LED, lit while CHECKED; text may be null
// Icons LVGL's symbol set lacks, from the same FontAwesome 5 (fonts/font_icons_14.c, tools/gen_fonts.sh).
inline constexpr char ICON_HEART[] = "\xEF\x80\x84";  // U+F004
inline constexpr char ICON_MOON[] = "\xEF\x86\x86";   // U+F186
// The same idea for FONT_MONO (list meta columns, readouts): LV_SYMBOL_* aren't in Unscii, these CP437 marks are.
inline constexpr char MONO_CHECK[] = "\xE2\x88\x9A";  // U+221A
inline constexpr char MONO_PLAY[] = "\xE2\x96\xBA";   // U+25BA
inline constexpr char MONO_HEART[] = "\xE2\x99\xA5";  // U+2665
lv_obj_t *icon(lv_obj_t *parent, const char *glyph);    // in the parent's text color, so it follows a button's states
void scroll_speed(lv_obj_t *label);  // a scrolling label at settings.scroll_speed (call again after a change)
lv_obj_t *seg7(lv_obj_t *parent, int height, const char *initial);  // '^' draws a degree sign
void seg7_set(lv_obj_t *obj, const char *text);
lv_obj_t *sprite(lv_obj_t *parent, int size, art::Icon icon);
lv_obj_t *flag(lv_obj_t *parent, const Country &c, int scale);  // pixel-art flag, FLAG_H * scale high
void sprite_set(lv_obj_t *obj, art::Icon icon);
lv_obj_t *spectrum(lv_obj_t *parent, int x, int y, int w, int h);  // fed from audio::levels()
void style_keyboard(lv_obj_t *kb);
void style_textarea(lv_obj_t *ta);
// Prompt, one-line text field and keyboard laid out in `parent` (470 x 230 or more). done() runs deferred, after the
// keyboard is gone: with the text on OK, with nullptr on cancel.
void text_entry(lv_obj_t *parent, const char *prompt, const char *initial, void (*done)(const std::string *text));
void defer(void (*fn)());  // run fn after the current event (it may delete the widget that fired it)
// Modal question over any screen; on_yes / on_no run after it closes. no = nullptr: one button (a notice).
void ask(const char *question, const std::string &detail, const char *yes, const char *no, std::function<void()> on_yes,
         std::function<void()> on_no = nullptr);
bool asking();
void confirm_remove_station(int index);  // ask() "Remove this station?" (long press on a station row)

// Settings forms (CFG, clock setup): a row is a fixed-width label then a container for its controls.
lv_obj_t *form_row(lv_obj_t *parent, const char *name);
void segmented(lv_obj_t *parent, std::initializer_list<const char *> options, int current, void (*on_pick)(int));
void checkbox(lv_obj_t *parent, bool on, void (*changed)(bool));
void scrollbar(lv_obj_t *obj);  // makes obj a touch-scrollable (vertical) area with a fixed-size gold slider, shown while it overflows
// Sunken playlist-style list: rows are buttons (focusable by the encoder), 22 px high.
lv_obj_t *list(lv_obj_t *parent, int x, int y, int w, int h);
lv_obj_t *list_row(lv_obj_t *list, int number, const char *name, const char *meta, bool current, int height = 22);

// ------------------------------------------------------------------------------------------- navigation
enum class Page : uint8_t { Player, Weather, News, Clock, Story, PL, EQ, POD, CFG, Alarms, WiFi, Diag, About, Lyrics, Radar };

// Title bar: Wi-Fi and power mini icons, centered title between gold ridges, PL/EQ/POD/WTH/NEWS/CFG buttons (or a
// PLAYER button on the swipe cards).
lv_obj_t *titlebar(lv_obj_t *parent, const char *title, Page active);

void nav(Page to);        // title bar buttons, encoder long press
void apply_language();    // after settings.language changed: redraws the cards and the open menu
// settings::get(), copied again only when the settings changed. LVGL task only: for timers that run every second or
// faster (a full copy is a few dozen allocations: alarms, cities, feeds).
const settings::Settings &conf();
void back();              // close the current submenu (or keyboard) and return to the player
Page page();
void set_page(Page p);    // for screens that manage themselves (Wi-Fi setup)
void submenu_opened(lv_obj_t *scr, lv_group_t *group);  // binds the encoder, loads the screen
lv_obj_t *main_screen();

// ---------------------------------------------------------------------------------------------- screens
void player_build(lv_obj_t *tile);
enum class Control { Prev, Play, Pause, Stop, Next, Eject };  // Eject: the list what plays came from
void player_control(Control c);  // the Player's transport buttons (also the playlist's mini ones)
lv_obj_t *transport_button(lv_obj_t *parent, Control c, int w, int h);  // steel key with its pixel shape, wired to player_control()
constexpr int MINI_Y = 286;      // the mini player's strip, to the bottom of the screen
lv_obj_t *mini_player(lv_obj_t *tile);  // time, title and transport under the Weather, News and Clock cards
std::string time_text(uint32_t ms);  // "m:ss", "h:mm:ss"
void player_encoder(int steps, bool click, bool long_press);
void weather_build(lv_obj_t *tile);
void weather_encoder(int steps, bool click, bool long_press);
void weather_show_city(int index, bool anim);
void weather_rebuild();    // after a units change
int weather_city_count();
int weather_city();
void news_build(lv_obj_t *tile);
void news_encoder(int steps, bool click, bool long_press);
void news_rebuild();       // after the NEW marks setting changes
void news_tour_arrive();   // a screensaver Tour is about to show News: slides, from the headline after its last one
void show_tile(int column);  // 0 = player, 1 = weather, 2 = news, 3 = clock
void clock_build(lv_obj_t *tile);
void clock_rebuild();
void clock_encoder(int steps, bool click, bool long_press);
bool clock_ringing();
void clock_ring_encoder(int steps, bool click, bool long_press);
void clock_start_timer(int seconds, const std::string &text = {}, app::AlarmTone tone = app::AlarmTone::Classic);  // 0 cancels
int clock_timer_left();
void clock_sleep_now(bool chime = true);  // stop, save, deep sleep: wakes on a tap or the knob (a normal boot)               // seconds, -1 when no timer runs
lv_obj_t *clock_face(lv_obj_t *parent, int w, int h);  // the selected skin, live
lv_obj_t *clock_menu_open();
void wake_screensaver();
void screensaver_now();  // start the configured screensaver without waiting for the idle time
bool screensaver_on();
// PIN keypad on the top layer (pin_lock.cpp). pin_ask: checks settings.screen_pin, on_ok after the right one, on_cancel
// on X, 10 s without a touch, or the third wrong PIN in a row (then pin_blocked() for 10 s). pin_set: saves 4 new digits as the PIN and turns the lock on; on_done either way.
void pin_ask(std::function<void()> on_ok, std::function<void()> on_cancel);
void pin_set(std::function<void()> on_done);
bool pin_open();
bool pin_blocked();
void pin_close();
// Touch calibration on the top layer (touch_cal.cpp); ui::calibrate_touch() in ui.h opens it.
void touch_cal_open();
bool touch_cal_on();
void touch_cal_cancel();  // back to the calibration it had
lv_obj_t *computer_saver_open(settings::ComputerSaver kind);  // its own screen (savers.cpp); nullptr without memory
lv_obj_t *nasa_saver_open();  // the same screen, a NASA photo slideshow
lv_obj_t *art_saver_open(bool lyrics = false);   // the cover of what plays, with artist and song beside it (needs the network); lyrics: its words instead, when there are any and they can be in time
lv_obj_t *vu_saver_open();    // the Player's visualizer full screen, with what plays and the time
void screen_off();     // backlight off until a touch or the knob (the Player's LCD button)
// The words in time (lyrics.cpp): the line being sung, filling with color, two before it and three to come. In the Lyrics
// screen and the Lyrics screensaver.
struct Karaoke {
    static constexpr int H = 212;
    lv_obj_t *box = nullptr, *line[6] = {};  // line[2]: the current one
    uint32_t lit = 0, unlit = 0;
    int shown = -2, chars = -1;
    bool words = false;  // settings.lyrics_words
    std::shared_ptr<const lyrics::Text> text;  // held: by its address alone, the next song's looked the same when it got that address
    std::string rows;  // the current line, broken into rows
};
void karaoke_build(Karaoke &k, lv_obj_t *parent, int x, int y, int w, bool taps);  // taps: a line touched is the one being sung
void karaoke_colors(Karaoke &k, uint32_t lit, uint32_t unlit);
void karaoke_show(Karaoke &k, const lyrics::View &v);  // v.timed
struct LyricsColors {
    uint32_t bg, lit, unlit, artist, song;
    bool operator==(const LyricsColors &) const = default;
};
LyricsColors cover_colors(const LyricsColors &none);  // savers.cpp: from the cover of what plays, looked up when it changes; `none` until then
void radar_open();  // rain radar of the Weather card's current city (radar.cpp)
void radar_encoder(int steps, bool click, bool long_press);  // step through the frames, play / pause, back
bool radar_available();  // the current city has a location and Wi-Fi is up
void radar_forget();     // frees the pictures kept for the next time
lv_obj_t *lyrics_open();
void lyrics_encoder(int steps, bool click, bool long_press);  // volume, play / pause, back
lv_obj_t *cfg_open();
lv_obj_t *pl_open();
lv_obj_t *eq_open();
lv_obj_t *pod_open();
void pl_show_music();  // PL on the Music tab, in the folder playing
void pod_show_podcast(int subscription);  // PL > Podcasts: open POD on that show
lv_obj_t *diag_open();
lv_obj_t *about_open();  // CFG > ABOUT
enum class Logo : uint8_t { Small, Medium, Large };  // 46 px (Player), 110 px (About), 230 px (splash)
lv_obj_t *app_logo(lv_obj_t *parent, Logo size);
const uint8_t *inflate_psram(const uint8_t *z, size_t z_len, size_t out_len);  // a zlib asset into PSRAM, or nullptr    // the emblem; Medium and Large flicker now and then like lightning
void wifi_back();          // encoder long press inside the Wi-Fi setup
void input_init();           // encoder filter + idle screensaver

}  // namespace ui
