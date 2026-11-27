/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "core/segment_input.hpp"

#include "framework/test_entry.hpp"

using namespace ADI::dxrt;

namespace {

const BufferConfig CFG = BufferConfig::deinterleaved<uint32_t>(4, 1);
const BufferConfig OTHER_CFG = BufferConfig::deinterleaved<uint32_t>(4, 2);

uint32_t& first_sample(Buffer& buffer)
{
    return *reinterpret_cast<uint32_t*>(buffer.data());
}

} // namespace

TEST_CASE(segment_input_starts_empty)
{
    SegmentInput input;
    Buffer working(CFG);

    ASSERT_TRUE(input.pending_config().is_none());
    ASSERT_FALSE(input.take(working));
}

TEST_CASE(segment_input_copies_raw_data)
{
    SegmentInput input;
    uint32_t data[] = {1, 2, 3, 4};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(data), nullptr);
    data[0] = 99; // the slot holds its own copy

    ASSERT_TRUE(input.pending_config() == atl::Some(CFG));
    Buffer working(CFG);
    ASSERT_TRUE(input.take(working));
    ASSERT_TRUE(working.is_filled());
    ASSERT_EQ(first_sample(working), 1U);
    ASSERT_TRUE(input.pending_config().is_none());
}

TEST_CASE(segment_input_swaps_producer_buffer)
{
    SegmentInput input;
    Buffer source(CFG);
    first_sample(source) = 7;
    source.mark_filled();
    const uint8_t* const storage = source.data();

    input.deliver(CFG, source.data(), &source);
    ASSERT_TRUE(source.data() != storage); // got the slot's storage back
    ASSERT_FALSE(source.is_filled());

    Buffer working(CFG);
    ASSERT_TRUE(input.take(working));
    ASSERT_TRUE(working.data() == storage); // no copy on the way in
    ASSERT_EQ(first_sample(working), 7U);
}

TEST_CASE(segment_input_copies_from_non_owning_source)
{
    SegmentInput input;
    uint32_t data[] = {5, 6, 7, 8};
    Buffer source(reinterpret_cast<uint8_t*>(data), CFG); // can't be swapped

    input.deliver(CFG, source.data(), &source);
    ASSERT_TRUE(source.data() == reinterpret_cast<uint8_t*>(data));

    Buffer working(CFG);
    ASSERT_TRUE(input.take(working));
    ASSERT_EQ(first_sample(working), 5U);
}

TEST_CASE(segment_input_newest_block_wins)
{
    SegmentInput input;
    uint32_t older[] = {1, 2, 3, 4};
    uint32_t newer[] = {10, 20, 30, 40};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(older), nullptr);
    input.deliver(CFG, reinterpret_cast<uint8_t*>(newer), nullptr);

    Buffer working(CFG);
    ASSERT_TRUE(input.take(working));
    ASSERT_EQ(first_sample(working), 10U);
}

TEST_CASE(segment_input_newer_config_replaces_slot)
{
    SegmentInput input;
    uint32_t older[] = {1, 2, 3, 4};
    uint32_t newer[] = {10, 20, 30, 40, 50, 60, 70, 80};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(older), nullptr);
    input.deliver(OTHER_CFG, reinterpret_cast<uint8_t*>(newer), nullptr);

    ASSERT_TRUE(input.pending_config() == atl::Some(OTHER_CFG));
}

TEST_CASE(segment_input_take_waits_for_empty_working)
{
    SegmentInput input;
    uint32_t data[] = {1, 2, 3, 4};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(data), nullptr);

    Buffer working(CFG);
    working.mark_filled();
    ASSERT_FALSE(input.take(working));
    ASSERT_TRUE(input.pending_config() == atl::Some(CFG)); // still pending

    working.mark_empty();
    ASSERT_TRUE(input.take(working));
}

TEST_CASE(segment_input_take_refuses_other_config)
{
    SegmentInput input;
    uint32_t data[] = {1, 2, 3, 4};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(data), nullptr);

    Buffer working(OTHER_CFG);
    ASSERT_FALSE(input.take(working));
    ASSERT_TRUE(input.pending_config() == atl::Some(CFG));
}

TEST_CASE(segment_input_drop_unless_keeps_matching_block)
{
    SegmentInput input;
    uint32_t data[] = {1, 2, 3, 4};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(data), nullptr);

    input.drop_unless(CFG, input.delivered());
    ASSERT_TRUE(input.pending_config() == atl::Some(CFG));

    input.drop_unless(OTHER_CFG, input.delivered());
    ASSERT_TRUE(input.pending_config().is_none());
}

// A block delivered after delivered() may be for a Configure not applied yet.
TEST_CASE(segment_input_drop_unless_keeps_block_delivered_since)
{
    SegmentInput input;
    const uint32_t delivered_by = input.delivered();
    uint32_t data[] = {1, 2, 3, 4};
    input.deliver(CFG, reinterpret_cast<uint8_t*>(data), nullptr);

    input.drop_unless(OTHER_CFG, delivered_by);
    ASSERT_TRUE(input.pending_config() == atl::Some(CFG));
}
