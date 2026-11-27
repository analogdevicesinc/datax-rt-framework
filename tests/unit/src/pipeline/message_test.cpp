/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "core/link_messages.hpp"
#include "core/pipeline.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// ControlMessage Tests
// =============================================================================

TEST_CASE(control_message_with_chain_id)
{
    ControlMessage msg{
        .command = ControlCommand::PAUSE, .dest_host = atl::None, .chain_id = atl::Some(ChainId{42})
    };

    ASSERT_EQ(msg.command, ControlCommand::PAUSE);
    ASSERT_TRUE(msg.chain_id.is_some());
    ASSERT_EQ(msg.chain_id.get_unsafe(), 42U);
}

TEST_CASE(control_message_without_chain_id)
{
    ControlMessage msg{
        .command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::None
    };

    ASSERT_EQ(msg.command, ControlCommand::LOAD);
    ASSERT_TRUE(msg.chain_id.is_none());
}

// =============================================================================
// BufferConfig Tests
// =============================================================================

TEST_CASE(buffer_config_total_size)
{
    BufferConfig cfg{.elements_per_channel = 32, .element_size = 8, .channels_count = 4};

    ASSERT_EQ(cfg.elements_per_channel, 32U);
    ASSERT_EQ(cfg.element_size, 8U);
    ASSERT_EQ(cfg.channels_count, 4U);
    ASSERT_EQ(cfg.total_size(), 32U * 8U * 4U);
}

TEST_CASE(pipeline_get_unique_hosts)
{
    Pipeline pipeline{};

    ChainDefinition chain{};
    chain.id = 1;

    NodeDefinition n1{};
    n1.id = 1;
    n1.host = 0;

    NodeDefinition n2{};
    n2.id = 2;
    n2.host = 1;

    NodeDefinition n3{};
    n3.id = 3;
    n3.host = 0; // Duplicate host

    NodeDefinition n4{};
    n4.id = 4;
    n4.host = 2;

    chain.nodes.push_back(n1);
    chain.nodes.push_back(n2);
    chain.nodes.push_back(n3);
    chain.nodes.push_back(n4);

    pipeline.chains.push_back(chain);

    auto hosts = pipeline.get_unique_hosts();
    ASSERT_EQ(hosts.size(), 3U); // Hosts 0, 1, 2
}

// =============================================================================
// Pipeline Validation Tests
// =============================================================================

TEST_CASE(pipeline_validate_valid_pipeline)
{
    Pipeline pipeline{};
    pipeline.name = "ValidPipeline";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";

    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 0;

    chain.nodes.push_back(n1);
    pipeline.chains.push_back(chain);

    ASSERT_TRUE(pipeline.validate());
}

TEST_CASE(pipeline_validate_duplicate_chain_ids)
{
    Pipeline pipeline{};

    ChainDefinition chain1{};
    chain1.id = 1;
    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 0;
    chain1.nodes.push_back(n1);

    ChainDefinition chain2{};
    chain2.id = 1; // Duplicate!
    NodeDefinition n2{};
    n2.id = 20;
    n2.host = 0;
    chain2.nodes.push_back(n2);

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);

    ASSERT_FALSE(pipeline.validate());
}

TEST_CASE(pipeline_validate_empty_chain)
{
    Pipeline pipeline{};

    ChainDefinition chain{};
    chain.id = 1;
    // No nodes

    pipeline.chains.push_back(chain);

    ASSERT_FALSE(pipeline.validate());
}

TEST_CASE(pipeline_validate_duplicate_node_ids_same_host)
{
    Pipeline pipeline{};

    ChainDefinition chain1{};
    chain1.id = 1;
    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 0;
    chain1.nodes.push_back(n1);

    ChainDefinition chain2{};
    chain2.id = 2;
    NodeDefinition n2{};
    n2.id = 10;
    n2.host = 0; // Same node ID, same host
    chain2.nodes.push_back(n2);

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);

    ASSERT_TRUE(pipeline.validate());
}

TEST_CASE(pipeline_validate_duplicate_node_ids_same_chain)
{
    Pipeline pipeline{};

    ChainDefinition chain{};
    chain.id = 1;

    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 0;
    chain.nodes.push_back(n1);

    NodeDefinition n2{};
    n2.id = 10;
    n2.host = 1;
    chain.nodes.push_back(n2);

    pipeline.chains.push_back(chain);

    ASSERT_FALSE(pipeline.validate());
}

TEST_CASE(pipeline_validate_same_node_ids_different_hosts)
{
    Pipeline pipeline{};

    ChainDefinition chain1{};
    chain1.id = 1;
    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 0;
    chain1.nodes.push_back(n1);

    ChainDefinition chain2{};
    chain2.id = 2;
    NodeDefinition n2{};
    n2.id = 10;
    n2.host = 1; // Same node ID, different host - OK
    chain2.nodes.push_back(n2);

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);

    ASSERT_TRUE(pipeline.validate());
}

TEST_CASE(pipeline_validate_empty_pipeline)
{
    Pipeline pipeline{};
    ASSERT_TRUE(pipeline.validate()); // Empty pipeline is valid
}
