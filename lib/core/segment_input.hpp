/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/option.hpp"
#include "core/buffer.hpp"
#include "core/mutex.hpp"

namespace ADI::dxrt {

/**
 * @brief Single-block mailbox between data producers and one segment
 *
 * Producers deliver() blocks; the owning segment take()s them at the start of
 * its poll(). A producer-owned buffer of the same config is swapped in, raw
 * data is copied, and a block delivered while the slot is full replaces it.
 */
class SegmentInput
{
public:
    /**
     * @brief Hand a block to the segment
     * @param config Layout of the block
     * @param data Block contents, copied if no swap happens
     * @param swap_source Producer-owned buffer holding the block, or nullptr;
     *        on a swap it gets the slot's previous storage back
     */
    void deliver(const BufferConfig& config, uint8_t* data, Buffer* swap_source) const
    {
        auto slot = m_pending.lock();
        ++slot->delivered;
        if (slot->block.get_cfg() != config) {
            slot->block = Buffer(config);
        }
        if (swap_source != nullptr && slot->block.swap(*swap_source)) {
            return;
        }
        Buffer src(data, config);
        slot->block.fill_from(src);
    }

    /**
     * @brief Number of deliver() calls so far, for drop_unless() (owner only)
     */
    [[nodiscard]] uint32_t delivered() const { return m_pending.lock()->delivered; }

    /**
     * @brief Config of the pending block, if one is waiting (owner only)
     */
    [[nodiscard]] atl::Option<BufferConfig> pending_config() const
    {
        auto slot = m_pending.lock();
        if (!slot->block.is_filled()) {
            return atl::None;
        }
        return atl::Some(slot->block.get_cfg());
    }

    /**
     * @brief Drop the pending block unless it has @p config (owner only)
     *
     * For a Configure: a block delivered before it is stale. Nothing is dropped
     * if a block was delivered since delivered() returned @p delivered_by, as
     * that block may belong to a Configure not applied yet.
     */
    void drop_unless(const BufferConfig& config, uint32_t delivered_by) const
    {
        auto slot = m_pending.lock();
        if (slot->delivered == delivered_by && slot->block.is_filled()
            && slot->block.get_cfg() != config) {
            slot->block.mark_empty();
        }
    }

    /**
     * @brief Move the pending block into @p working (owner only)
     *
     * Only when @p working is empty and has the pending block's config.
     * @return true if a block was taken
     */
    bool take(Buffer& working) const
    {
        auto slot = m_pending.lock();
        if (!slot->block.is_filled() || !working.is_empty()
            || working.get_cfg() != slot->block.get_cfg()) {
            return false;
        }
        return working.swap(slot->block);
    }

private:
    struct Slot
    {
        Buffer block;
        uint32_t delivered = 0; // wraps; only compared for equality
    };

    Mutex<Slot> m_pending;
};

} // namespace ADI::dxrt
