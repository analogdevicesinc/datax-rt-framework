/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/pipeline_runner.hpp"

#include "core/message_router.hpp"
#include "core/thread.hpp"
#include "modules/profiling/profiling.hpp"

namespace ADI::dxrt {

static atl::Vector<HostId> derive_peers(const Pipeline& pipeline, HostId self)
{
    atl::Vector<HostId> peers;
    for (const auto& host : pipeline.get_unique_hosts()) {
        if (host != self) {
            peers.push_back(host);
        }
    }
    return peers;
}

atl::UniquePtr<PipelineManager> create_pipeline_manager(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link,
    atl::RcPtr<TaskExecutor> executor
)
{
    return atl::make_unique<PipelineManager>(
        pipeline, atl::move(factory), atl::move(link), atl::move(executor)
    );
}

atl::UniquePtr<PipelineManager> create_pipeline_manager(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::Span<const LinkRoute> routes,
    atl::RcPtr<TaskExecutor> executor
)
{
    const HostId host_id = routes[0].link->get_host_id();
    auto composite =
        atl::make_rc<MessageRouter>(host_id, routes, pipeline.topology, pipeline.manager_host);
    auto peers = derive_peers(pipeline, host_id);
    if (!composite->connect(peers)) {
        return nullptr;
    }
    return atl::make_unique<PipelineManager>(
        pipeline, atl::move(factory), atl::move(composite), atl::move(executor)
    );
}

static bool run_host_loop(
    const Pipeline& pipeline,
    NodeFactory factory,
    const atl::RcPtr<MessageLink>& link,
    atl::Span<const HostId> peers,
    atl::RcPtr<TaskExecutor> executor,
    uint32_t timeout_ms
)
{
    HostRuntime host_runtime(pipeline, atl::move(factory), link, atl::move(executor));
    link->set_listener(&host_runtime, nullptr);
    DXRT_PROFILING_INIT(link->get_host_id());

    if (!link->connect(peers)) {
        return false;
    }

    uint32_t elapsed_ms = 0;
    const uint32_t poll_interval_ms = 1;

    while (!host_runtime.should_shutdown()) {
        link->poll();
        host_runtime.try_advance();

        if (timeout_ms > 0) {
            elapsed_ms += poll_interval_ms;
            if (elapsed_ms >= timeout_ms) {
                return false;
            }
        }
        Thread::sleep_ms(poll_interval_ms);
    }

    return true;
}

bool run_host(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link,
    atl::RcPtr<TaskExecutor> executor,
    uint32_t timeout_ms
)
{
    auto peers = derive_peers(pipeline, link->get_host_id());
    return run_host_loop(
        pipeline, atl::move(factory), link, peers, atl::move(executor), timeout_ms
    );
}

bool run_host(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::Span<const LinkRoute> routes,
    atl::RcPtr<TaskExecutor> executor,
    uint32_t timeout_ms
)
{
    const HostId host_id = routes[0].link->get_host_id();
    auto composite =
        atl::make_rc<MessageRouter>(host_id, routes, pipeline.topology, pipeline.manager_host);
    auto peers = derive_peers(pipeline, host_id);
    return run_host_loop(
        pipeline, atl::move(factory), composite, peers, atl::move(executor), timeout_ms
    );
}

} // namespace ADI::dxrt
