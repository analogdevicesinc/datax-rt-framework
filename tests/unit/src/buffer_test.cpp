/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/buffer.hpp"

#include <stdio.h>
#include <string.h>

#include "core/thread.hpp"
#include "framework/test_entry.hpp"
#include "framework/test_utilities.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// Test Helpers
// =============================================================================

namespace {

// Config factory helper
template<typename T>
BufferConfig make_cfg(uint32_t elements, uint32_t channels, BufferLayout layout)
{
    if (layout == BufferLayout::Interleaved) {
        return BufferConfig::interleaved<T>(elements, channels);
    }
    return BufferConfig::deinterleaved<T>(elements, channels);
}

// Fill buffer with pattern: channel * 100 + element_index
template<typename T>
void fill_pattern(Buffer& buf)
{
    for (uint32_t ch = 0; ch < buf.channels(); ch++) {
        auto it = buf.channel_begin<T>(ch);
        for (uint32_t i = 0; i < buf.elements_per_channel(); i++) {
            it[i] = static_cast<T>(ch * 100 + i);
        }
    }
}

// Verify buffer has pattern: channel * 100 + element_index
template<typename T>
void verify_pattern(Buffer& buf)
{
    for (uint32_t ch = 0; ch < buf.channels(); ch++) {
        auto it = buf.channel_begin<T>(ch);
        for (uint32_t i = 0; i < buf.elements_per_channel(); i++) {
            ASSERT_EQ(it[i], static_cast<T>(ch * 100 + i));
        }
    }
}

// Run test logic for both layouts
template<typename TestFn>
void for_each_layout(TestFn fn)
{
    fn(BufferLayout::Interleaved);
    fn(BufferLayout::Deinterleaved);
}

} // anonymous namespace

// =============================================================================
// BufferConfig Tests
// =============================================================================

TEST_CASE(buffer_config)
{
    // Test deinterleaved factory
    auto deint_cfg = BufferConfig::deinterleaved<float>(256, 4);
    ASSERT_EQ(deint_cfg.elements_per_channel, 256U);
    ASSERT_EQ(deint_cfg.element_size, sizeof(float));
    ASSERT_EQ(deint_cfg.channels_count, 4U);
    ASSERT_EQ(deint_cfg.layout, BufferLayout::Deinterleaved);

    // Test interleaved factory
    auto int_cfg = BufferConfig::interleaved<int32_t>(128, 2);
    ASSERT_EQ(int_cfg.elements_per_channel, 128U);
    ASSERT_EQ(int_cfg.layout, BufferLayout::Interleaved);

    // Test total_size calculation
    ASSERT_EQ(int_cfg.total_size(), 128U * sizeof(int32_t) * 2U);

    // Test default layout is Deinterleaved
    BufferConfig default_cfg{};
    ASSERT_EQ(default_cfg.layout, BufferLayout::Deinterleaved);
}

// =============================================================================
// Buffer Construction Tests
// =============================================================================

TEST_CASE(buffer_construction)
{
    // Default constructor
    {
        Buffer buf;
        ASSERT_NULL(buf.data());
        ASSERT_EQ(buf.size(), 0U);
        ASSERT_FALSE(buf.data() != nullptr);
    }

    // Config constructor
    {
        auto cfg = make_cfg<float>(64, 2, BufferLayout::Deinterleaved);
        Buffer buf(cfg);
        ASSERT_NOT_NULL(buf.data());
        ASSERT_EQ(buf.size(), 64U * sizeof(float) * 2U);
        ASSERT_EQ(buf.elements(), 128U);
        ASSERT_EQ(buf.elements_per_channel(), 64U);
        ASSERT_EQ(buf.channels(), 2U);
        ASSERT_TRUE(buf.data() != nullptr);
    }

    // External pointer constructor
    {
        uint8_t external_data[256] = {};
        auto cfg = make_cfg<float>(64, 1, BufferLayout::Deinterleaved);
        Buffer buf(external_data, cfg);
        ASSERT_EQ(buf.data(), external_data);
        ASSERT_EQ(buf.size(), 64U * sizeof(float));
    }
}

// =============================================================================
// Move Semantics Tests
// =============================================================================

TEST_CASE(buffer_move_semantics)
{
    auto cfg = make_cfg<int32_t>(32, 2, BufferLayout::Deinterleaved);

    // Move constructor
    {
        Buffer original(cfg);
        uint8_t* original_data = original.data();
        Buffer moved(static_cast<Buffer&&>(original));
        ASSERT_EQ(moved.data(), original_data);
        ASSERT_EQ(moved.elements_per_channel(), 32U);
        ASSERT_NULL(original.data());
    }

    // Move assignment
    {
        Buffer buf1(cfg);
        Buffer buf2(make_cfg<float>(64, 4, BufferLayout::Interleaved));
        uint8_t* buf2_data = buf2.data();
        buf1 = static_cast<Buffer&&>(buf2);
        ASSERT_EQ(buf1.data(), buf2_data);
        ASSERT_EQ(buf1.channels(), 4U);
        ASSERT_NULL(buf2.data());
    }

    // Self-assignment
    {
        Buffer buf(cfg);
        uint8_t* original_data = buf.data();
        auto* buf_ptr = &buf;
        buf = static_cast<Buffer&&>(*buf_ptr);
        ASSERT_EQ(buf.data(), original_data);
    }
}

// =============================================================================
// Buffer Layout, Stride and Offset Tests
// =============================================================================

TEST_CASE(buffer_layout_stride_offset)
{
    for_each_layout([](BufferLayout layout) {
        auto cfg = make_cfg<float>(100, 4, layout);
        Buffer buf(cfg);

        ASSERT_EQ(buf.layout(), layout);
        ASSERT_EQ(buf.channel_offset(0), 0U);

        if (layout == BufferLayout::Interleaved) {
            ASSERT_EQ(buf.channel_stride(), 4U * sizeof(float));
            ASSERT_EQ(buf.channel_offset(1), sizeof(float));
            ASSERT_EQ(buf.channel_offset(2), 2U * sizeof(float));
            ASSERT_EQ(buf.channel_offset(3), 3U * sizeof(float));
        } else {
            ASSERT_EQ(buf.channel_stride(), sizeof(float));
            ASSERT_EQ(buf.channel_offset(1), 100U * sizeof(float));
            ASSERT_EQ(buf.channel_offset(2), 200U * sizeof(float));
            ASSERT_EQ(buf.channel_offset(3), 300U * sizeof(float));
        }
    });
}

// =============================================================================
// Channel Iterator and View Tests
// =============================================================================

TEST_CASE(buffer_channel_access)
{
    // Write/read via iterators for both layouts
    for_each_layout([](BufferLayout layout) {
        auto cfg = make_cfg<int32_t>(3, 2, layout);
        Buffer buf(cfg);

        auto ch0 = buf.channel_begin<int32_t>(0);
        auto ch1 = buf.channel_begin<int32_t>(1);
        ch0[0] = 10;
        ch0[1] = 20;
        ch0[2] = 30;
        ch1[0] = 100;
        ch1[1] = 200;
        ch1[2] = 300;

        // Verify raw memory layout differs per layout
        auto* raw = reinterpret_cast<int32_t*>(buf.data());
        if (layout == BufferLayout::Interleaved) {
            ASSERT_EQ(raw[0], 10);
            ASSERT_EQ(raw[1], 100);
            ASSERT_EQ(raw[2], 20);
            ASSERT_EQ(raw[3], 200);
        } else {
            ASSERT_EQ(raw[0], 10);
            ASSERT_EQ(raw[1], 20);
            ASSERT_EQ(raw[2], 30);
            ASSERT_EQ(raw[3], 100);
        }
    });

    // Test begin/end iteration count
    {
        Buffer buf(make_cfg<float>(5, 2, BufferLayout::Interleaved));
        size_t count = 0;
        for (auto it = buf.channel_begin<float>(0); it != buf.channel_end<float>(0); ++it) {
            count++;
        }
        ASSERT_EQ(count, 5U);
    }
}

// =============================================================================
// channel_data Tests
// =============================================================================

TEST_CASE(buffer_channel_data)
{
    // Interleaved returns null
    {
        auto cfg = make_cfg<float>(10, 2, BufferLayout::Interleaved);
        Buffer buf(cfg);
        ASSERT_NULL(buf.channel_data<float>(0));
        ASSERT_NULL(buf.channel_data<float>(1));
    }

    // Deinterleaved returns valid pointers at correct offsets
    {
        auto cfg = make_cfg<int32_t>(5, 3, BufferLayout::Deinterleaved);
        Buffer buf(cfg);

        ASSERT_NOT_NULL(buf.channel_data<int32_t>(0));
        ASSERT_EQ(buf.channel_data<int32_t>(0), reinterpret_cast<int32_t*>(buf.data()));
        ASSERT_EQ(
            buf.channel_data<int32_t>(1),
            reinterpret_cast<int32_t*>(buf.data() + buf.get_cfg().channel_size())
        );

        // Write via channel_data, verify via iterators
        for (uint32_t ch = 0; ch < 3; ch++) {
            auto* ptr = buf.channel_data<int32_t>(ch);
            for (uint32_t i = 0; i < 5; i++) {
                ptr[i] = static_cast<int32_t>(ch * 100 + i);
            }
        }
        verify_pattern<int32_t>(buf);
    }
}

// =============================================================================
// Buffer State and Allocation Tests
// =============================================================================

TEST_CASE(buffer_state_and_allocation)
{
    Buffer buf;
    ASSERT_FALSE(buf.data() != nullptr);

    // Allocation
    buf.realloc(BufferConfig::deinterleaved<int32_t>(50, 2));
    ASSERT_TRUE(buf.data() != nullptr);
    ASSERT_EQ(buf.size(), 50U * sizeof(int32_t) * 2U);

    // Realloc to different config
    buf.realloc(BufferConfig::interleaved<float>(20, 4));
    ASSERT_EQ(buf.elements_per_channel(), 20U);
    ASSERT_EQ(buf.layout(), BufferLayout::Interleaved);

    // Filled/Empty state
    ASSERT_TRUE(buf.is_empty());
    buf.mark_filled();
    ASSERT_TRUE(buf.is_filled());
    ASSERT_FALSE(buf.is_empty());
    buf.mark_empty();
    ASSERT_TRUE(buf.is_empty());

    // Move-assign to release memory
    buf = Buffer{};
    ASSERT_NULL(buf.data());
}

// =============================================================================
// Iterator Operations Tests
// =============================================================================

TEST_CASE(buffer_channel_iterator_operations)
{
    // Random access and post-increment
    {
        Buffer buf(make_cfg<int32_t>(10, 2, BufferLayout::Interleaved));
        auto it = buf.channel_begin<int32_t>(0);
        for (size_t i = 0; i < 10; i++) {
            it[i] = static_cast<int32_t>(i * i);
        }
        for (size_t i = 0; i < 10; i++) {
            ASSERT_EQ(it[i], static_cast<int32_t>(i * i));
        }
        it = buf.channel_begin<int32_t>(0);
        auto old = it++;
        ASSERT_EQ(*old, 0);
        ASSERT_EQ(*it, 1);
    }

    // Arrow operator
    {
        Buffer buf(BufferConfig::deinterleaved<Point>(4, 2));
        auto it = buf.channel_begin<Point>(0);
        it[0] = Point{.x = 1, .y = 2};
        it[1] = Point{.x = 3, .y = 4};
        it = buf.channel_begin<Point>(0);
        ASSERT_EQ(it->x, 1);
        ASSERT_EQ(it->sum(), 3);
        ++it;
        ASSERT_EQ(it->x, 3);
        ASSERT_EQ(it->sum(), 7);
    }
}

// =============================================================================
// Fill Tests
// =============================================================================

TEST_CASE(buffer_fill_from)
{
    // Fill from buffer
    {
        auto cfg = BufferConfig::deinterleaved<int32_t>(10, 2);
        Buffer src(cfg);
        Buffer dst(cfg);
        fill_pattern<int32_t>(src);
        dst.fill_from(src);
        verify_pattern<int32_t>(dst);
    }
}

// =============================================================================
// Layout Conversion Tests
// =============================================================================

TEST_CASE(buffer_layout_conversion)
{
    // Test interleaved -> deinterleaved
    {
        auto src_cfg = make_cfg<int32_t>(3, 2, BufferLayout::Interleaved);
        auto dst_cfg = make_cfg<int32_t>(3, 2, BufferLayout::Interleaved);
        Buffer src(src_cfg);
        Buffer dst(dst_cfg);

        auto ch0 = src.channel_begin<int32_t>(0);
        auto ch1 = src.channel_begin<int32_t>(1);
        ch0[0] = 10;
        ch0[1] = 20;
        ch0[2] = 30;
        ch1[0] = 100;
        ch1[1] = 200;
        ch1[2] = 300;

        src.to_deinterleaved(dst);
        ASSERT_EQ(dst.layout(), BufferLayout::Deinterleaved);

        // Verify raw memory is deinterleaved
        auto* raw = reinterpret_cast<int32_t*>(dst.data());
        ASSERT_EQ(raw[0], 10);
        ASSERT_EQ(raw[1], 20);
        ASSERT_EQ(raw[2], 30);
        ASSERT_EQ(raw[3], 100);
        ASSERT_EQ(raw[4], 200);
        ASSERT_EQ(raw[5], 300);
    }

    // Test deinterleaved -> interleaved
    {
        auto src_cfg = make_cfg<int32_t>(3, 2, BufferLayout::Deinterleaved);
        auto dst_cfg = make_cfg<int32_t>(3, 2, BufferLayout::Deinterleaved);
        Buffer src(src_cfg);
        Buffer dst(dst_cfg);

        auto* src_ch0 = src.channel_data<int32_t>(0);
        auto* src_ch1 = src.channel_data<int32_t>(1);
        src_ch0[0] = 10;
        src_ch0[1] = 20;
        src_ch0[2] = 30;
        src_ch1[0] = 100;
        src_ch1[1] = 200;
        src_ch1[2] = 300;

        src.to_interleaved(dst);
        ASSERT_EQ(dst.layout(), BufferLayout::Interleaved);

        // Verify raw memory is interleaved
        auto* raw = reinterpret_cast<int32_t*>(dst.data());
        ASSERT_EQ(raw[0], 10);
        ASSERT_EQ(raw[1], 100);
        ASSERT_EQ(raw[2], 20);
        ASSERT_EQ(raw[3], 200);
        ASSERT_EQ(raw[4], 30);
        ASSERT_EQ(raw[5], 300);
    }

    // Test same-layout copy (both directions)
    for_each_layout([](BufferLayout layout) {
        auto cfg = make_cfg<int32_t>(4, 2, layout);
        Buffer src(cfg);
        Buffer dst(cfg);

        fill_pattern<int32_t>(src);
        if (layout == BufferLayout::Deinterleaved) {
            src.to_deinterleaved(dst);
        } else {
            src.to_interleaved(dst);
        }
        ASSERT_EQ(dst.layout(), layout);
        verify_pattern<int32_t>(dst);
    });

    // Roundtrip: interleaved -> deinterleaved -> interleaved
    {
        auto cfg = make_cfg<int32_t>(5, 3, BufferLayout::Interleaved);
        Buffer original(cfg), deinterleaved(cfg), final_buf(cfg);
        fill_pattern<int32_t>(original);
        original.to_deinterleaved(deinterleaved);
        deinterleaved.to_interleaved(final_buf);
        verify_pattern<int32_t>(final_buf);
    }
}

// =============================================================================
// Edge Case Tests
// =============================================================================

TEST_CASE(buffer_edge_cases)
{
    // Single element, single channel
    {
        Buffer buf(BufferConfig::deinterleaved<int32_t>(1, 1));
        ASSERT_EQ(buf.elements(), 1U);
        *buf.channel_begin<int32_t>(0) = 42;
        ASSERT_EQ(*buf.channel_begin<int32_t>(0), 42);
    }

    // Single element per channel, multiple channels (interleaved)
    {
        Buffer buf(make_cfg<int32_t>(1, 4, BufferLayout::Interleaved));
        ASSERT_EQ(buf.elements(), 4U);
        for (uint32_t ch = 0; ch < 4; ch++) {
            *buf.channel_begin<int32_t>(ch) = static_cast<int32_t>((ch + 1) * 100);
        }
        auto* raw = reinterpret_cast<int32_t*>(buf.data());
        ASSERT_EQ(raw[0], 100);
        ASSERT_EQ(raw[1], 200);
        ASSERT_EQ(raw[2], 300);
        ASSERT_EQ(raw[3], 400);
    }

    // Many channels
    {
        Buffer buf(BufferConfig::deinterleaved<int32_t>(8, 16));
        ASSERT_EQ(buf.channels(), 16U);
        fill_pattern<int32_t>(buf);
        verify_pattern<int32_t>(buf);
    }

    // Large element size
    {
        Buffer buf(BufferConfig::deinterleaved<LargeStruct>(4, 2));
        ASSERT_EQ(buf.channel_stride(), sizeof(LargeStruct));
        auto ch0 = buf.channel_begin<LargeStruct>(0);
        auto ch1 = buf.channel_begin<LargeStruct>(1);
        ch0[0] = LargeStruct(10);
        ch0[1] = LargeStruct(20);
        ch1[0] = LargeStruct(100);
        ch1[1] = LargeStruct(200);
        ASSERT_EQ(ch0[0].data[0], 10);
        ASSERT_EQ(ch0[1].data[0], 20);
        ASSERT_EQ(ch1[0].data[0], 100);
        ASSERT_EQ(ch1[1].data[0], 200);
    }
}

// =============================================================================
// Swap Tests
// =============================================================================

TEST_CASE(buffer_swap_exchanges_data)
{
    auto cfg = BufferConfig::deinterleaved<int32_t>(4, 1);
    Buffer a(cfg);
    Buffer b(cfg);

    auto* a_ptr = reinterpret_cast<int32_t*>(a.data());
    auto* b_ptr = reinterpret_cast<int32_t*>(b.data());
    a_ptr[0] = 1;
    a_ptr[1] = 2;
    b_ptr[0] = 10;
    b_ptr[1] = 20;

    a.mark_filled();

    ASSERT_TRUE(a.swap(b));

    ASSERT_TRUE(a.is_empty());
    ASSERT_TRUE(b.is_filled());
    ASSERT_EQ(reinterpret_cast<int32_t*>(a.data())[0], 10);
    ASSERT_EQ(reinterpret_cast<int32_t*>(b.data())[0], 1);
}

TEST_CASE(buffer_swap_fails_on_config_mismatch)
{
    Buffer a(BufferConfig::deinterleaved<int32_t>(4, 1));
    Buffer b(BufferConfig::deinterleaved<int32_t>(8, 1));

    ASSERT_FALSE(a.swap(b));
}

TEST_CASE(buffer_swap_fails_on_non_owning)
{
    auto cfg = BufferConfig::deinterleaved<int32_t>(4, 1);
    Buffer owned(cfg);
    uint8_t external[16] = {};
    Buffer non_owning(external, cfg);

    ASSERT_FALSE(owned.swap(non_owning));
}

TEST_CASE(buffer_realloc_same_size_preserves_allocation)
{
    auto cfg1 = BufferConfig::deinterleaved<int32_t>(8, 2);
    Buffer buf(cfg1);
    uint8_t* original_ptr = buf.data();

    auto cfg2 = BufferConfig::interleaved<int32_t>(8, 2);
    buf.realloc(cfg2);

    ASSERT_EQ(buf.data(), original_ptr);
    ASSERT_EQ(buf.layout(), BufferLayout::Interleaved);
}

TEST_CASE(buffer_realloc_different_size)
{
    auto cfg1 = BufferConfig::deinterleaved<int32_t>(4, 1);
    Buffer buf(cfg1);

    auto cfg2 = BufferConfig::deinterleaved<int32_t>(16, 2);
    buf.realloc(cfg2);

    ASSERT_EQ(buf.size(), 16U * sizeof(int32_t) * 2U);
    ASSERT_EQ(buf.channels(), 2U);
}

// A driver callback fills the buffer while the segment thread drains it. Each side only touches
// the data while the flag says it's its turn, so every block must arrive whole and in order.
TEST_CASE(buffer_filled_flag_hands_blocks_between_threads)
{
    constexpr uint32_t BLOCKS = 2000;
    constexpr uint32_t ELEMENTS = 64;
    Buffer buf(BufferConfig::deinterleaved<uint32_t>(ELEMENTS, 1));

    auto producer = Thread::spawn([&buf]() {
        for (uint32_t block = 0; block < BLOCKS; block++) {
            while (buf.is_filled()) {
                Thread::yield();
            }
            auto* data = buf.channel_data<uint32_t>(0);
            for (uint32_t i = 0; i < ELEMENTS; i++) {
                data[i] = block;
            }
            buf.mark_filled();
        }
    });

    auto consumer = Thread::spawn([&buf]() -> uint32_t {
        uint32_t bad_elements = 0;
        for (uint32_t block = 0; block < BLOCKS; block++) {
            while (buf.is_empty()) {
                Thread::yield();
            }
            const auto* data = buf.channel_data<uint32_t>(0);
            for (uint32_t i = 0; i < ELEMENTS; i++) {
                if (data[i] != block) {
                    bad_elements++;
                }
            }
            buf.mark_empty();
        }
        return bad_elements;
    });

    producer.join();
    auto bad_elements = consumer.join();
    ASSERT_TRUE(bad_elements.is_some());
    ASSERT_EQ(bad_elements.get_unsafe(), 0U);
    ASSERT_TRUE(buf.is_empty());
}
