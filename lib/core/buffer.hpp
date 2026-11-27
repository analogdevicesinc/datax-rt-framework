/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <string.h>

#include "atl/fwassert.hpp"
#include "atl/memory.hpp"
#include "atl/type_traits.hpp"
#include "core/atomic.hpp"

namespace ADI::dxrt {

enum class BufferLayout : bool
{
    Deinterleaved = false,
    Interleaved = true
};

struct BufferConfig
{
    uint32_t elements_per_channel{};
    uint32_t element_size{}; // Size of each element in bytes
    uint32_t channels_count = 1;
    BufferLayout layout = BufferLayout::Deinterleaved;
    bool is_floating_point = false;

    // the factory methods should be preferred over using the constructor directly,
    // because this way is_floating_point is set correctly
    template<typename T>
    static constexpr BufferConfig
    interleaved(uint32_t elements_per_channel, uint32_t channels_count = 1) noexcept
    {
        return BufferConfig{
            .elements_per_channel = elements_per_channel,
            .element_size = sizeof(T),
            .channels_count = channels_count,
            .layout = BufferLayout::Interleaved,
            .is_floating_point = atl::is_floating_point_v<T>,
        };
    }

    template<typename T>
    static constexpr BufferConfig
    deinterleaved(uint32_t elements_per_channel, uint32_t channels_count = 1) noexcept
    {
        return BufferConfig{
            .elements_per_channel = elements_per_channel,
            .element_size = sizeof(T),
            .channels_count = channels_count,
            .layout = BufferLayout::Deinterleaved,
            .is_floating_point = atl::is_floating_point_v<T>,
        };
    }

    [[nodiscard]] constexpr uint32_t total_size() const
    {
        return elements_per_channel * element_size * channels_count;
    }

    /// Size in bytes of a channel
    [[nodiscard]] constexpr uint32_t channel_size() const
    {
        return elements_per_channel * element_size;
    }

    /// Total number of elements
    [[nodiscard]] constexpr uint32_t elements() const
    {
        return elements_per_channel * channels_count;
    }

    bool operator==(const BufferConfig&) const = default;
};

/**
 * @brief ChannelIterator - iterates over elements of a single channel
 *
 * Works with both interleaved and deinterleaved layouts by using stride.
 */
template<typename T>
class ChannelIterator
{
public:
    ChannelIterator(T* ptr, size_t stride) : m_ptr(ptr), m_stride(stride) {}

    T& operator*() const { return *m_ptr; }

    T* operator->() const { return m_ptr; }

    ChannelIterator& operator++()
    {
        m_ptr = reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(m_ptr) + m_stride);
        return *this;
    }

    ChannelIterator operator++(int)
    {
        auto tmp = *this;
        ++(*this);
        return tmp;
    }

    bool operator==(const ChannelIterator& other) const { return m_ptr == other.m_ptr; }

    T& operator[](size_t n) const
    {
        return *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(m_ptr) + n * m_stride);
    }

private:
    T* m_ptr;
    size_t m_stride;
};

/**
 * @brief framework Buffer
 *
 * The representation of buffer used in the framework.
 */
class Buffer
{
private:
    uint8_t* m_buf = nullptr;
    BufferConfig m_cfg{};
    Atomic<bool> m_filled{false};
    bool m_owns_data = false;

public:
    Buffer() = default;

    Buffer(const BufferConfig& init_cfg) : m_cfg(init_cfg) { alloc(); }

    Buffer(uint8_t* ptr, const BufferConfig& init_cfg) : m_buf(ptr), m_cfg(init_cfg) {}

    // Delete copy operations to prevent shallow copy issues
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    // Move constructor
    Buffer(Buffer&& other) noexcept :
        m_buf(atl::exchange(other.m_buf, nullptr)),
        m_cfg(atl::exchange(other.m_cfg, BufferConfig{})),
        m_filled(other.m_filled.exchange(/*desired=*/false, MemoryOrder::AcqRel)),
        m_owns_data(atl::exchange(other.m_owns_data, false))
    {
    }

    Buffer& operator=(Buffer&& other) noexcept
    {
        if (this != &other) {
            if (m_owns_data) {
                delete[] m_buf;
            }
            m_buf = atl::exchange(other.m_buf, nullptr);
            m_cfg = atl::exchange(other.m_cfg, BufferConfig{});
            m_filled.store(
                other.m_filled.exchange(/*desired=*/false, MemoryOrder::AcqRel),
                MemoryOrder::Release
            );
            m_owns_data = atl::exchange(other.m_owns_data, false);
        }
        return *this;
    }

    ~Buffer()
    {
        if (m_owns_data) {
            delete[] m_buf;
        }
    }

    uint8_t* data() { return m_buf; }

    [[nodiscard]] const uint8_t* data() const { return m_buf; }

    /// Total size in bytes of the allocated buffer
    [[nodiscard]] uint32_t size() const { return m_cfg.total_size(); }

    /// Get the buffer layout
    [[nodiscard]] BufferLayout layout() const { return m_cfg.layout; }

    [[nodiscard]] const BufferConfig& get_cfg() const { return m_cfg; }

    [[nodiscard]] uint32_t elements() const { return m_cfg.elements(); }

    [[nodiscard]] uint32_t elements_per_channel() const { return m_cfg.elements_per_channel; }

    [[nodiscard]] uint32_t channels() const { return m_cfg.channels_count; }

    /// Get stride in bytes between consecutive elements of the same channel
    [[nodiscard]] size_t channel_stride() const
    {
        return (m_cfg.layout == BufferLayout::Interleaved)
            ? m_cfg.channels_count * m_cfg.element_size
            : m_cfg.element_size;
    }

    void mark_filled() { m_filled.store(/*desired=*/true, MemoryOrder::Release); }

    void fill_from(Buffer& in)
    {
        assert(m_buf);
        assert(in.m_buf);
        assert(size() == in.size());
        memcpy(m_buf, in.m_buf, size());
        mark_filled();
    }

    void mark_empty() { m_filled.store(/*desired=*/false, MemoryOrder::Release); }

    void realloc(const BufferConfig& buf_cfg)
    {
        if (m_owns_data && m_cfg.total_size() == buf_cfg.total_size()) {
            m_cfg = buf_cfg;
            return;
        }

        dealloc();
        m_cfg = buf_cfg;
        alloc();
    }

    [[nodiscard]] bool swap(Buffer& other)
    {
        if (m_cfg != other.m_cfg || !m_owns_data || !other.m_owns_data) {
            return false;
        }
        atl::swap(m_buf, other.m_buf);
        const bool filled = m_filled.load(MemoryOrder::Acquire);
        m_filled.store(other.m_filled.load(MemoryOrder::Acquire), MemoryOrder::Release);
        other.m_filled.store(filled, MemoryOrder::Release);
        return true;
    }

    [[nodiscard]] bool is_filled() const { return m_filled.load(MemoryOrder::Acquire); }

    [[nodiscard]] bool is_empty() const { return !is_filled(); }

    /// Get byte offset for start of channel
    [[nodiscard]] size_t channel_offset(uint32_t ch) const
    {
        assert(ch < m_cfg.channels_count);
        return (m_cfg.layout == BufferLayout::Interleaved) ? ch * m_cfg.element_size
                                                           : ch * m_cfg.channel_size();
    }

    /// Get iterator to beginning of channel
    template<typename T>
    [[nodiscard]] ChannelIterator<T> channel_begin(uint32_t ch)
    {
        assert(sizeof(T) == m_cfg.element_size);
        assert(ch < m_cfg.channels_count);
        return ChannelIterator<T>(
            reinterpret_cast<T*>(m_buf + channel_offset(ch)), channel_stride()
        );
    }

    /// Get iterator to end of channel
    template<typename T>
    [[nodiscard]] ChannelIterator<T> channel_end(uint32_t ch)
    {
        assert(sizeof(T) == m_cfg.element_size);
        assert(ch < m_cfg.channels_count);
        return ChannelIterator<T>(
            reinterpret_cast<T*>(
                m_buf + channel_offset(ch) + m_cfg.elements_per_channel * channel_stride()
            ),
            channel_stride()
        );
    }

    /// Direct pointer access (only valid for deinterleaved layout, returns nullptr for interleaved)
    /// TODO: Make this return a Span
    template<typename T>
    [[nodiscard]] T* channel_data(uint32_t ch)
    {
        assert(sizeof(T) == m_cfg.element_size);
        assert(ch < m_cfg.channels_count);
        if (m_cfg.layout == BufferLayout::Interleaved) {
            return nullptr;
        }
        return reinterpret_cast<T*>(m_buf + static_cast<size_t>(ch) * m_cfg.channel_size());
    }

    //=====================================================================
    // Layout Conversion API
    //=====================================================================

    /// Convert this buffer's data to deinterleaved layout in dst
    void to_deinterleaved(Buffer& dst) const
    {
        assert(size() == dst.size());

        if (m_cfg.layout == BufferLayout::Deinterleaved) {
            // Already deinterleaved, just copy
            memcpy(dst.m_buf, m_buf, size());
        } else {
            // Interleaved -> Deinterleaved
            const uint32_t elem_size = m_cfg.element_size;
            const uint32_t num_channels = m_cfg.channels_count;
            const uint32_t elem_count = m_cfg.elements_per_channel;

            for (uint32_t ch = 0; ch < num_channels; ch++) {
                uint8_t* dst_ch = dst.m_buf + static_cast<size_t>(ch) * elem_count * elem_size;
                for (uint32_t i = 0; i < elem_count; i++) {
                    const uint8_t* src_elem =
                        m_buf + (static_cast<size_t>(i) * num_channels + ch) * elem_size;
                    memcpy(dst_ch + static_cast<size_t>(i) * elem_size, src_elem, elem_size);
                }
            }
        }
        // Ensure dst has deinterleaved layout set
        dst.m_cfg.layout = BufferLayout::Deinterleaved;
    }

    /// Convert this buffer's data to interleaved layout in dst
    void to_interleaved(Buffer& dst) const
    {
        assert(size() == dst.size());

        if (m_cfg.layout == BufferLayout::Interleaved) {
            // Already interleaved, just copy
            memcpy(dst.m_buf, m_buf, size());
        } else {
            // Deinterleaved -> Interleaved
            const uint32_t elem_size = m_cfg.element_size;
            const uint32_t num_channels = m_cfg.channels_count;
            const uint32_t elem_count = m_cfg.elements_per_channel;

            for (uint32_t i = 0; i < elem_count; i++) {
                for (uint32_t ch = 0; ch < num_channels; ch++) {
                    const uint8_t* src_elem = m_buf
                        + static_cast<size_t>(ch) * elem_count * elem_size
                        + static_cast<size_t>(i) * elem_size;
                    uint8_t* dst_elem =
                        dst.m_buf + (static_cast<size_t>(i) * num_channels + ch) * elem_size;
                    memcpy(dst_elem, src_elem, elem_size);
                }
            }
        }
        // Ensure dst has interleaved layout set
        dst.m_cfg.layout = BufferLayout::Interleaved;
    }

private:
    void alloc()
    {
        m_buf = new uint8_t[size()]{};
        m_owns_data = true;
    }

    void dealloc()
    {
        if (m_owns_data) {
            delete[] m_buf;
        }
        m_cfg.elements_per_channel = 0U;
        m_buf = nullptr;
        m_owns_data = false;
    }
};

using RcBuffer = atl::RcPtr<Buffer>;

} // namespace ADI::dxrt
