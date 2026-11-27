/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/concepts.hpp"
#include "core/link_messages.hpp"
#include "core/pipeline_types.hpp"

namespace ADI::dxrt {

class HostMessageHandler;
class PipelineMessageHandler;

/**
 * @brief A message that can be unicast-routed by a single HostId destination.
 *
 * Satisfied by DataMessage / SetParamMessage / TapMessage (flat `HostId dest_host`).
 * ControlMessage (atl::Option<HostId>) and NodeInfoMessage (no dest_host) are intentionally
 * excluded — they have their own routing paths.
 */
template<typename M>
concept Routable = requires(const M& m) {
    { m.dest_host } -> atl::convertible_to<HostId>;
};

// Threading: send()/poll() are `const` as a Sync marker — safe for concurrent shared
// access (segment threads send while the runner polls). All mutable state reached from
// them must be interior-synchronized (Mutex/Atomic) or `mutable` + externally serialized.
// connect()/set_listener() are single-threaded setup and are intentionally non-const.
class MessageLink
{
public:
    virtual ~MessageLink() = default;

    [[nodiscard]] virtual HostId get_host_id() const = 0;

    virtual bool connect(atl::Span<const HostId> hosts_to_connect) = 0;

    // NOLINTBEGIN(modernize-use-nodiscard)
    virtual bool send(const DataMessage& msg) const = 0;
    virtual bool send(const ControlMessage& msg) const = 0;

    virtual bool send(const NodeInfoMessage& msg) const { return false; }

    virtual bool send(const SetParamMessage& msg) const { return false; }

    virtual bool send(const TapMessage& msg) const { return false; }

    // NOLINTEND(modernize-use-nodiscard)

    virtual void
    set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline = nullptr) = 0;
    virtual void poll() const = 0;
};

/**
 * @brief Listener interface for HostRuntime messages
 *
 * Handles control, data, and set_param messages.
 */
class HostMessageHandler
{
public:
    virtual ~HostMessageHandler() = default;

    virtual void on_control_message(const ControlMessage& msg) const = 0;
    virtual void on_data_message(const DataMessage& msg) const = 0;
    virtual void on_set_param_message(const SetParamMessage& msg) const = 0;
    virtual void on_tap_message(const TapMessage& msg) const = 0;
};

/**
 * @brief Listener interface for PipelineManager messages
 *
 * Handles param_info messages only.
 */
class PipelineMessageHandler
{
public:
    virtual ~PipelineMessageHandler() = default;
    virtual void on_node_info(const NodeInfoMessage& msg) const = 0;
};

namespace detail {

    /// Hands a unicast message addressed to this host to its listener
    inline void deliver_local(const HostMessageHandler* host, const DataMessage& msg)
    {
        host->on_data_message(msg);
    }

    inline void deliver_local(const HostMessageHandler* host, const SetParamMessage& msg)
    {
        host->on_set_param_message(msg);
    }

    inline void deliver_local(const HostMessageHandler* host, const TapMessage& msg)
    {
        host->on_tap_message(msg);
    }

} // namespace detail

} // namespace ADI::dxrt
