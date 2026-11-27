/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(validator_node_test, DXRT_LOG_LEVEL);

#include <biquad_node.hpp>
#include <buffer.hpp>
#include <counter_node.hpp>
#include <gain_node.hpp>
#include <sinewave_node.hpp>

#include "framework/test_entry.hpp"
#include "validator_node.hpp"
#include "validators/buffer_integrity_validator.hpp"
#include "validators/data_comparison_validator.hpp"
#include "validators/gain_validator.hpp"
#include "validators/sinewave_validator.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// Terminal mode: Counter -> ValidatorNode(TERMINAL)
// =============================================================================

TEST_CASE(validator_node_terminal_mode)
{
    CounterNode<float> counter(1, "test_counter");
    counter.set_param("min_value", "0.0", atl::None);
    counter.set_param("max_value", "100.0", atl::None);
    counter.set_param("num_samples", "64", atl::None);

    ValidatorNode vnode(
        2, "test_terminal", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DETAILED
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 100.0f));

    // Configure chain
    counter.configure(nullptr, {});
    vnode.configure(counter.get_output(), {});

    // Run
    counter.poll();
    vnode.poll();

    ASSERT_TRUE(vnode.all_tests_passed());
    ASSERT_EQ(vnode.get_results().total_count(), 1U);
    ASSERT_EQ(vnode.get_results().passed_count(), 1U);
    ASSERT_EQ(vnode.get_results().failed_count(), 0U);
}

// =============================================================================
// Passthrough mode: Counter -> ValidatorNode(PASSTHROUGH) -> GainNode ->
// ValidatorNode(TERMINAL)
// =============================================================================

TEST_CASE(validator_node_passthrough_mode)
{
    CounterNode<float> counter(1, "test_counter");
    counter.set_param("min_value", "0.0", atl::None);
    counter.set_param("max_value", "10.0", atl::None);
    counter.set_param("num_samples", "32", atl::None);

    ValidatorNode passthrough(
        2, "test_passthrough", ValidatorNode::Mode::PASSTHROUGH, ValidatorNode::ReportLevel::SUMMARY
    );
    passthrough.add_validator(atl::make_unique<BufferIntegrityValidator>(0.0f, 10.3f));

    GainNode gain(3, "test_gain");
    gain.set_param("scale_linear", "2.0", atl::None);

    ValidatorNode terminal(
        4, "test_final", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DETAILED
    );
    terminal.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 21.0f));

    // Configure chain
    counter.configure(nullptr, {});
    passthrough.configure(counter.get_output(), {});
    gain.configure(passthrough.get_output(), {});
    terminal.configure(gain.get_output(), {});

    // Passthrough should produce output
    ASSERT_NE(passthrough.get_output(), nullptr);

    // Run chain
    counter.poll();
    passthrough.poll();
    gain.poll();
    terminal.poll();

    ASSERT_TRUE(passthrough.all_tests_passed());
    ASSERT_TRUE(terminal.all_tests_passed());
}

// =============================================================================
// Validator detects out-of-range values
// =============================================================================

TEST_CASE(validator_node_failure_detection)
{
    auto buf_cfg = BufferConfig::deinterleaved<float>(8, 1);
    auto buffer = atl::make_rc<Buffer>(buf_cfg);

    // Fill with values that exceed the validator range
    auto* data = buffer->channel_data<float>(0);
    for (uint32_t i = 0; i < 8; ++i) {
        data[i] = 100.0f + static_cast<float>(i);
    }
    buffer->mark_filled();

    ValidatorNode vnode(
        1, "test_fail", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DEBUG
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 1.0f));

    vnode.configure(buffer, {});
    vnode.poll();

    ASSERT_FALSE(vnode.all_tests_passed());
    ASSERT_EQ(vnode.get_results().failed_count(), 1U);

    const auto& results = vnode.get_results().get_all_results();
    ASSERT_FALSE(results[0].passed);
}

// =============================================================================
// Multiple validators on single ValidatorNode
// =============================================================================

TEST_CASE(validator_node_multiple_validators)
{
    CounterNode<float> counter(1, "test_counter");
    counter.set_param("min_value", "0.0", atl::None);
    counter.set_param("max_value", "5.0", atl::None);
    counter.set_param("num_samples", "16", atl::None);

    ValidatorNode vnode(
        2, "test_multi", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DETAILED
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 6.0f));
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-100.0f, 100.0f));

    counter.configure(nullptr, {});
    vnode.configure(counter.get_output(), {});

    counter.poll();
    vnode.poll();

    ASSERT_TRUE(vnode.all_tests_passed());
    ASSERT_EQ(vnode.get_results().total_count(), 2U);
    ASSERT_EQ(vnode.get_results().passed_count(), 2U);
}

// =============================================================================
// Clear validators and re-validate
// =============================================================================

TEST_CASE(validator_node_clear_validators)
{
    auto buf_cfg = BufferConfig::deinterleaved<float>(4, 1);
    auto buffer = atl::make_rc<Buffer>(buf_cfg);
    auto* data = buffer->channel_data<float>(0);
    data[0] = 0.5f;
    data[1] = 0.6f;
    data[2] = 0.7f;
    data[3] = 0.8f;
    buffer->mark_filled();

    ValidatorNode vnode(
        1, "test_clear", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::SUMMARY
    );

    // First: validator that will fail (range too tight)
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(0.0f, 0.1f));
    vnode.configure(buffer, {});
    vnode.poll();
    ASSERT_FALSE(vnode.all_tests_passed());

    // Clear and add a passing validator
    vnode.clear_validators();
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(0.0f, 1.0f));

    // Re-fill the buffer (poll consumed it)
    buffer = atl::make_rc<Buffer>(buf_cfg);
    data = buffer->channel_data<float>(0);
    data[0] = 0.5f;
    data[1] = 0.6f;
    data[2] = 0.7f;
    data[3] = 0.8f;
    buffer->mark_filled();
    vnode.configure(buffer, {});

    vnode.poll();
    ASSERT_TRUE(vnode.all_tests_passed());
}

// =============================================================================
// SineWaveNode -> ValidatorNode: basic sine wave generation
// =============================================================================

TEST_CASE(sinewave_basic)
{
    SineWaveNode<float> sine(1, "sine_1khz");
    sine.set_param("frequency", "1000.0", atl::None);
    sine.set_param("amplitude", "0.8", atl::None);
    sine.set_param("sample_rate", "48000.0", atl::None);
    sine.set_param("num_samples", "1024", atl::None);
    sine.set_param("num_channels", "1", atl::None);

    ValidatorNode vnode(
        2, "validate_sine", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DETAILED
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 1.0f));
    vnode.add_validator(atl::make_unique<SineWaveValidator>(1000.0f, 48000.0f, 2.0f));

    sine.configure(nullptr, {});
    vnode.configure(sine.get_output(), {});

    sine.poll();
    vnode.poll();

    ASSERT_TRUE(vnode.all_tests_passed());
}

// =============================================================================
// SineWaveNode multichannel
// =============================================================================

TEST_CASE(sinewave_multichannel)
{
    SineWaveNode<float> sine(1, "sine_2ch");
    sine.set_param("frequency", "500.0", atl::None);
    sine.set_param("amplitude", "0.5", atl::None);
    sine.set_param("sample_rate", "48000.0", atl::None);
    sine.set_param("num_samples", "512", atl::None);
    sine.set_param("num_channels", "2", atl::None);

    ValidatorNode vnode(
        2, "validate_sine_2ch", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::DETAILED
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 1.0f));
    vnode.add_validator(atl::make_unique<SineWaveValidator>(470.0f, 48000.0f, 2.0f));

    sine.configure(nullptr, {});
    vnode.configure(sine.get_output(), {});

    ASSERT_EQ(sine.get_output()->channels(), 2U);

    sine.poll();
    vnode.poll();

    ASSERT_TRUE(vnode.all_tests_passed());
}

// =============================================================================
// Edge case: multiple polls clear previous results
// =============================================================================
TEST_CASE(validator_node_multiple_polls)
{
    CounterNode<float> counter(1, "counter");
    counter.set_param("min_value", "0.0", atl::None);
    counter.set_param("max_value", "10.0", atl::None);
    counter.set_param("num_samples", "16", atl::None);

    ValidatorNode vnode(
        2, "multi_poll", ValidatorNode::Mode::TERMINAL, ValidatorNode::ReportLevel::SUMMARY
    );
    vnode.add_validator(atl::make_unique<BufferIntegrityValidator>(-1.0f, 11.0f));

    counter.configure(nullptr, {});
    vnode.configure(counter.get_output(), {});

    // First poll
    counter.poll();
    vnode.poll();
    ASSERT_TRUE(vnode.all_tests_passed());
    ASSERT_EQ(vnode.get_results().total_count(), 1U);

    // Second poll — results should be fresh, not accumulated
    counter.poll();
    vnode.poll();
    ASSERT_TRUE(vnode.all_tests_passed());
    ASSERT_EQ(vnode.get_results().total_count(), 1U);
}
