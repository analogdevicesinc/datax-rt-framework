/*
 * Copyright (c) 2024-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/iio/noos/noos_iio_server.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(iio_pm, DXRT_LOG_LEVEL);

static_assert(sizeof(int) == sizeof(int32_t), "IIO callbacks assume int == int32_t");

extern "C" {
#include <errno.h>

#include "iio.h"

#ifdef __ZEPHYR__
#    include <zephyr/devicetree.h>

#    include "no_os_zephyr_uart.h"
#elif defined(__linux__)
#    include <signal.h>

#    include "no_os_uart.h"
#else
#    include "maxim_timer.h"
#    include "maxim_uart.h"
#    include "maxim_uart_stdio.h"
#    include "maxim_usb_uart.h"
#    include "no_os_timer.h"
#    include "no_os_uart.h"
#    include "no_os_util.h"
#endif
}

#define UART_DEVICE_ID 0

#ifdef __ZEPHYR__
// The iio-uart's devicetree current-speed; a USB CDC ACM UART has none, and ignores it anyway
#    define UART_BAUDRATE DT_PROP_OR(DT_ALIAS(iio_uart), current_speed, 57600)
#    define UART_IRQ_ID 0
#    define UART_EXTRA nullptr
#    define UART_OPS &zephyr_uart_no_os_ops
#elif defined(__linux__)
#    define UART_BAUDRATE 57600
#    define UART_IRQ_ID 0
#    define UART_EXTRA nullptr
#    define UART_OPS nullptr
#else
#    define UART_BAUDRATE 57600
struct max_usb_uart_init_param iio_pm_usb_uart_extra_ip = {.vid = 0x0B6B, .pid = 0x003C};
struct max_uart_init_param iio_pm_uart_extra_ip = {
    .flow = MAX_UART_FLOW_DIS,
    .vssel = MXC_GPIO_VSSEL_VDDIO,
};

#    define UART_IRQ_ID USB_IRQn
#    define UART_EXTRA &iio_pm_usb_uart_extra_ip
#    define UART_OPS &max_usb_uart_ops
#endif

static const no_os_uart_init_param iio_pm_uart_ip = {
    .device_id = UART_DEVICE_ID,
    .irq_id = UART_IRQ_ID,
    .asynchronous_rx = true,
    .baud_rate = UART_BAUDRATE,
    .size = NO_OS_UART_CS_8,
    .parity = NO_OS_UART_PAR_NO,
    .stop = NO_OS_UART_STOP_1_BIT,
    .platform_ops = UART_OPS,
    .extra = UART_EXTRA,
};

namespace ADI::dxrt {

namespace {

    int write_str(char* buf, uint32_t len, const char* str)
    {
        const int bytes_written = snprintf(buf, len, "%s", str);
        if (bytes_written < 0 || len == 0) {
            return 0;
        }
        // snprintf() returns the untruncated length; report what fits in buf
        return atl::min(bytes_written, static_cast<int>(len - 1));
    }

    // A stored value without the line ending or NUL a client may send with it.
    // iiod NUL-terminates buf.
    atl::String stored_value(const char* buf)
    {
        atl::String value{buf};
        while (value.back().map([](char c) { return c == '\n' || c == '\r'; }).get_or(false)) {
            value.pop_back();
        }
        return value;
    }

    template<typename T>
    T& from_priv(intptr_t priv)
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
        return *reinterpret_cast<T*>(priv);
    }

    template<typename T>
    intptr_t to_priv(T* ptr)
    {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<intptr_t>(ptr);
    }

} // namespace

NoosIioServer* NoosIioServer::s_instance = nullptr;

namespace {

    void terminate(atl::Vector<iio_attribute>& attrs)
    {
        bool needs_terminator =
            attrs.back().map([](auto& attr) { return attr.name != nullptr; }).get_or(true);

        if (needs_terminator) {
            attrs.push_back(
                {.name = nullptr, .priv = 0, .shared = {}, .show = nullptr, .store = nullptr}
            );
        }
    }

} // namespace

void NoosIioServer::IioDevice::add_attr(const char* name, intptr_t priv, ShowFn show, StoreFn store)
{
    attrs.push_back(
        {.name = name, .priv = priv, .shared = IIO_SHARED_BY_ALL, .show = show, .store = store}
    );
}

void NoosIioServer::IioDevice::finalize_attrs()
{
    terminate(attrs);
    descriptor.attributes = attrs.data();
}

NoosIioServer::NoosIioServer(PipelineManager& pm, const Pipeline& pipeline) :
    IioServer(pm, pipeline)
{
    s_instance = this;
    for (const auto& [chain_id, chain_name] : m_chain_names) {
        m_chain_loaded.insert(chain_id, false);
    }
    init_control_device();
}

NoosIioServer::~NoosIioServer()
{
    s_instance = nullptr;

    if (m_app) {
        iio_app_remove(m_app);
    }
}

void NoosIioServer::init_iio()
{
#ifdef __linux__
    signal(SIGPIPE, SIG_IGN);
#endif

    // Clear before reading the registered devices, so a registration made
    // meanwhile triggers another reinit.
    m_reinit_pending.store(/*desired=*/false);

    if (m_app) {
        iio_app_remove(m_app);
        m_app = nullptr;
    }

    m_app_init_param.uart_init_params = iio_pm_uart_ip;
    m_devices.clear();

    m_devices.push_back(m_control_device.app_device);

    atl::Vector<NodeInstanceKey> stale_keys;
    for (const auto& [key, node_dev] : m_node_devices) {
        if (!m_pipeline_manager.get_chain_state(key.first)
                 .map([](ChainState s) { return s >= ChainState::IDLE; })
                 .get_or(false)) {
            stale_keys.push_back(key);
        }
    }
    for (const auto& key : stale_keys) {
        m_node_devices.erase(key);
    }

    // Built only now, after iio_app_remove(): the old app pointed into the old lists
    for (auto& [key, node_dev] : m_node_devices) {
        build_node_device(key, node_dev);
        m_devices.push_back(node_dev.app_device);
    }

    size_t num_registered = 0;
    {
        auto registered = m_registered.lock();
        for (const auto& [node, dev] : registered->sinks) {
            m_devices.push_back(*dev->get_app_device());
        }
        for (const auto& [node, dev] : registered->sources) {
            m_devices.push_back(*dev->get_app_device());
        }
        // NOLINTNEXTLINE
        num_registered = registered->sinks.size() + registered->sources.size();
    }
    // NOLINTBEGIN
    m_app_init_param.devices = m_devices.data();
    m_app_init_param.nb_devices = static_cast<uint32_t>(m_devices.size());
    DXRT_LOG_INF(
        "init_iio: creating app with %d devices (%d registered)",
        static_cast<int>(m_devices.size()),
        static_cast<int>(num_registered)
    );
    iio_app_init(&m_app, m_app_init_param);
    // NOLINTEND
}

void NoosIioServer::init_control_device()
{
    static const char* states_available = "unloaded idle paused running";

    size_t num_chains = m_chain_names.size();
    m_control_device.attr_names.reserve(num_chains * 3);
    m_control_device.attrs.reserve((num_chains * 3) + 3);

    for (const auto& [chain_id, chain_name] : m_chain_names) {
        auto chain_id_str = atl::String::from(chain_id);
        auto add_chain_attr = [&](const char* suffix, auto show, auto store) {
            const auto& name =
                m_control_device.attr_names.push_back("chain_" + chain_id_str + suffix);
            m_control_device.add_attr(name.c_str(), static_cast<intptr_t>(chain_id), show, store);
        };

        add_chain_attr(
            "_name",
            [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t priv) -> int {
                auto iter = s_instance->m_chain_names.find(static_cast<ChainId>(priv));
                if (iter == s_instance->m_chain_names.end()) {
                    return 0;
                }
                return write_str(buf, len, iter->second.c_str());
            },
            nullptr
        );

        add_chain_attr(
            "_state",
            [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t priv) -> int {
                auto state =
                    s_instance->m_pipeline_manager.get_chain_state(static_cast<ChainId>(priv));
                if (state.is_none()) {
                    return 0;
                }
                return write_str(buf, len, to_cstr(state.get_unsafe()));
            },
            [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t priv) -> int {
                const auto cid = static_cast<ChainId>(priv);
                const atl::String val = stored_value(buf);

                DXRT_LOG_INF("Setting chain %d state: %s", static_cast<int>(cid), val.c_str());
                auto target = parse_chain_state(val.c_str());
                if (target.is_none()) {
                    return -EINVAL;
                }
                s_instance->m_pipeline_manager.set_state(target.get_unsafe(), atl::Some(cid));
                return static_cast<int>(len);
            }
        );

        add_chain_attr(
            "_state_available",
            [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
                return write_str(buf, len, states_available);
            },
            nullptr
        );
    }

    // Tap attributes
    m_control_device.add_attr(
        "tap",
        0,
        [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
            auto tap = s_instance->m_pipeline_manager.get_active_tap();
            if (tap.is_some()) {
                auto iter = s_instance->m_node_devices.find(tap.get_unsafe());
                if (iter != s_instance->m_node_devices.end()) {
                    return write_str(buf, len, iter->second.name.c_str());
                }
            }
            return write_str(buf, len, "none");
        },
        [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
            const atl::String tap_name = stored_value(buf);

            if (tap_name.empty() || tap_name == "none") {
                s_instance->m_pipeline_manager.clear_tap();
                return static_cast<int>(len);
            }
            if (s_instance->m_pipeline_manager.get_tap_node_id().is_none()) {
                return -ENODEV;
            }
            auto key = s_instance->find_node_device(tap_name);
            if (key.is_none()
                || !s_instance->m_pipeline_manager.set_tap(
                    key.get_unsafe().first, key.get_unsafe().second
                )) {
                return -EINVAL;
            }
            return static_cast<int>(len);
        }
    );

    m_control_device.add_attr(
        "tap_available",
        0,
        [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
            atl::String result = "none";
            for (const auto& [key, node_dev] : s_instance->m_node_devices) {
                result.append(" ");
                result.append(node_dev.name);
            }
            return write_str(buf, len, result.c_str());
        }
    );

    m_control_device.finalize_attrs();
    m_control_device.descriptor.channels = nullptr;
    m_control_device.descriptor.num_ch = 0;

    m_control_device.app_device = iio_app_device{
        .name = const_cast<char*>("PIPELINE"),
        .dev = nullptr,
        .dev_descriptor = &m_control_device.descriptor,
        .read_buff = nullptr,
        .write_buff = nullptr,
        .default_trigger_id = nullptr
    };
}

void NoosIioServer::build_node_device(const NodeInstanceKey& key, NodeDevice& node_dev)
{
    node_dev.attrs.clear();
    node_dev.channel_attrs.clear();
    node_dev.channels.clear();
    node_dev.params.clear();

    // A param with a value per channel goes on the channels, others on the device
    size_t num_channels = 0;
    for (const auto& param : node_dev.info.params) {
        auto& attr = node_dev.params.push_back(
            atl::make_unique<ParamAttr>(
                ParamAttr{.chain_id = key.first, .node_id = key.second, .name = param.name}
            )
        );
        if (param.values.size() > 1) {
            num_channels = atl::max(num_channels, param.values.size());
            node_dev.channel_attrs.push_back(
                {.name = attr->name.c_str(),
                 .priv = to_priv(attr.get()),
                 .shared = IIO_SEPARATE,
                 .show = show_param,
                 .store = store_param}
            );
        } else {
            node_dev.add_attr(attr->name.c_str(), to_priv(attr.get()), show_param, store_param);
        }
    }
    node_dev.finalize_attrs();
    terminate(node_dev.channel_attrs);

    for (size_t ch = 0; ch < num_channels; ++ch) {
        node_dev.channels.push_back(
            iio_channel{
                .name = nullptr,
                .ch_type = IIO_ALTVOLTAGE,
                .channel = static_cast<int>(ch),
                .channel2 = 0,
                .address = 0,
                .scan_index = static_cast<int>(ch),
                .scan_type = nullptr,
                .attributes = node_dev.channel_attrs.data(),
                .ch_out = true,
                .modified = false,
                .indexed = true,
                .diferential = false
            }
        );
    }
    node_dev.descriptor.channels = node_dev.channels.empty() ? nullptr : node_dev.channels.data();
    node_dev.descriptor.num_ch = static_cast<uint16_t>(node_dev.channels.size());

    node_dev.app_device.name = const_cast<char*>(node_dev.name.c_str());
    node_dev.app_device.dev_descriptor = &node_dev.descriptor;
}

atl::Option<atl::String>
NoosIioServer::find_param_value(const ParamAttr& attr, size_t channel) const
{
    // Empty while the chain is below IDLE
    for (const auto& node : m_pipeline_manager.get_node_info(attr.chain_id)) {
        if (node.node_id != attr.node_id) {
            continue;
        }
        for (const auto& param : node.params) {
            if (param.name == attr.name && channel < param.values.size()) {
                return atl::Some(param.values[channel]);
            }
        }
        break;
    }
    return atl::None;
}

int NoosIioServer::show_param(void*, char* buf, uint32_t len, const iio_ch_info* ch, intptr_t priv)
{
    // ch_info is set for a channel attribute, null for a device one
    const size_t channel = ch ? static_cast<size_t>(ch->ch_num) : 0;
    auto value = s_instance->find_param_value(from_priv<const ParamAttr>(priv), channel);
    if (value.is_none()) {
        return -ENODEV;
    }
    return write_str(buf, len, value.get_unsafe().c_str());
}

int NoosIioServer::store_param(void*, char* buf, uint32_t len, const iio_ch_info* ch, intptr_t priv)
{
    const auto& attr = from_priv<const ParamAttr>(priv);
    const size_t channel = ch ? static_cast<size_t>(ch->ch_num) : 0;
    if (s_instance->find_param_value(attr, channel).is_none()) {
        return -ENODEV;
    }
    s_instance->m_pipeline_manager.set_param(
        attr.chain_id,
        attr.node_id,
        ParameterValue{
            .name = attr.name,
            .value = stored_value(buf),
            .channel = ch ? atl::Some(static_cast<ChannelIndex>(ch->ch_num)) : atl::None
        }
    );
    return static_cast<int>(len);
}

atl::Option<IioServer::NodeInstanceKey> NoosIioServer::find_node_device(
    const atl::String& name
) const
{
    for (const auto& [key, node_dev] : m_node_devices) {
        if (node_dev.name == name) {
            return atl::Some(key);
        }
    }
    return atl::None;
}

void NoosIioServer::handle_node_info(const NodeInfoMessage& msg)
{
    DXRT_LOG_DBG(
        "on_node_info: chain=%d, %d nodes",
        static_cast<int>(msg.chain_id),
        static_cast<int>(msg.nodes.size())
    );

    for (const auto& node : msg.nodes) {
        NodeInstanceKey key{msg.chain_id, node.node_id};

        auto [iter, inserted] = m_node_devices.insert(key, NodeDevice{});
        NodeDevice& node_dev = iter->second;

        if (inserted) {
            node_dev.name = make_device_name(node.node_name, key.first, key.second);
        }
        // The live app still points into the device's lists; the reinit
        // rebuilds them from this.
        node_dev.info = node;
    }

    m_reinit_pending.store(/*desired=*/true);
}

void NoosIioServer::register_source(IIOSourceNode& node)
{
    auto* state = node.get_buffer_state();
    m_registered.lock()->sources.insert(
        &node, atl::make_unique<IioSourceDevice>(state, node.get_name())
    );
    m_reinit_pending.store(/*desired=*/true);
}

void NoosIioServer::register_sink(IIOSinkNode& node)
{
    /* dont register a sink multiple times; this can happen when a TapMessage arrives
    causing a reconfigure -> register_sink(), but properly updating iio params (e.g number of
    iio_channels) requires iio_app_remove -> restart, can crash; now taps start with MAX_CHANNELS
    and remain like this, so can tap any node*/
    {
        auto registered = m_registered.lock();
        if (registered->sinks.find(&node) != registered->sinks.end()) {
            return;
        }
        auto* state = node.get_buffer_state();
        registered->sinks.insert(&node, atl::make_unique<IioSinkDevice>(state, node.get_name()));
    }
    m_reinit_pending.store(/*desired=*/true);
}

void NoosIioServer::unregister(Node& node)
{
    {
        auto registered = m_registered.lock();
        auto sink_it = registered->sinks.find(&node);
        if (sink_it != registered->sinks.end()) {
            registered->sinks.erase(sink_it);
        } else {
            auto source_it = registered->sources.find(&node);
            if (source_it == registered->sources.end()) {
                return;
            }
            registered->sources.erase(source_it);
        }
    }
    m_reinit_pending.store(/*desired=*/true);
}

bool NoosIioServer::chain_unloaded_since_last_step()
{
    // Catches unloads made by anyone, not only through this server
    bool unloaded = false;
    for (auto& [chain_id, was_loaded] : m_chain_loaded) {
        const bool loaded = m_pipeline_manager.get_chain_state(chain_id)
                                .map([](ChainState s) { return s >= ChainState::IDLE; })
                                .get_or(false);
        unloaded = unloaded || (was_loaded && !loaded);
        was_loaded = loaded;
    }
    return unloaded;
}

void NoosIioServer::run_iio_step()
{
    if (!m_app) {
        return;
    }

    if (chain_unloaded_since_last_step() || m_reinit_pending.load()) {
        init_iio();
        DXRT_LOG_INF("Reinitialized IIO - disconnect and reconnect to see new devices");
        return;
    }

    iio_step(m_app->iio_desc);
}

} // namespace ADI::dxrt
