/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifdef CONFIG_ALIF_PDM

#    include "alif/modules/zephyr/alif_pdm_node.hpp"

#    include <alif_pdm_dk_mic_coefs.h>
#    include <zephyr/audio/dmic.h>
#    include <zephyr/device.h>
#    include <zephyr/drivers/pdm/pdm_alif.h>

#    include "core/buffer.hpp"
#    include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(alif_pdm_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

namespace {

const device* const PDM = DEVICE_DT_GET(DT_NODELABEL(pdm));

constexpr uint8_t MAX_PDM_MODE = PDM_MODE_ULTRASOUND_96_SAMPLING_RATE;
constexpr float INT16_FULL_SCALE = 32768.0F;

// Alif's per-channel settings come in two sets (sdk-alif PDM app note): channels 1, 3, 4, 6 use
// the channel-4 set, channels 0, 2, 5, 7 the channel-5 set.
bool uses_ch4_set(uint8_t channel)
{
    return channel == 1 || channel == 3 || channel == 4 || channel == 6;
}

} // namespace

AlifPdmNode::AlifPdmNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

AlifPdmNode::~AlifPdmNode()
{
    trigger(false);
}

bool AlifPdmNode::parse_channels(atl::StringView value)
{
    uint32_t seen = 0;

    for (auto entry : atl::SplitIterator(value, ';')) {
        const atl::StringView token = entry.trim();
        if (token.empty()) {
            continue;
        }
        auto parsed = token.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t ch) { return ch < MAX_CHANNELS; }).get_or(false);
        if (!valid) {
            DXRT_LOG_ERR(
                "channels: '%.*s' is not a PDM channel 0-7",
                static_cast<int>(token.size()),
                token.data()
            );
            return false;
        }
        seen |= BIT(parsed.get_unsafe());
    }
    if (seen == 0) {
        DXRT_LOG_ERR("channels: no PDM channel given");
        return false;
    }

    // The driver delivers frames in ascending channel order, whatever order they were listed in
    m_num_channels = 0;
    for (uint8_t ch = 0; ch < MAX_CHANNELS; ++ch) {
        if ((seen & BIT(ch)) != 0U) {
            m_channels[m_num_channels++] = ch;
        }
    }
    return true;
}

void AlifPdmNode::configure_channel(uint8_t channel)
{
    const bool ch4_set = uses_ch4_set(channel);
    pdm_set_ch_phase(PDM, channel, ch4_set ? ALIF_DK_MIC_CH4_PHASE : ALIF_DK_MIC_CH5_PHASE);
    pdm_set_ch_gain(PDM, channel, ch4_set ? ALIF_DK_MIC_CH4_GAIN : ALIF_DK_MIC_CH5_GAIN);
    // Both channel sets use the same threshold
    pdm_set_peak_detect_th(PDM, channel, ALIF_DK_MIC_CH4_PEAK_DETECT_TH);
    pdm_set_peak_detect_itv(
        PDM, channel, ch4_set ? ALIF_DK_MIC_CH4_PEAK_DETECT_ITV : ALIF_DK_MIC_CH5_PEAK_DETECT_ITV
    );

    pdm_ch_config config{};
    config.ch_num = channel;
    const uint32_t* fir = ch4_set ? alif_dk_mic_ch4_fir : alif_dk_mic_ch5_fir;
    for (uint32_t i = 0; i < PDM_MAX_FIR_COEFFICIENT; ++i) {
        config.ch_fir_coef[i] = fir[i];
    }
    config.ch_iir_coef = ALIF_DK_MIC_IIR_COEF;
    pdm_channel_config(PDM, &config);
}

bool AlifPdmNode::configure_driver()
{
    // Interleaved int16 frames. k_mem_slab needs a 4-byte multiple, and padding won't do: the
    // driver fills blocks back to back from the stream, so it would shift every later block
    const uint64_t block_bytes = uint64_t{m_num_samples} * m_num_channels * sizeof(int16_t);
    if (block_bytes > UINT16_MAX || block_bytes % 4U != 0U) {
        DXRT_LOG_ERR(
            "num_samples %u x %u channels: needs an even product, at most 32767",
            static_cast<unsigned>(m_num_samples),
            m_num_channels
        );
        return false;
    }
    m_block_bytes = static_cast<uint32_t>(block_bytes);
    m_slab_storage.resize(m_block_bytes / sizeof(uint32_t) * NUM_DRIVER_BLOCKS);
    if (k_mem_slab_init(&m_slab, &m_slab_storage[0], m_block_bytes, NUM_DRIVER_BLOCKS) != 0) {
        DXRT_LOG_ERR("k_mem_slab_init failed");
        return false;
    }

    pcm_stream_cfg stream{};
    stream.pcm_width = 16;
    stream.block_size = static_cast<uint16_t>(m_block_bytes);
    stream.mem_slab = &m_slab;

    dmic_cfg config{};
    config.streams = &stream;
    config.channel.req_num_streams = 1;
    config.channel.req_num_chan = m_num_channels;
    // The Alif driver takes a plain channel bit mask, not a dmic_build_channel_map() value
    for (uint8_t i = 0; i < m_num_channels; ++i) {
        config.channel.req_chan_map_lo |= BIT(m_channels[i]);
    }

    if (const int rc = dmic_configure(PDM, &config); rc != 0) {
        DXRT_LOG_ERR("dmic_configure: %d", rc);
        return false;
    }
    for (uint8_t i = 0; i < m_num_channels; ++i) {
        configure_channel(m_channels[i]);
    }
    pdm_mode(PDM, m_mode);
    return true;
}

bool AlifPdmNode::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> params)
{
    if (!device_is_ready(PDM)) {
        DXRT_LOG_ERR("PDM device not ready: is the dxrt-alif-pdm snippet applied?");
        return false;
    }
    trigger(false);
    // The driver still owns the slab if it didn't stop
    if (m_running) {
        return false;
    }

    for (const auto& p : params) {
        set_param(p.name, p.value, p.channel);
    }
    if (!parse_channels(atl::StringView(m_channels_param))) {
        return false;
    }
    if (!configure_driver()) {
        return false;
    }

    m_output =
        atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(m_num_samples, m_num_channels));
    m_dropped_blocks = 0;

    DXRT_LOG_INF(
        "PDM channels %s, %u samples per block, mode %u",
        m_channels_param.c_str(),
        static_cast<unsigned>(m_num_samples),
        m_mode
    );
    return true;
}

void AlifPdmNode::trigger(bool run)
{
    if (run == m_running) {
        return;
    }
    const int rc = dmic_trigger(PDM, run ? DMIC_TRIGGER_START : DMIC_TRIGGER_STOP);
    if (rc != 0) {
        DXRT_LOG_ERR("dmic_trigger(%s): %d", run ? "START" : "STOP", rc);
        return;
    }
    m_running = run;
}

void AlifPdmNode::stop()
{
    trigger(false);
}

void AlifPdmNode::pause()
{
    trigger(false);
}

// The segment enters PAUSED after start(); capture runs from here (PAUSED -> RUNNING)
void AlifPdmNode::resume()
{
    trigger(true);
}

void AlifPdmNode::poll()
{
    if (!m_running || m_output == nullptr) {
        return;
    }

    void* block = nullptr;
    size_t size = 0;
    while (dmic_read(PDM, 0, &block, &size, 0) == 0) {
        if (m_output->is_filled()) {
            // Downstream is behind: drop the block rather than let the driver run out of them
            ++m_dropped_blocks;
            if ((m_dropped_blocks & (m_dropped_blocks - 1U)) == 0U) {
                DXRT_LOG_WRN(
                    "downstream full, %u blocks dropped", static_cast<unsigned>(m_dropped_blocks)
                );
            }
        } else {
            const auto* frames = static_cast<const int16_t*>(block);
            // Not m_num_samples: set_param() changes it before configure() resizes the blocks
            const uint32_t num_samples = m_output->elements_per_channel();
            for (uint8_t ch = 0; ch < m_num_channels; ++ch) {
                auto* out = m_output->channel_data<float>(ch);
                for (uint32_t i = 0; i < num_samples; ++i) {
                    out[i] = static_cast<float>(frames[i * m_num_channels + ch]) / INT16_FULL_SCALE;
                }
            }
            m_output->mark_filled();
        }
        k_mem_slab_free(&m_slab, block);
    }
}

atl::Span<const DynamicParameter> AlifPdmNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_CHANNELS},
        {.name = PARAM_NUM_SAMPLES},
        {.name = PARAM_MODE},
    };
    return params;
}

atl::String AlifPdmNode::get_param(atl::StringView name, ChannelIndex /*ch_index*/) const
{
    if (name == PARAM_CHANNELS) {
        return m_channels_param;
    }
    if (name == PARAM_NUM_SAMPLES) {
        return atl::String::from(m_num_samples);
    }
    if (name == PARAM_MODE) {
        return atl::String::from(static_cast<uint32_t>(m_mode));
    }
    return {};
}

void AlifPdmNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> /*ch_index*/
)
{
    // Takes effect on the next configure(): the driver's buffers and filters are set up there
    if (name == PARAM_CHANNELS) {
        m_channels_param = atl::String(value);
    } else if (name == PARAM_NUM_SAMPLES) {
        auto parsed = value.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t v) { return v > 0; }).get_or(false);
        if (valid) {
            m_num_samples = parsed.get_unsafe();
        } else {
            DXRT_LOG_ERR("num_samples must be > 0");
        }
    } else if (name == PARAM_MODE) {
        auto parsed = value.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t v) { return v <= MAX_PDM_MODE; }).get_or(false);
        if (valid) {
            m_mode = static_cast<uint8_t>(parsed.get_unsafe());
        } else {
            DXRT_LOG_ERR("mode must be 0-%u", MAX_PDM_MODE);
        }
    }
}

#endif
