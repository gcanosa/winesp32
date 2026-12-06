#pragma once
// Data files (stations, podcasts, resume positions; app::DATA_FILES) live on the SD card while one is in use, else on
// the LittleFS `storage` partition. Settings keep their own SD + NVS scheme (settings.h) but follow on_sd() too.
//
// The card is optional and can come and go:
// - In use: writes go to the card only (fast, no audio gaps). What was written is kept in RAM and copied to internal
//   flash while nothing plays, so internal flash always has a recent copy.
// - Ejected (eject()) or pulled out (a failed write, or the poll finds it gone): everything goes to internal flash
//   from RAM, and the device carries on from there. Nothing is lost.
// - Inserted (at boot, or found by the poll every app::STORAGE_POLL_S): the card that was last in use and still holds
//   the newest data is used again; otherwise question() asks whether to move the data onto it (use_sd()).
// Which side holds the newest data is kept in NVS ("data_home": the card's serial, or internal flash).

#include <cstdint>
#include <string>

namespace storage {

void init();          // after bsp::init() (the boot mount) and before settings::init(): LittleFS, and where data lives
void start(bool (*quiet)());  // after net::init(): the card poll; quiet() says nothing plays (internal writes allowed)
void flush();         // writes held back from internal flash while audio played, now (before a reboot)
bool on_sd();         // data (and settings.json) on the card; false: internal flash
bool card_unused();   // a card is in, not used for data (declined, or waiting for an answer)
std::string read(const char *name);                       // "" if missing
bool write(const char *name, const std::string &text);    // atomic: temp file, then rename
bool write_sd_only(const char *name, const std::string &text);  // settings.json, caches: nothing when not on_sd()

// Something to tell or ask the user (the UI polls this; take_question() clears it).
enum class Question { None, UseSd, Restart, Removed, Ejected };  // move data onto the card / it has newer data: restart / pulled out / eject done
Question take_question();
void use_sd();        // move the data onto the inserted card and use it (net task: post it)
void eject();         // everything to internal flash, the card unused: it can come out (net task: post it)

// Erase the card (Web Console, admin): data to internal flash first, then the card formatted, then offered back like a
// new card. Slow (up to a couple of minutes): net task, post it. While it runs the card is off limits (format_state).
enum class FormatState : uint8_t { Idle, Running, Done, Failed };  // Done / Failed fall back to Idle after a minute
FormatState format_state();
void format_sd();

}  // namespace storage
