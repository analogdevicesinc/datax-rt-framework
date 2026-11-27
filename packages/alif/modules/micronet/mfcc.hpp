/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

namespace ADI::dxrt {

// The MFCC front end of Arm's MicroNet keyword spotters (ML-Zoo), matching Arm's ML embedded
// evaluation kit: 40 ms Hann frames every 20 ms, 1024-point FFT, 40 HTK mel bands over 20-4000 Hz
// of the magnitude spectrum, log, then the first 10 DCT-II coefficients.
class MicroNetMfcc
{
public:
    static constexpr uint32_t SAMPLE_RATE = 16000;
    static constexpr uint32_t FRAME_LENGTH = 640;
    static constexpr uint32_t FRAME_STRIDE = 320;
    static constexpr uint32_t NUM_COEFFS = 10;

    MicroNetMfcc();

    // frame: FRAME_LENGTH samples in [-1, 1]
    void compute(const float* frame, float* coeffs);

private:
    static constexpr uint32_t FFT_SIZE = 1024;
    static constexpr uint32_t NUM_BANDS = 40;
    // 4 kHz is bin 256, the top band's edge
    static constexpr uint32_t NUM_BINS = FFT_SIZE / 4 + 1;

    void fft();

    float m_window[FRAME_LENGTH]{};
    float m_cos[FFT_SIZE / 2]{};
    float m_sin[FFT_SIZE / 2]{};
    float m_bin_mel[NUM_BINS]{};
    // Band b spans m_band_mel[b] to m_band_mel[b + 2], peaking at m_band_mel[b + 1]
    float m_band_mel[NUM_BANDS + 2]{};
    float m_dct[NUM_COEFFS][NUM_BANDS]{};
    float m_re[FFT_SIZE]{};
    float m_im[FFT_SIZE]{};
};

// The model input over a stream: the last 49 MFCC frames (1 s), starting from silence.
//
// The models expect a normal speaking level and read quiet speech as _unknown_, so get_input()
// normalises the window's peak to TARGET_PEAK. A gain only shifts c0, by sqrt(80) * ln(gain).
class MicroNetMfccWindow
{
public:
    static constexpr uint32_t NUM_FRAMES = 49;
    static constexpr uint32_t NUM_COEFFS = MicroNetMfcc::NUM_COEFFS;
    static constexpr uint32_t INPUT_ELEMENTS = NUM_FRAMES * NUM_COEFFS;

    MicroNetMfccWindow();

    void reset();

    // Returns how many frames the samples completed
    uint32_t add_samples(const float* samples, uint32_t count);

    // Largest sample magnitude in the window, before normalisation
    [[nodiscard]] float peak() const;

    // Oldest frame first, quantised for the int8 input tensor
    void get_input(int8_t* out, float scale, int32_t zero_point) const;

private:
    static constexpr float TARGET_PEAK = 0.5F;
    // -80 dBFS: quieter windows get the same gain as this
    static constexpr float MIN_PEAK = 1e-4F;

    MicroNetMfcc m_mfcc;
    float m_audio[MicroNetMfcc::FRAME_LENGTH]{};
    uint32_t m_audio_len{0};
    float m_silence[NUM_COEFFS]{};
    float m_ring[NUM_FRAMES][NUM_COEFFS]{};
    float m_peaks[NUM_FRAMES]{};
    uint32_t m_oldest{0};
};

} // namespace ADI::dxrt
