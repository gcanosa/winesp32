// Host check for the settings JSON codec. Run from the repo root (after one `idf.py build` fetched cJSON):
//   cc -c managed_components/espressif__cjson/cJSON/cJSON.c -o /tmp/cJSON.o && \
//   c++ -std=c++20 -Wall -Wextra -Iinclude -Icomponents/app_core/include -Imanaged_components/espressif__cjson/cJSON \
//       components/app_core/test/settings_json_test.cpp components/app_core/settings_json.cpp /tmp/cJSON.o \
//       -o /tmp/settings_json_test && /tmp/settings_json_test
#include <cassert>
#include <cstdio>

#include "settings.h"

int main()
{
    using namespace settings;
    const Settings d;
    assert(from_json(nullptr) == d);
    assert(from_json("not json {") == d);
    assert(from_json("[1,2]") == d);

    Settings s;
    s.volume = 33;
    s.fahrenheit = true;
    s.audio_output = app::AudioOutput::ExternalI2S;
    s.encoder_dial = EncoderDial::Station;
    s.cities = {{"London", "GB", 51.5072, -0.1276}, {"Tokyo", "JP", 35.6895, 139.6917}};
    s.podcast_index_key = "key \"with\" quotes";
    assert(from_json(to_json(s).c_str()) == s);

    // Out-of-range values clamp, extra cities are dropped, unknown enum names and keys are ignored.
    const Settings c = from_json(R"({"volume": 250, "brightness": -3, "audio_output": "bogus", "unknown": 1,
        "cities": [{"name": "a"}, {"name": ""}, {"name": "b", "lat": 123}, {"name": "c"}, {"name": "d"}, {"name": "e"}]})");
    assert(c.volume == app::MAX_VOLUME && c.brightness == 5 && c.audio_output == d.audio_output);
    assert(c.cities.size() == 4 && c.cities[1].name == "b" && c.cities[1].lat == 90 && c.cities[3].name == "d");

    std::puts("settings_json: OK");
}
