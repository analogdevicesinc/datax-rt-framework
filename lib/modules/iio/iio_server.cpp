/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/iio/iio_server.hpp"

#if defined(DXRT_PLATFORM_ZEPHYR)
#    include "modules/iio/noos/noos_iio_server.hpp"
#elif defined(DXRT_PLATFORM_BM) || defined(DXRT_PLATFORM_NOOS)
#    include "modules/iio/noos/noos_iio_server.hpp"
#elif defined(DXRT_PLATFORM_POSIX)
#    include "modules/iio/noos/noos_iio_server.hpp"
#endif

namespace ADI::dxrt {

atl::UniquePtr<IioServer> IioServer::create(PipelineManager& pm, const Pipeline& pipeline)
{
#if defined(DXRT_PLATFORM_ZEPHYR)
    return atl::make_unique<NoosIioServer>(pm, pipeline);
#elif defined(DXRT_PLATFORM_BM) || defined(DXRT_PLATFORM_NOOS)
    return atl::make_unique<NoosIioServer>(pm, pipeline);
#elif defined(DXRT_PLATFORM_POSIX)
    return atl::make_unique<NoosIioServer>(pm, pipeline);
#else
    static_assert(false, "No IioServer implementation for this platform");
#endif
}

} // namespace ADI::dxrt
