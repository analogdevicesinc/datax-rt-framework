/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "moving_average_node.hpp"

#include "framework/test_entry.hpp"

using namespace ADI::dxrt;

static void fill_input(const RcBuffer& input, atl::Span<const float> samples, ChannelIndex ch = 0)
{
    ASSERT_EQ(input->elements_per_channel(), samples.size());
    auto channel = input->channel_begin<float>(ch);
    for (uint32_t i = 0; i < samples.size(); ++i) {
        channel[i] = samples[i];
    }
}

static void
check_output(MovingAverageNode& node, atl::Span<const float> expected, ChannelIndex ch = 0)
{
    auto input = node.get_input();
    auto output = node.get_output();
    ASSERT_TRUE(input->is_empty());
    ASSERT_TRUE(output->is_filled());
    ASSERT_TRUE(input->get_cfg() == output->get_cfg());
    ASSERT_EQ(output->elements_per_channel(), expected.size());
    auto samples = output->channel_begin<float>(ch);
    for (uint32_t i = 0; i < expected.size(); ++i) {
        ASSERT_EQ(samples[i], expected[i]);
    }
}

TEST_CASE(moving_average_two_sample_window)
{
    auto input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4));
    const float samples[] = {2, 4, 6, 8};
    fill_input(input, samples);
    MovingAverageNode node(0, "moving-average");
    const ParameterValue params[] = {{.name = "window-size", .value = "2"}};
    ASSERT_TRUE(node.configure(input, params));
    node.start();
    input->mark_filled();
    node.poll();
    const float expected[] = {1, 3, 5, 7};
    check_output(node, expected);

    node.get_output()->mark_empty();
    input->mark_filled();
    node.poll();
    const float continued[] = {5, 3, 5, 7};
    check_output(node, continued);
    node.stop();
}

TEST_CASE(moving_average_default_window_and_restart)
{
    auto input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4));
    const float samples[] = {2, 4, 6, 8};
    fill_input(input, samples);
    MovingAverageNode node(0, "moving-average");
    ASSERT_TRUE(node.configure(input, {}));
    ASSERT_TRUE(node.get_param("window-size", 0) == "4");
    ASSERT_EQ(node.get_params().size(), 1U);
    ASSERT_TRUE(node.get_params()[0].name == "window-size");
    ASSERT_TRUE(node.get_params()[0].shared == DynamicParameterType::PerNode);
    const float expected[] = {0.5f, 1.5f, 3, 5};
    for (uint32_t run = 0; run < 2; ++run) {
        node.start();
        input->mark_filled();
        node.poll();
        check_output(node, expected);
        node.stop();
        node.get_output()->mark_empty();
    }
}

TEST_CASE(moving_average_channel_layouts)
{
    const BufferConfig configs[] = {
        BufferConfig::interleaved<float>(4, 2),
        BufferConfig::deinterleaved<float>(4, 2),
    };
    for (const auto& config : configs) {
        auto input = atl::make_rc<Buffer>(config);
        const float left[] = {2, 4, 6, 8};
        const float right[] = {4, 8, 12, 16};
        fill_input(input, left, 0);
        fill_input(input, right, 1);
        MovingAverageNode node(0, "moving-average");
        const ParameterValue params[] = {{.name = "window-size", .value = "2"}};
        ASSERT_TRUE(node.configure(input, params));
        node.start();
        input->mark_filled();
        node.poll();
        const float expected_left[] = {1, 3, 5, 7};
        const float expected_right[] = {2, 6, 10, 14};
        check_output(node, expected_left, 0);
        check_output(node, expected_right, 1);
        node.stop();
    }
}

TEST_CASE(moving_average_backpressure)
{
    auto input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4));
    const float samples[] = {2, 4, 6, 8};
    fill_input(input, samples);
    MovingAverageNode node(0, "moving-average");
    const ParameterValue params[] = {{.name = "window-size", .value = "2"}};
    ASSERT_TRUE(node.configure(input, params));
    node.start();
    auto output = node.get_output();
    auto result = output->channel_begin<float>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        result[i] = -1;
    }

    node.poll();
    ASSERT_TRUE(input->is_empty());
    ASSERT_TRUE(output->is_empty());
    for (uint32_t i = 0; i < 4; ++i) {
        ASSERT_EQ(result[i], -1.0f);
    }

    input->mark_filled();
    output->mark_filled();
    node.poll();
    ASSERT_TRUE(input->is_filled());
    for (uint32_t i = 0; i < 4; ++i) {
        ASSERT_EQ(result[i], -1.0f);
        ASSERT_EQ(input->channel_begin<float>(0)[i], samples[i]);
    }

    output->mark_empty();
    node.poll();
    const float expected[] = {1, 3, 5, 7};
    check_output(node, expected);
    node.stop();
}

TEST_CASE(moving_average_window_changes_and_bounds)
{
    auto input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4));
    const float samples[] = {2, 4, 6, 8};
    fill_input(input, samples);
    MovingAverageNode node(0, "moving-average");
    ASSERT_TRUE(node.configure(input, {}));
    node.start();
    input->mark_filled();
    node.poll();

    node.set_param("window-size", "2", atl::None);
    node.get_output()->mark_empty();
    input->mark_filled();
    node.poll();
    const float two_sample[] = {1, 3, 5, 7};
    check_output(node, two_sample);

    node.set_param("window-size", "1", atl::None);
    node.get_output()->mark_empty();
    input->mark_filled();
    node.poll();
    check_output(node, samples);

    node.set_param("window-size", "1024", atl::None);
    ASSERT_TRUE(node.get_param("window-size", 0) == "1024");
    node.get_output()->mark_empty();
    input->mark_filled();
    node.poll();
    const float large_window[] = {2.0f / 1024, 6.0f / 1024, 12.0f / 1024, 20.0f / 1024};
    check_output(node, large_window);
    node.stop();
}

TEST_CASE(moving_average_rejects_invalid_parameters)
{
    auto input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4));
    const float samples[] = {2, 4, 6, 8};
    fill_input(input, samples);
    MovingAverageNode node(0, "moving-average");
    const ParameterValue params[] = {{.name = "window-size", .value = "2"}};
    ASSERT_TRUE(node.configure(input, params));
    node.start();
    input->mark_filled();
    node.poll();
    const atl::StringView invalid[] = {"0", "1025", "-1", "invalid", "2x", ""};
    for (auto value : invalid) {
        node.set_param("window-size", value, atl::None);
        ASSERT_TRUE(node.get_param("window-size", 0) == "2");
    }
    node.set_param("unknown", "4", atl::None);
    ASSERT_TRUE(node.get_param("window-size", 0) == "2");
    ASSERT_TRUE(node.get_param("unknown", 0).empty());
    node.get_output()->mark_empty();
    input->mark_filled();
    node.poll();
    const float continued[] = {5, 3, 5, 7};
    check_output(node, continued);
    node.stop();

    MovingAverageNode invalid_node(1, "invalid");
    const ParameterValue invalid_params[] = {{.name = "window-size", .value = "0"}};
    ASSERT_FALSE(invalid_node.configure(input, invalid_params));
    ASSERT_TRUE(invalid_node.get_output() == nullptr);
    const ParameterValue unknown_params[] = {{.name = "unknown", .value = "2"}};
    ASSERT_FALSE(invalid_node.configure(input, unknown_params));
}

TEST_CASE(moving_average_requires_float_input)
{
    MovingAverageNode node(0, "moving-average");
    ASSERT_FALSE(node.configure({}, {}));
    auto integers = atl::make_rc<Buffer>(BufferConfig::deinterleaved<int32_t>(4));
    ASSERT_FALSE(node.configure(integers, {}));
    auto doubles = atl::make_rc<Buffer>(BufferConfig::deinterleaved<double>(4));
    ASSERT_FALSE(node.configure(doubles, {}));
}
