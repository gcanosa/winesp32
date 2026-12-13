#pragma once
#include <cstddef>
#include <cstdint>

#include "app_config.h"
#include "esp_err.h"

namespace audio::output {

// Opens or retunes the I2S channel (and the ES8311 for the onboard output). Cheap when nothing changed.
esp_err_t start(app::AudioOutput output, uint32_t sample_rate);
// Blocks until the samples are queued for DMA, which paces the decoder in real time.
void write(const int16_t *stereo, size_t frames);
// The output in use has two speakers (external I2S); the onboard one is mono.
bool stereo();
// Nothing to play for now: switch the amp off (the DMA keeps sending zeros).
void idle();

}  // namespace audio::output
