/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mfcc.hpp"

#include <float.h>
#include <math.h>
#include <string.h>

namespace ADI::dxrt {

namespace {

    constexpr float PI = 3.14159265358979F;
    constexpr float MEL_LOW_HZ = 20.0F;
    constexpr float MEL_HIGH_HZ = 4000.0F;

    float hz_to_mel(float hz)
    {
        return 1127.0F * logf(1.0F + hz / 700.0F);
    }

} // namespace

MicroNetMfcc::MicroNetMfcc()
{
    for (uint32_t i = 0; i < FRAME_LENGTH; i++) {
        m_window[i] = 0.5F - 0.5F * cosf(2.0F * PI * static_cast<float>(i) / FRAME_LENGTH);
    }
    for (uint32_t k = 0; k < FFT_SIZE / 2; k++) {
        const float angle = 2.0F * PI * static_cast<float>(k) / FFT_SIZE;
        m_cos[k] = cosf(angle);
        m_sin[k] = -sinf(angle);
    }
    for (uint32_t i = 0; i < NUM_BINS; i++) {
        m_bin_mel[i] = hz_to_mel(static_cast<float>(i * SAMPLE_RATE) / FFT_SIZE);
    }
    const float low = hz_to_mel(MEL_LOW_HZ);
    const float step = (hz_to_mel(MEL_HIGH_HZ) - low) / (NUM_BANDS + 1);
    for (uint32_t b = 0; b < NUM_BANDS + 2; b++) {
        m_band_mel[b] = low + static_cast<float>(b) * step;
    }
    const float norm = sqrtf(2.0F / NUM_BANDS);
    for (uint32_t k = 0; k < NUM_COEFFS; k++) {
        for (uint32_t n = 0; n < NUM_BANDS; n++) {
            m_dct[k][n] = norm
                * cosf((static_cast<float>(n) + 0.5F) * static_cast<float>(k) * PI / NUM_BANDS);
        }
    }
}

// In place on m_re/m_im, radix-2 decimation in time
void MicroNetMfcc::fft()
{
    for (uint32_t i = 1, j = 0; i < FFT_SIZE; i++) {
        uint32_t bit = FFT_SIZE >> 1;
        for (; (j & bit) != 0; bit >>= 1) {
            j ^= bit;
        }
        j |= bit;
        if (i < j) {
            const float re = m_re[i];
            const float im = m_im[i];
            m_re[i] = m_re[j];
            m_im[i] = m_im[j];
            m_re[j] = re;
            m_im[j] = im;
        }
    }
    for (uint32_t half = 1; half < FFT_SIZE; half <<= 1) {
        const uint32_t twiddle_step = FFT_SIZE / (2 * half);
        for (uint32_t start = 0; start < FFT_SIZE; start += 2 * half) {
            for (uint32_t j = 0; j < half; j++) {
                const float wr = m_cos[j * twiddle_step];
                const float wi = m_sin[j * twiddle_step];
                const uint32_t a = start + j;
                const uint32_t b = a + half;
                const float vr = m_re[b] * wr - m_im[b] * wi;
                const float vi = m_re[b] * wi + m_im[b] * wr;
                m_re[b] = m_re[a] - vr;
                m_im[b] = m_im[a] - vi;
                m_re[a] += vr;
                m_im[a] += vi;
            }
        }
    }
}

void MicroNetMfcc::compute(const float* frame, float* coeffs)
{
    for (uint32_t i = 0; i < FRAME_LENGTH; i++) {
        m_re[i] = frame[i] * m_window[i];
    }
    memset(&m_re[FRAME_LENGTH], 0, (FFT_SIZE - FRAME_LENGTH) * sizeof(float));
    memset(m_im, 0, sizeof(m_im));
    fft();

    float log_energy[NUM_BANDS];
    for (uint32_t b = 0; b < NUM_BANDS; b++) {
        const float left = m_band_mel[b];
        const float centre = m_band_mel[b + 1];
        const float right = m_band_mel[b + 2];
        // Starts above 0 so that silence logs to a finite value, as in Arm's kit
        float energy = FLT_MIN;
        for (uint32_t i = 0; i < NUM_BINS; i++) {
            const float mel = m_bin_mel[i];
            if (mel <= left || mel >= right) {
                continue;
            }
            const float weight =
                mel <= centre ? (mel - left) / (centre - left) : (right - mel) / (right - centre);
            energy += weight * sqrtf(m_re[i] * m_re[i] + m_im[i] * m_im[i]);
        }
        log_energy[b] = logf(energy);
    }

    for (uint32_t k = 0; k < NUM_COEFFS; k++) {
        float sum = 0.0F;
        for (uint32_t n = 0; n < NUM_BANDS; n++) {
            sum += m_dct[k][n] * log_energy[n];
        }
        coeffs[k] = sum;
    }
}

MicroNetMfccWindow::MicroNetMfccWindow()
{
    m_mfcc.compute(m_audio, m_silence); // still all zeros
    reset();
}

void MicroNetMfccWindow::reset()
{
    for (uint32_t f = 0; f < NUM_FRAMES; f++) {
        memcpy(m_ring[f], m_silence, sizeof(m_ring[f]));
        m_peaks[f] = 0.0F;
    }
    m_oldest = 0;
    m_audio_len = 0;
}

uint32_t MicroNetMfccWindow::add_samples(const float* samples, uint32_t count)
{
    uint32_t frames = 0;
    for (uint32_t i = 0; i < count; i++) {
        m_audio[m_audio_len++] = samples[i];
        if (m_audio_len < MicroNetMfcc::FRAME_LENGTH) {
            continue;
        }
        m_mfcc.compute(m_audio, m_ring[m_oldest]);
        float peak = 0.0F;
        for (const float sample : m_audio) {
            peak = fmaxf(peak, fabsf(sample));
        }
        m_peaks[m_oldest] = peak;
        m_oldest = (m_oldest + 1) % NUM_FRAMES;
        ++frames;
        m_audio_len -= MicroNetMfcc::FRAME_STRIDE;
        memmove(m_audio, &m_audio[MicroNetMfcc::FRAME_STRIDE], m_audio_len * sizeof(float));
    }
    return frames;
}

float MicroNetMfccWindow::peak() const
{
    float peak = 0.0F;
    for (const float frame_peak : m_peaks) {
        peak = fmaxf(peak, frame_peak);
    }
    return peak;
}

void MicroNetMfccWindow::get_input(int8_t* out, float scale, int32_t zero_point) const
{
    // sqrt(80): c0's DCT weights, sqrt(2 / 40) each, summed over the 40 bands
    constexpr float C0_PER_LOG_GAIN = 8.94427191F;
    const float c0_shift = C0_PER_LOG_GAIN * logf(TARGET_PEAK / fmaxf(peak(), MIN_PEAK));
    for (uint32_t f = 0; f < NUM_FRAMES; f++) {
        const float* frame = m_ring[(m_oldest + f) % NUM_FRAMES];
        for (uint32_t c = 0; c < NUM_COEFFS; c++) {
            const float x = c == 0 ? frame[c] + c0_shift : frame[c];
            const float q = roundf(x / scale + static_cast<float>(zero_point));
            out[f * NUM_COEFFS + c] = static_cast<int8_t>(fminf(fmaxf(q, -128.0F), 127.0F));
        }
    }
}

} // namespace ADI::dxrt
