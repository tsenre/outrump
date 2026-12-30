// SPDX-License-Identifier: GPL-3.0-or-later
// Audio output (waveOut at 48 kHz) on its own thread, with a fine speed adjustment so it never runs dry.
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
struct Altavoz {
    bool abre(bool mudo); void cierra();
    void mete(const std::vector<int16_t>& s, double frec);     // stereo
    float volumen = 1; int cortes = 0, cola = 0;                // measurements
    std::vector<int16_t>* copia = nullptr;                      // tests: what is sent to the sound card
};
