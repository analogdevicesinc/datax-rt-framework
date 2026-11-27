/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stddef.h>

#include "atl/map.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "core/pipeline_manager.hpp"

struct shell;

namespace ADI::dxrt {

/**
 * @brief Zephyr shell (`dxrt ...` commands) controlling a PipelineManager
 *
 * Setup:
 * - link `dxrt::pipeline_shell` and enable the shell in Kconfig (prj.conf / board .conf):
 *   @code
 *   CONFIG_SHELL=y
 *   CONFIG_SHELL_BACKEND_SERIAL=y
 *   CONFIG_SHELL_BACKEND_SERIAL_API_INTERRUPT_DRIVEN=y
 *   @endcode
 * - pick the UART in the devicetree overlay with `chosen { zephyr,shell-uart = &uart0; };`.
 *   Any other Zephyr shell backend (CONFIG_SHELL_BACKEND_RTT, _TELNET, ...) works too:
 *   the commands are backend-agnostic
 *
 * See https://docs.zephyrproject.org/latest/services/shell/index.html for the backends and
 * their Kconfig options.
 *
 * Commands run on the shell thread and call the PipelineManager directly; its owning thread
 * only has to keep calling poll(). At most one instance may exist, and it must outlive any
 * command still running:
 * @code
 *   PipelineShell shell(*pm, PIPELINE);
 *   while (true) {
 *       pm->poll();
 *       Thread::sleep_us(10);
 *   }
 * @endcode
 */
class PipelineShell
{
public:
    PipelineShell(const PipelineManager& pm, const Pipeline& pipeline);

    ~PipelineShell();

    PipelineShell(const PipelineShell&) = delete;
    PipelineShell(PipelineShell&&) = delete;
    PipelineShell& operator=(const PipelineShell&) = delete;
    PipelineShell& operator=(PipelineShell&&) = delete;

private:
    friend struct ShellCommands;

    /// A node within a chain: node IDs are only unique per chain
    struct NodeRef
    {
        ChainId chain;
        NodeId node;
    };

    int cmd_chains(const shell* sh, size_t argc, char** argv) const;
    int cmd_nodes(const shell* sh, size_t argc, char** argv) const;
    int cmd_param(const shell* sh, size_t argc, char** argv) const;
    int cmd_tap(const shell* sh, size_t argc, char** argv) const;

    // A numeric argument is tried as an ID first, so a chain or node whose
    // name is a number can only be selected by its ID
    [[nodiscard]] atl::Option<ChainId> resolve_chain(const char* arg) const;
    /// Nodes of a chain matching @p arg: an ID matches one, a name may match several
    [[nodiscard]] atl::Vector<NodeId> match_nodes(ChainId chain_id, const char* arg) const;
    /**
     * @brief Resolve `[<chain>/]<node>`, searching every chain if no chain is given
     *
     * On failure (unknown, or matching several nodes) prints why.
     */
    [[nodiscard]] atl::Option<NodeRef> resolve_node_ref(const shell* sh, const char* arg) const;
    [[nodiscard]] atl::Option<HostId> node_host(ChainId chain_id, NodeId node_id) const;
    [[nodiscard]] ChainState chain_state(ChainId chain_id) const;
    /// Prints a hint and returns false if the chain is unloaded
    bool require_configured(const shell* sh, ChainId chain_id) const;

    [[nodiscard]] const char* chain_name(ChainId chain_id) const;
    [[nodiscard]] atl::String host_name(HostId host_id) const;
    /// Node name once known (NodeInfo received), else its ID
    [[nodiscard]] atl::String node_name(NodeRef ref) const;
    /// Hosts a chain's nodes run on, in signal order, e.g. `core0, core1`
    [[nodiscard]] atl::String chain_hosts(ChainId chain_id) const;

    void print_chain_list(const shell* sh, atl::Option<ChainId> only) const;
    void print_chain_nodes(const shell* sh, ChainId chain_id) const;
    void print_tap(const shell* sh) const;
    void print_tapping(const shell* sh, NodeRef ref) const;
    void print_unknown_chain(const shell* sh, const char* arg) const;
    void set_chain_states(const shell* sh, atl::Option<ChainId> only, ChainState target) const;
    int set_node_param(
        const shell* sh,
        NodeRef ref,
        const NodeInfo& node,
        const ParamInfo& param,
        size_t argc,
        char** argv
    ) const;

    const PipelineManager& m_pipeline_manager;
    // Pipeline definition, immutable after construction
    atl::Map<ChainId, atl::String> m_chain_names;
    // Nodes of each chain in signal order, with the host each runs on
    atl::Map<ChainId, atl::Vector<atl::Pair<NodeId, HostId>>> m_chain_nodes;
    atl::Map<HostId, atl::String> m_host_names;
    // Points into m_chain_names, for listing and tab completion
    atl::Vector<const char*> m_sorted_chain_names;
};

} // namespace ADI::dxrt
