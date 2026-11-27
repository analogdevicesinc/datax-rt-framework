/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/atl.hpp"
#include "core/cooperative_executor.hpp"
#include "core/local_link.hpp"
#include "core/message_router.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline.hpp"
#include "core/pipeline_manager.hpp"

namespace ADI::dxrt {

atl::UniquePtr<PipelineManager> create_pipeline_manager(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link = atl::make_rc<LocalLink>(),
    atl::RcPtr<TaskExecutor> executor = atl::make_rc<CooperativeExecutor>()
);

atl::UniquePtr<PipelineManager> create_pipeline_manager(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::Span<const LinkRoute> routes,
    atl::RcPtr<TaskExecutor> executor = atl::make_rc<CooperativeExecutor>()
);

bool run_host(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link,
    atl::RcPtr<TaskExecutor> executor = atl::make_rc<CooperativeExecutor>(),
    uint32_t timeout_ms = 0
);

bool run_host(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::Span<const LinkRoute> routes,
    atl::RcPtr<TaskExecutor> executor = atl::make_rc<CooperativeExecutor>(),
    uint32_t timeout_ms = 0
);

} // namespace ADI::dxrt
