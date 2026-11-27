/*
 * Copyright (c) 2024-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/memory.hpp"
#include "core/atomic.hpp"
#include "core/mutex.hpp"
#include "modules/iio/iio_server.hpp"
#include "modules/iio/iio_sink_node.hpp"
#include "modules/iio/iio_source_node.hpp"
#include "modules/iio/noos/iio_sink_device.hpp"
#include "modules/iio/noos/iio_source_device.hpp"

extern "C" {
#include "iio_app.h"
}

namespace ADI::dxrt {

/**
 * @brief IioServer on top of the no-OS IIO app
 *
 * init_iio(), run_iio_step() and the PipelineManager's poll() must run on the
 * same thread: the node info observer and the attribute callbacks share the
 * node devices without a lock. register_source(), register_sink() and
 * unregister() may be called from any thread, e.g. from a node's configure().
 */
class NoosIioServer : public IioServer
{
    struct IioDevice
    {
        atl::Vector<iio_attribute> attrs;
        iio_device descriptor{};
        iio_app_device app_device{};

        using ShowFn = int (*)(void*, char*, uint32_t, const iio_ch_info*, intptr_t);
        using StoreFn = int (*)(void*, char*, uint32_t, const iio_ch_info*, intptr_t);

        // @p name must outlive the device
        void add_attr(const char* name, intptr_t priv, ShowFn show, StoreFn store = nullptr);
        void finalize_attrs();
    };

    struct ControlDevice : IioDevice
    {
        // Reserved up front, so the c_str()s given to add_attr() don't move
        atl::Vector<atl::String> attr_names;
    };

    // What a param attribute's priv points to
    struct ParamAttr
    {
        ChainId chain_id;
        NodeId node_id;
        atl::String name;
    };

    struct NodeDevice : IioDevice
    {
        atl::String name;
        // Latest node info; init_iio() builds the attributes from it
        NodeInfo info;
        // Heap-allocated, so priv pointers survive the device moving in the map
        atl::Vector<atl::UniquePtr<ParamAttr>> params;
        // Per-channel params, shared by every channel
        atl::Vector<iio_attribute> channel_attrs;
        atl::Vector<iio_channel> channels;
    };

    struct RegisteredDevices
    {
        atl::Map<Node*, atl::UniquePtr<IioSinkDevice>> sinks;
        atl::Map<Node*, atl::UniquePtr<IioSourceDevice>> sources;
    };

public:
    NoosIioServer(PipelineManager& pm, const Pipeline& pipeline);

    ~NoosIioServer() override;

    NoosIioServer(const NoosIioServer&) = delete;
    NoosIioServer(NoosIioServer&&) = delete;
    NoosIioServer& operator=(const NoosIioServer&) = delete;
    NoosIioServer& operator=(NoosIioServer&&) = delete;

    void init_iio() override;
    void run_iio_step() override;

    void register_source(IIOSourceNode& node) override;
    void register_sink(IIOSinkNode& node) override;
    void unregister(Node& node) override;

private:
    void handle_node_info(const NodeInfoMessage& msg) override;
    void init_control_device();
    void build_node_device(const NodeInstanceKey& key, NodeDevice& node_dev);
    [[nodiscard]] bool chain_unloaded_since_last_step();
    [[nodiscard]] atl::Option<atl::String>
    find_param_value(const ParamAttr& attr, size_t channel) const;

    static int show_param(void*, char* buf, uint32_t len, const iio_ch_info* ch, intptr_t priv);
    static int store_param(void*, char* buf, uint32_t len, const iio_ch_info* ch, intptr_t priv);
    [[nodiscard]] atl::Option<NodeInstanceKey> find_node_device(const atl::String& name) const;

    // IIO Core
    iio_app_init_param m_app_init_param{};
    iio_app_desc* m_app = nullptr;
    atl::Vector<iio_app_device> m_devices;
    Atomic<bool> m_reinit_pending{false};

    ControlDevice m_control_device;
    atl::Map<NodeInstanceKey, NodeDevice> m_node_devices;
    // Whether each chain was loaded at the last run_iio_step()
    atl::Map<ChainId, bool> m_chain_loaded;

    Mutex<RegisteredDevices> m_registered;

    static NoosIioServer* s_instance;
};

} // namespace ADI::dxrt
