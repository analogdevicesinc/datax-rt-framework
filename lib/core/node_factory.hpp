/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/function.hpp"
#include "atl/memory.hpp"
#include "atl/vector.hpp"
#include "core/node.hpp"
#include "core/pipeline_types.hpp"

namespace ADI::dxrt {

class NodeFactory
{
public:
    NodeFactory() = default;
    NodeFactory(NodeFactory&&) = default;
    NodeFactory& operator=(NodeFactory&&) = default;
    NodeFactory(const NodeFactory&) = delete;
    NodeFactory& operator=(const NodeFactory&) = delete;

    template<typename T, typename... Args>
    NodeFactory& add(NodeId id, atl::String name, Args&&... args) &
    {
        add_impl<T>(id, atl::move(name), atl::forward<Args>(args)...);
        return *this;
    }

    template<typename T, typename... Args>
    NodeFactory&& add(NodeId id, atl::String name, Args&&... args) &&
    {
        add_impl<T>(id, atl::move(name), atl::forward<Args>(args)...);
        return atl::move(*this);
    }

    NodeFactory& add(
        NodeId id,
        atl::String name,
        atl::Function<atl::UniquePtr<Node>(NodeId, atl::String)> factory
    ) &
    {
        add_raw(id, atl::move(name), atl::move(factory));
        return *this;
    }

    NodeFactory&& add(
        NodeId id,
        atl::String name,
        atl::Function<atl::UniquePtr<Node>(NodeId, atl::String)> factory
    ) &&
    {
        add_raw(id, atl::move(name), atl::move(factory));
        return atl::move(*this);
    }

    [[nodiscard]] atl::UniquePtr<Node> create(NodeId id) const
    {
        for (auto& e : m_entries) {
            if (e.id == id) {
                return e.factory(e.id, atl::String(e.name));
            }
        }
        return nullptr;
    }

    [[nodiscard]] bool has(NodeId id) const
    {
        for (const auto& e : m_entries) {
            if (e.id == id) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] const atl::Vector<NodeId> registered_ids() const
    {
        atl::Vector<NodeId> ids;
        for (const auto& e : m_entries) {
            ids.push_back(e.id);
        }
        return ids;
    }

private:
    template<typename T, typename... Args>
    void add_impl(NodeId id, atl::String name, Args&&... args)
    {
        for (const auto& e : m_entries) {
            if (e.id == id) {
                return;
            }
        }
        m_entries.push_back(
            Entry{
                .id = id,
                .name = atl::move(name),
                .factory = [... a = atl::forward<Args>(args)](NodeId nid, atl::String n)
                    -> atl::UniquePtr<Node> { return atl::make_unique<T>(nid, atl::move(n), a...); }
            }
        );
    }

    void add_raw(
        NodeId id,
        atl::String name,
        atl::Function<atl::UniquePtr<Node>(NodeId, atl::String)> factory
    )
    {
        for (const auto& e : m_entries) {
            if (e.id == id) {
                return;
            }
        }
        m_entries.push_back(
            Entry{.id = id, .name = atl::move(name), .factory = atl::move(factory)}
        );
    }

    struct Entry
    {
        NodeId id{};
        atl::String name;
        atl::Function<atl::UniquePtr<Node>(NodeId, atl::String)> factory;
    };

    atl::Vector<Entry> m_entries;
};

} // namespace ADI::dxrt
