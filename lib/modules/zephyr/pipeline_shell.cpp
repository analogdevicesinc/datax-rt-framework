/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/pipeline_shell.hpp"

#include <errno.h>
#include <string.h>
#include <zephyr/shell/shell.h>

#include "atl/utility.hpp"
#include "core/atomic.hpp"

namespace ADI::dxrt {

namespace {

    const NodeInfo* find_node(const atl::Vector<NodeInfo>& nodes, NodeId node_id)
    {
        for (const auto& node : nodes) {
            if (node.node_id == node_id) {
                return &node;
            }
        }
        return nullptr;
    }

    const ParamInfo* find_param(const NodeInfo& node, const char* name)
    {
        for (const auto& param : node.params) {
            if (param.name == name) {
                return &param;
            }
        }
        return nullptr;
    }

    // Params sit under their node's name column (`%3u  ` before it)
    constexpr int PARAM_INDENT = 7;

    // Column of the parameter name: `name` for a per-node param, `name[ch]` per channel
    atl::String param_label(const ParamInfo& param, size_t channel)
    {
        if (param.values.size() == 1) {
            return param.name;
        }
        atl::String label = param.name + "[";
        label += atl::String::from(static_cast<uint32_t>(channel));
        label += "]";
        return label;
    }

    size_t param_label_width(const NodeInfo& node)
    {
        size_t width = 0;
        for (const auto& param : node.params) {
            for (size_t ch = 0; ch < param.values.size(); ++ch) {
                width = atl::max(width, param_label(param, ch).size());
            }
        }
        return width;
    }

    // One aligned `label  value` row per value; an unset (empty) value shows as `-`
    void print_param_values(const shell* sh, const ParamInfo& param, int indent, size_t label_width)
    {
        for (size_t ch = 0; ch < param.values.size(); ++ch) {
            const auto& value = param.values[ch];
            shell_print(
                sh,
                "%*s%-*s  %s",
                indent,
                "",
                static_cast<int>(label_width),
                param_label(param, ch).c_str(),
                value.empty() ? "-" : value.c_str()
            );
        }
    }

    void print_params(const shell* sh, const NodeInfo& node, int indent, size_t label_width)
    {
        if (node.params.empty()) {
            shell_print(sh, "%*s(no params)", indent, "");
        }
        for (const auto& param : node.params) {
            print_param_values(sh, param, indent, label_width);
        }
    }

} // namespace

// Entry points for the shell command table, which can only hold plain functions
struct ShellCommands
{
    static Atomic<const PipelineShell*> s_instance;

    /// nullptr if no PipelineShell exists
    static const atl::Vector<const char*>* chain_names()
    {
        const auto* instance = s_instance.load();
        return instance != nullptr ? &instance->m_sorted_chain_names : nullptr;
    }

    template<int (PipelineShell::*Cmd)(const shell*, size_t, char**) const>
    static int run(const shell* sh, size_t argc, char** argv)
    {
        const auto* instance = s_instance.load();
        if (instance == nullptr) {
            shell_error(sh, "no PipelineShell running");
            return -ENODEV;
        }
        return (instance->*Cmd)(sh, argc, argv);
    }

    static int chains(const shell* sh, size_t argc, char** argv)
    {
        return run<&PipelineShell::cmd_chains>(sh, argc, argv);
    }

    static int nodes(const shell* sh, size_t argc, char** argv)
    {
        return run<&PipelineShell::cmd_nodes>(sh, argc, argv);
    }

    static int param(const shell* sh, size_t argc, char** argv)
    {
        return run<&PipelineShell::cmd_param>(sh, argc, argv);
    }

    static int tap(const shell* sh, size_t argc, char** argv)
    {
        return run<&PipelineShell::cmd_tap>(sh, argc, argv);
    }
};

Atomic<const PipelineShell*> ShellCommands::s_instance{nullptr};

PipelineShell::PipelineShell(const PipelineManager& pm, const Pipeline& pipeline) :
    m_pipeline_manager(pm)
{
    for (const auto& chain : pipeline.chains) {
        m_chain_names[chain.id] = chain.name;
        auto& nodes = m_chain_nodes[chain.id];
        for (const auto& node : chain.nodes) {
            nodes.push_back(atl::Pair<NodeId, HostId>{node.id, node.host});
        }
    }
    for (const auto& [host_id, name] : pipeline.host_names) {
        m_host_names[host_id] = name;
    }
    for (const auto& [chain_id, name] : m_chain_names) {
        m_sorted_chain_names.push_back(name.c_str());
        for (size_t i = m_sorted_chain_names.size() - 1;
             i > 0 && strcmp(m_sorted_chain_names[i - 1], m_sorted_chain_names[i]) > 0;
             --i) {
            atl::swap(m_sorted_chain_names[i - 1], m_sorted_chain_names[i]);
        }
    }
    ShellCommands::s_instance.store(this);
}

PipelineShell::~PipelineShell()
{
    ShellCommands::s_instance.store(nullptr);
}

atl::Option<ChainId> PipelineShell::resolve_chain(const char* arg) const
{
    auto id = atl::StringView(arg).parse<ChainId>();
    if (id.is_some() && m_chain_names.find(id.get_unsafe()) != m_chain_names.end()) {
        return id;
    }
    for (const auto& [chain_id, name] : m_chain_names) {
        if (name == arg) {
            return atl::Some(chain_id);
        }
    }
    return atl::None;
}

atl::Vector<NodeId> PipelineShell::match_nodes(ChainId chain_id, const char* arg) const
{
    atl::Vector<NodeId> matches;
    auto id = atl::StringView(arg).parse<NodeId>();
    if (id.is_some() && node_host(chain_id, id.get_unsafe()).is_some()) {
        matches.push_back(id.get_unsafe());
        return matches;
    }
    // Names are only known once the chain is configured (NodeInfo received)
    for (const auto& node : m_pipeline_manager.get_node_info(chain_id)) {
        if (node.node_name == arg) {
            matches.push_back(node.node_id);
        }
    }
    return matches;
}

atl::Option<HostId> PipelineShell::node_host(ChainId chain_id, NodeId node_id) const
{
    auto chain = m_chain_nodes.find(chain_id);
    if (chain == m_chain_nodes.end()) {
        return atl::None;
    }
    for (const auto& [id, host] : chain->second) {
        if (id == node_id) {
            return atl::Some(host);
        }
    }
    return atl::None;
}

ChainState PipelineShell::chain_state(ChainId chain_id) const
{
    return m_pipeline_manager.get_chain_state(chain_id).get_or(ChainState::UNLOADED);
}

atl::Option<PipelineShell::NodeRef>
PipelineShell::resolve_node_ref(const shell* sh, const char* arg) const
{
    const char* slash = strchr(arg, '/');
    const char* node_arg = slash != nullptr ? slash + 1 : arg;
    atl::Vector<NodeRef> matches;
    if (slash != nullptr) {
        const atl::String chain_arg(arg, static_cast<size_t>(slash - arg));
        auto chain_id = resolve_chain(chain_arg.c_str());
        if (chain_id.is_none()) {
            print_unknown_chain(sh, chain_arg.c_str());
            return atl::None;
        }
        for (const NodeId node_id : match_nodes(chain_id.get_unsafe(), node_arg)) {
            matches.push_back(NodeRef{.chain = chain_id.get_unsafe(), .node = node_id});
        }
        if (matches.empty()) {
            const char* chain = chain_name(chain_id.get_unsafe());
            shell_error(sh, "unknown node '%s' in %s (see: dxrt nodes %s)", node_arg, chain, chain);
            return atl::None;
        }
    } else {
        for (const auto& [chain_id, name] : m_chain_names) {
            for (const NodeId node_id : match_nodes(chain_id, arg)) {
                matches.push_back(NodeRef{.chain = chain_id, .node = node_id});
            }
        }
        if (matches.empty()) {
            // Names of an unloaded chain's nodes are unknown, so only its IDs can match
            shell_error(sh, "unknown node '%s' (see: dxrt nodes)", arg);
            return atl::None;
        }
    }
    if (matches.size() == 1) {
        return atl::Some(matches[0]);
    }
    // Several nodes share the name, in one chain or across chains: only <chain>/<id> is unique
    shell_fprintf(sh, SHELL_ERROR, "node '%s' matches several nodes, pick one:\n ", node_arg);
    for (const auto& match : matches) {
        shell_fprintf(
            sh, SHELL_ERROR, " %s/%u", chain_name(match.chain), static_cast<unsigned>(match.node)
        );
    }
    shell_fprintf(sh, SHELL_ERROR, "\n");
    return atl::None;
}

bool PipelineShell::require_configured(const shell* sh, ChainId chain_id) const
{
    if (chain_state(chain_id) >= ChainState::IDLE) {
        return true;
    }
    const char* chain = chain_name(chain_id);
    shell_error(sh, "%s is unloaded; load it first: dxrt chains %s idle", chain, chain);
    return false;
}

atl::String PipelineShell::node_name(NodeRef ref) const
{
    const auto nodes = m_pipeline_manager.get_node_info(ref.chain);
    const NodeInfo* node = find_node(nodes, ref.node);
    return node != nullptr ? node->node_name : atl::String::from(ref.node);
}

const char* PipelineShell::chain_name(ChainId chain_id) const
{
    auto iter = m_chain_names.find(chain_id);
    return iter != m_chain_names.end() ? iter->second.c_str() : "?";
}

atl::String PipelineShell::host_name(HostId host_id) const
{
    auto iter = m_host_names.find(host_id);
    return iter != m_host_names.end() ? iter->second : atl::String::from(host_id);
}

atl::String PipelineShell::chain_hosts(ChainId chain_id) const
{
    atl::Vector<HostId> hosts;
    auto chain = m_chain_nodes.find(chain_id);
    if (chain != m_chain_nodes.end()) {
        for (const auto& [node_id, host_id] : chain->second) {
            bool seen = false;
            for (const HostId host : hosts) {
                seen = seen || host == host_id;
            }
            if (!seen) {
                hosts.push_back(host_id);
            }
        }
    }
    atl::String list;
    for (const HostId host : hosts) {
        if (!list.empty()) {
            list += ", ";
        }
        list += host_name(host);
    }
    return list;
}

void PipelineShell::print_unknown_chain(const shell* sh, const char* arg) const
{
    shell_fprintf(sh, SHELL_ERROR, "unknown chain '%s' (chains:", arg);
    for (const auto* name : m_sorted_chain_names) {
        shell_fprintf(sh, SHELL_ERROR, " %s", name);
    }
    shell_fprintf(sh, SHELL_ERROR, ")\n");
}

void PipelineShell::print_chain_list(const shell* sh, atl::Option<ChainId> only) const
{
    size_t name_width = strlen("CHAIN");
    for (const auto& [chain_id, name] : m_chain_names) {
        name_width = atl::max(name_width, name.size());
    }
    const int width = static_cast<int>(name_width);

    shell_print(sh, " ID  %-*s  %-8s  HOSTS", width, "CHAIN", "STATE");
    for (const auto& [chain_id, name] : m_chain_names) {
        if (only.is_some() && only.get_unsafe() != chain_id) {
            continue;
        }
        shell_print(
            sh,
            "%3u  %-*s  %-8s  %s",
            static_cast<unsigned>(chain_id),
            width,
            name.c_str(),
            to_cstr(chain_state(chain_id)),
            chain_hosts(chain_id).c_str()
        );
    }
}

void PipelineShell::set_chain_states(
    const shell* sh,
    atl::Option<ChainId> only,
    ChainState target
) const
{
    for (const auto& [chain_id, name] : m_chain_names) {
        if (only.is_some() && only.get_unsafe() != chain_id) {
            continue;
        }
        const ChainState from = chain_state(chain_id);
        if (from == target) {
            shell_print(sh, "%s: already %s", name.c_str(), to_cstr(target));
            continue;
        }
        // Only queues the request: the hosts converge asynchronously
        (void) m_pipeline_manager.set_state(target, atl::Some(chain_id));
        shell_print(sh, "%s: %s -> %s (requested)", name.c_str(), to_cstr(from), to_cstr(target));
    }
}

int PipelineShell::cmd_chains(const shell* sh, size_t argc, char** argv) const
{
    atl::Option<ChainId> chain_id = atl::None;
    if (argc > 1 && strcmp(argv[1], "all") != 0) {
        chain_id = resolve_chain(argv[1]);
        if (chain_id.is_none()) {
            print_unknown_chain(sh, argv[1]);
            return -ENOENT;
        }
    }

    if (argc < 3) {
        print_chain_list(sh, chain_id);
        return 0;
    }

    auto target = parse_chain_state(argv[2]);
    if (target.is_none()) {
        shell_error(sh, "unknown state '%s' (unloaded idle paused running)", argv[2]);
        return -EINVAL;
    }
    set_chain_states(sh, chain_id, target.get_unsafe());
    return 0;
}

void PipelineShell::print_chain_nodes(const shell* sh, ChainId chain_id) const
{
    const ChainState state = chain_state(chain_id);
    // Empty while unloaded: only the IDs and hosts from the pipeline definition are known
    const auto nodes = m_pipeline_manager.get_node_info(chain_id);
    size_t name_width = 1;
    size_t label_width = 0;
    for (const auto& node : nodes) {
        name_width = atl::max(name_width, node.node_name.size());
        label_width = atl::max(label_width, param_label_width(node));
    }

    shell_print(sh, "%s (%s)\n", chain_name(chain_id), to_cstr(state));
    // Signal order from the pipeline definition, not the order hosts reported NodeInfo in
    for (const auto& [node_id, host_id] : m_chain_nodes.find(chain_id)->second) {
        const NodeInfo* node = find_node(nodes, node_id);
        shell_print(
            sh,
            "%3u  %-*s  host %s",
            static_cast<unsigned>(node_id),
            static_cast<int>(name_width),
            node != nullptr ? node->node_name.c_str() : "-",
            host_name(host_id).c_str()
        );
        if (state == ChainState::UNLOADED) {
            continue;
        }
        if (node == nullptr) {
            shell_print(sh, "%*s(no info received yet)", PARAM_INDENT, "");
            continue;
        }
        print_params(sh, *node, PARAM_INDENT, label_width);
    }
    if (state == ChainState::UNLOADED) {
        shell_print(
            sh,
            "\n%*snames and params appear once it is loaded: dxrt chains %s idle",
            PARAM_INDENT,
            "",
            chain_name(chain_id)
        );
    }
}

int PipelineShell::cmd_nodes(const shell* sh, size_t argc, char** argv) const
{
    if (argc > 1) {
        auto chain_id = resolve_chain(argv[1]);
        if (chain_id.is_none()) {
            print_unknown_chain(sh, argv[1]);
            return -ENOENT;
        }
        print_chain_nodes(sh, chain_id.get_unsafe());
        return 0;
    }

    bool first = true;
    for (const auto& [chain_id, name] : m_chain_names) {
        if (!first) {
            shell_print(sh, "");
        }
        first = false;
        print_chain_nodes(sh, chain_id);
    }
    return 0;
}

int PipelineShell::cmd_param(const shell* sh, size_t argc, char** argv) const
{
    auto resolved = resolve_node_ref(sh, argv[1]);
    if (resolved.is_none()) {
        return -ENOENT;
    }
    const NodeRef ref = resolved.get_unsafe();
    if (!require_configured(sh, ref.chain)) {
        return -ENODEV;
    }

    // get_node_info() returns a copy: keep it alive while `node` points into it
    const auto nodes = m_pipeline_manager.get_node_info(ref.chain);
    const NodeInfo* node = find_node(nodes, ref.node);
    if (node == nullptr) {
        shell_error(sh, "no info received yet from %s's host", argv[1]);
        return -ENODEV;
    }

    if (argc == 2) {
        shell_print(
            sh,
            "%s/%s (%u, host %s)",
            chain_name(ref.chain),
            node->node_name.c_str(),
            static_cast<unsigned>(ref.node),
            host_name(node_host(ref.chain, ref.node).get_unsafe()).c_str()
        );
        print_params(sh, *node, 2, param_label_width(*node));
        return 0;
    }

    const ParamInfo* param = find_param(*node, argv[2]);
    if (param == nullptr) {
        shell_fprintf(sh, SHELL_ERROR, "unknown param '%s' (params:", argv[2]);
        for (const auto& known : node->params) {
            shell_fprintf(sh, SHELL_ERROR, " %s", known.name.c_str());
        }
        shell_fprintf(sh, SHELL_ERROR, ")\n");
        return -ENOENT;
    }
    if (argc == 3) {
        size_t label_width = 0;
        for (size_t ch = 0; ch < param->values.size(); ++ch) {
            label_width = atl::max(label_width, param_label(*param, ch).size());
        }
        print_param_values(sh, *param, 0, label_width);
        return 0;
    }
    return set_node_param(sh, ref, *node, *param, argc, argv);
}

int PipelineShell::set_node_param(
    const shell* sh,
    NodeRef ref,
    const NodeInfo& node,
    const ParamInfo& param,
    size_t argc,
    char** argv
) const
{
    const char* value = argv[3];

    atl::Option<ChannelIndex> channel = atl::None;
    if (argc > 4) {
        channel = atl::StringView(argv[4]).parse<ChannelIndex>();
        if (channel.is_none() || channel.get_unsafe() >= param.values.size()) {
            shell_error(
                sh,
                "invalid channel '%s' (%s has %u channels)",
                argv[4],
                param.name.c_str(),
                static_cast<unsigned>(param.values.size())
            );
            return -EINVAL;
        }
    }

    // Old value(s), from the copy taken before set_param() updates the cache
    atl::String old;
    for (size_t ch = 0; ch < param.values.size(); ++ch) {
        if (channel.is_some() && channel.get_unsafe() != ch) {
            continue;
        }
        if (!old.empty()) {
            old += ",";
        }
        old += param.values[ch].empty() ? atl::String("-") : param.values[ch];
    }

    (void) m_pipeline_manager.set_param(
        ref.chain, ref.node, ParameterValue{.name = param.name, .value = value, .channel = channel}
    );
    const atl::String label =
        channel.is_some() ? param_label(param, channel.get_unsafe()) : param.name;
    // Only reports that the value was queued: the node may still clamp or reject it
    shell_print(
        sh, "%s.%s: %s -> %s (sent)", node.node_name.c_str(), label.c_str(), old.c_str(), value
    );
    return 0;
}

void PipelineShell::print_tapping(const shell* sh, NodeRef ref) const
{
    // The ID tells apart nodes that share a name
    shell_print(
        sh,
        "tapping %s/%s (%u)",
        chain_name(ref.chain),
        node_name(ref).c_str(),
        static_cast<unsigned>(ref.node)
    );
}

void PipelineShell::print_tap(const shell* sh) const
{
    auto tap = m_pipeline_manager.get_active_tap();
    if (tap.is_none()) {
        shell_print(sh, "no tap");
        return;
    }
    print_tapping(sh, NodeRef{.chain = tap.get_unsafe().first, .node = tap.get_unsafe().second});
}

int PipelineShell::cmd_tap(const shell* sh, size_t argc, char** argv) const
{
    if (argc == 1) {
        print_tap(sh);
        return 0;
    }
    if (strcmp(argv[1], "none") == 0) {
        (void) m_pipeline_manager.clear_tap();
        shell_print(sh, "tap cleared");
        return 0;
    }

    // Without a tap node nothing receives the tapped data: the manager host would drop it
    if (m_pipeline_manager.get_tap_node_id().is_none()) {
        shell_error(sh, "no tap node: call init_tap() on the manager before using taps");
        return -ENODEV;
    }
    auto resolved = resolve_node_ref(sh, argv[1]);
    if (resolved.is_none()) {
        return -ENOENT;
    }
    const NodeRef ref = resolved.get_unsafe();
    (void) m_pipeline_manager.set_tap(ref.chain, ref.node);
    print_tapping(sh, ref);
    return 0;
}

} // namespace ADI::dxrt

using ADI::dxrt::ShellCommands;

// Zephyr SHELL_* macros expand to C-style initializers and `expr ? x : NULL`
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wduplicated-branches"
#    pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
// NOLINTBEGIN

// Tab completion. These dynamic entries have no handler, so they only steer
// completion: when an argument matches one, the shell still runs the parent
// command's handler with the same argv and argument-count check.

static void complete_state(size_t idx, struct shell_static_entry* entry)
{
    static const char* const STATES[] = {"idle", "paused", "running", "unloaded"};
    *entry = shell_static_entry{};
    entry->syntax = idx < ARRAY_SIZE(STATES) ? STATES[idx] : NULL;
}

SHELL_DYNAMIC_CMD_CREATE(dsub_state, complete_state);

// Entry @p idx of the sorted chain names, with @p extra (if any) merged in
// at its alphabetical position. Each entry continues with @p subcmd.
static void complete_chain(
    size_t idx,
    struct shell_static_entry* entry,
    const char* extra,
    const union shell_cmd_entry* subcmd
)
{
    *entry = shell_static_entry{};
    const auto* chain_names = ShellCommands::chain_names();
    if (chain_names == NULL) {
        return;
    }
    const auto& names = *chain_names;

    size_t name_idx = idx;
    if (extra != NULL) {
        size_t extra_pos = 0;
        while (extra_pos < names.size() && strcmp(names[extra_pos], extra) < 0) {
            ++extra_pos;
        }
        if (idx == extra_pos) {
            entry->syntax = extra;
            entry->subcmd = subcmd;
            return;
        }
        if (idx > extra_pos) {
            --name_idx;
        }
    }
    if (name_idx < names.size()) {
        entry->syntax = names[name_idx];
        entry->subcmd = subcmd;
    }
}

static void complete_state_chain(size_t idx, struct shell_static_entry* entry)
{
    complete_chain(idx, entry, "all", &dsub_state);
}

static void complete_any_chain(size_t idx, struct shell_static_entry* entry)
{
    complete_chain(idx, entry, NULL, NULL);
}

SHELL_DYNAMIC_CMD_CREATE(dsub_state_chain, complete_state_chain);
SHELL_DYNAMIC_CMD_CREATE(dsub_any_chain, complete_any_chain);

// Only steers completion of `dxrt tap none`; any other argument is a node
SHELL_STATIC_SUBCMD_SET_CREATE(
    sub_dxrt_tap,
    SHELL_CMD(none, NULL, "Clear the tap", NULL),
    SHELL_SUBCMD_SET_END
);

// SHELL_HELP() takes the address of a compound literal, which C++ rejects,
// so the structured help is built as named objects instead
#if defined(CONFIG_SHELL_HELP)
#    define DXRT_SHELL_HELP(_name, _description, _usage) \
        static const struct shell_cmd_help _name = { \
            .magic = SHELL_STRUCTURED_HELP_MAGIC, \
            .description = (_description), \
            .usage = (_usage), \
        }
#    define DXRT_HELP(_name) (reinterpret_cast<const char*>(&(_name)))
#else
#    define DXRT_SHELL_HELP(_name, _description, _usage) static_assert(true)
#    define DXRT_HELP(_name) NULL
#endif

DXRT_SHELL_HELP(
    help_chains,
    "List chains with their state and hosts, show one, or set their state.\n"
    "States: unloaded, idle, paused, running (intermediate states are stepped through)",
    "[<chain|all> [<state>]]"
);

DXRT_SHELL_HELP(
    help_nodes,
    "List nodes in signal order, with their host and params.\n"
    "Without <chain>, lists every chain.",
    "[<chain>]"
);

DXRT_SHELL_HELP(
    help_param,
    "List a node's params, get one, or set it.\n"
    "<node> is a name or ID. Prefix it as <chain>/<node> only if several chains "
    "have it; if a name is shared within a chain, use <chain>/<id>.\n"
    "<channel> sets one channel of a per-channel param; without it, the node "
    "decides (usually all channels).\n"
    "Examples:\n"
    "  dxrt param GAIN\n"
    "  dxrt param GAIN scale_linear\n"
    "  dxrt param GAIN scale_linear 2.0\n"
    "  dxrt param GAIN scale_linear 0.5 1",
    "<node> [<param> [<value> [<channel>]]]"
);

DXRT_SHELL_HELP(
    help_tap,
    "Show the tapped node, tap a node's output, or clear the tap.\n"
    "<node> is a name or ID, optionally <chain>/<node>.\n"
    "Needs a tap node, set up with init_tap() on the manager.",
    "[<node> | none]"
);

DXRT_SHELL_HELP(help_dxrt, "DataX RT pipeline control", "<subcommand> ...");

SHELL_STATIC_SUBCMD_SET_CREATE(
    sub_dxrt,
    SHELL_CMD_ARG(chains, &dsub_state_chain, DXRT_HELP(help_chains), ShellCommands::chains, 1, 2),
    SHELL_CMD_ARG(nodes, &dsub_any_chain, DXRT_HELP(help_nodes), ShellCommands::nodes, 1, 1),
    SHELL_CMD_ARG(param, NULL, DXRT_HELP(help_param), ShellCommands::param, 2, 3),
    SHELL_CMD_ARG(tap, &sub_dxrt_tap, DXRT_HELP(help_tap), ShellCommands::tap, 1, 1),
    SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(dxrt, &sub_dxrt, DXRT_HELP(help_dxrt), NULL);
// NOLINTEND
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic pop
#endif
