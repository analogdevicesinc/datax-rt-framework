/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/fwassert.hpp"
#include "atl/initializer_list.hpp"
#include "atl/memory.hpp"
#include "atl/option.hpp"
#include "atl/type_traits.hpp"
#include "atl/utility.hpp"

namespace atl {

// Sorted map with binary search over an array of heap-allocated node pointers.
//
// Elements (nodes) are each allocated individually on the heap; the container
// holds a sorted array of pointers to those nodes. insert/erase/reserve only
// shift or relocate the (trivially copyable) pointers, so the nodes themselves
// never move.
//
// Stability guarantee: this yields POINTER/REFERENCE stability. A `T*`/`T&`
// obtained from `find()->second`, `at()`, `operator[]`, or
// `insert().first->second` remains valid and bound to the same element across
// subsequent insert/erase/growth. It does NOT provide iterator stability --
// iterators are positions in the pointer array and still shift on insert/erase.
// Full iterator stability would require a tree/linked structure and a much
// larger rewrite; it is out of scope.
//
// TODO: Rename this to SortedMap once we have a HashMap as well
template<typename K, typename T>
class Map
{
public:
    using key_type = K;
    using mapped_type = T;
    using value_type = atl::Pair<K, T>;

    // Iterator over the pointer array. Wraps a `value_type**`; dereference hops
    // through the node pointer to the stable node. Not a raw `value_type*`,
    // since elements are no longer stored contiguously by value.
    template<bool IsConst>
    struct BasicIterator
    {
        using reference = atl::conditional_t<IsConst, const value_type&, value_type&>;
        using pointer = atl::conditional_t<IsConst, const value_type*, value_type*>;

        value_type** m_pp = nullptr;

        BasicIterator() = default;

        explicit BasicIterator(value_type** pp) : m_pp(pp) {}

        // Non-const -> const conversion only.
        template<bool WasConst>
            requires(IsConst && !WasConst)
        BasicIterator(const BasicIterator<WasConst>& other) : m_pp(other.m_pp)
        {
        }

        reference operator*() const { return **m_pp; }

        pointer operator->() const { return *m_pp; }

        BasicIterator& operator++()
        {
            ++m_pp;
            return *this;
        }

        BasicIterator operator++(int)
        {
            BasicIterator tmp = *this;
            ++m_pp;
            return tmp;
        }

        BasicIterator& operator--()
        {
            --m_pp;
            return *this;
        }

        BasicIterator operator--(int)
        {
            BasicIterator tmp = *this;
            --m_pp;
            return tmp;
        }

        bool operator==(const BasicIterator& other) const { return m_pp == other.m_pp; }

        bool operator!=(const BasicIterator& other) const { return m_pp != other.m_pp; }
    };

    using iterator = BasicIterator<false>;
    using const_iterator = BasicIterator<true>;

    Map() = default;

    ~Map()
    {
        clear();
        free(static_cast<void*>(m_data));
    }

    Map(const Map& other)
    {
        if (other.m_size > 0) {
            reserve(other.m_size);
            for (size_t i = 0; i < other.m_size; ++i) {
                m_data[i] = allocate_node(*other.m_data[i]);
            }
            m_size = other.m_size;
        }
    }

    template<typename InputIt>
    Map(InputIt first, InputIt last)
    {
        for (; first != last; ++first) {
            insert(first->first, first->second);
        }
    }

    Map(std::initializer_list<value_type> init)
    {
        reserve(init.size());
        for (const auto& item : init) {
            insert(item.first, item.second);
        }
    }

    Map(Map&& other) noexcept :
        m_data(atl::exchange(other.m_data, nullptr)),
        m_size(atl::exchange(other.m_size, 0)),
        m_capacity(atl::exchange(other.m_capacity, 0))
    {
    }

    Map& operator=(const Map& other)
    {
        if (this != &other) {
            clear();
            if (other.m_size > 0) {
                reserve(other.m_size);
                for (size_t i = 0; i < other.m_size; ++i) {
                    m_data[i] = allocate_node(*other.m_data[i]);
                }
                m_size = other.m_size;
            }
        }
        return *this;
    }

    Map& operator=(Map&& other) noexcept
    {
        if (this != &other) {
            clear();
            free(static_cast<void*>(m_data));
            m_data = atl::exchange(other.m_data, nullptr);
            m_size = atl::exchange(other.m_size, 0);
            m_capacity = atl::exchange(other.m_capacity, 0);
        }
        return *this;
    }

    Map& operator=(std::initializer_list<value_type> init)
    {
        clear();
        reserve(init.size());
        for (const auto& item : init) {
            insert(item.first, item.second);
        }
        return *this;
    }

    [[nodiscard]] iterator begin() { return iterator(m_data); }

    [[nodiscard]] iterator end() { return iterator(m_data + m_size); }

    [[nodiscard]] const_iterator begin() const { return const_iterator(m_data); }

    [[nodiscard]] const_iterator end() const { return const_iterator(m_data + m_size); }

    [[nodiscard]] const_iterator cbegin() const { return const_iterator(m_data); }

    [[nodiscard]] const_iterator cend() const { return const_iterator(m_data + m_size); }

    [[nodiscard]] constexpr size_t size() const { return m_size; }

    [[nodiscard]] constexpr size_t capacity() const { return m_capacity; }

    [[nodiscard]] constexpr bool empty() const { return m_size == 0; }

    void reserve(const size_t new_capacity)
    {
        if (new_capacity > m_capacity) {
            auto** new_data = atl::aligned_allocate<value_type*>(new_capacity);
            always_assert(new_data);
            for (size_t i = 0; i < m_size; ++i) {
                new_data[i] = m_data[i];
            }
            free(static_cast<void*>(m_data));
            m_data = new_data;
            m_capacity = new_capacity;
        }
    }

    void clear()
    {
        for (size_t i = 0; i < m_size; ++i) {
            destroy_node(m_data[i]);
        }
        m_size = 0;
    }

    [[nodiscard]] iterator find(const K& key)
    {
        const size_t idx = lower_bound_index(key);
        return is_match(idx, key) ? iterator(m_data + idx) : end();
    }

    [[nodiscard]] const_iterator find(const K& key) const
    {
        const size_t idx = lower_bound_index(key);
        return is_match(idx, key) ? const_iterator(m_data + idx) : end();
    }

    template<typename V>
    atl::Pair<iterator, bool> insert(const K& key, V&& value)
    {
        const size_t idx = lower_bound_index(key);
        if (is_match(idx, key)) {
            return atl::make_pair(iterator(m_data + idx), false);
        }
        ensure_capacity(m_size + 1);
        make_room_at(idx);
        m_data[idx] = allocate_node(key, atl::forward<V>(value));
        ++m_size;
        return atl::make_pair(iterator(m_data + idx), true);
    }

    template<typename... Args>
    atl::Pair<iterator, bool> emplace(const K& key, Args&&... args)
    {
        const size_t idx = lower_bound_index(key);
        if (is_match(idx, key)) {
            return atl::make_pair(iterator(m_data + idx), false);
        }
        ensure_capacity(m_size + 1);
        make_room_at(idx);
        m_data[idx] = allocate_node_emplace(key, atl::forward<Args>(args)...);
        ++m_size;
        return atl::make_pair(iterator(m_data + idx), true);
    }

    template<typename V>
    [[nodiscard]] iterator insert_or_assign(const K& key, V&& value)
    {
        const size_t idx = lower_bound_index(key);
        if (is_match(idx, key)) {
            m_data[idx]->second = atl::forward<V>(value);
            return iterator(m_data + idx);
        }
        ensure_capacity(m_size + 1);
        make_room_at(idx);
        m_data[idx] = allocate_node(key, atl::forward<V>(value));
        ++m_size;
        return iterator(m_data + idx);
    }

    [[nodiscard]] T& operator[](const K& key)
    {
        auto result = insert(key, T{});
        return result.first->second;
    }

    [[nodiscard]] Option<T&> at(const K& key)
    {
        auto it = find(key);
        if (it == end()) {
            return None;
        }
        return Option<T&>(it->second);
    }

    [[nodiscard]] Option<const T&> at(const K& key) const
    {
        const auto it = find(key);
        if (it == end()) {
            return None;
        }
        return Option<const T&>(it->second);
    }

    [[nodiscard]] bool contains(const K& key) const { return find(key) != end(); }

    void erase(const K& key)
    {
        const iterator it = find(key);
        if (it != end()) {
            erase(it);
        }
    }

    iterator erase(const iterator pos)
    {
        if (pos.m_pp < m_data || pos.m_pp >= m_data + m_size) {
            return end();
        }

        auto idx = static_cast<size_t>(pos.m_pp - m_data);
        destroy_node(m_data[idx]);

        for (size_t i = idx; i < m_size - 1; ++i) {
            m_data[i] = m_data[i + 1];
        }

        --m_size;

        if (idx < m_size) {
            return iterator(m_data + idx);
        }
        return end();
    }

    void pop_back()
    {
        if (m_size > 0) {
            --m_size;
            destroy_node(m_data[m_size]);
        }
    }

private:
    value_type** m_data = nullptr;
    size_t m_size = 0;
    size_t m_capacity = 0;

    template<typename... Args>
    [[nodiscard]] static value_type* allocate_node(Args&&... args)
    {
        auto* node = atl::aligned_allocate<value_type>(1);
        always_assert(node);
        new (static_cast<void*>(node)) value_type(atl::forward<Args>(args)...);
        return node;
    }

    template<typename... Args>
    [[nodiscard]] static value_type* allocate_node_emplace(const K& key, Args&&... args)
    {
        auto* node = atl::aligned_allocate<value_type>(1);
        always_assert(node);
        new (static_cast<void*>(node)) value_type(key, atl::in_place, atl::forward<Args>(args)...);
        return node;
    }

    static void destroy_node(value_type* node)
    {
        node->~value_type();
        free(static_cast<void*>(node));
    }

    [[nodiscard]] static constexpr bool keys_equal(const K& a, const K& b)
    {
        return !(a < b) && !(b < a);
    }

    [[nodiscard]] constexpr bool is_match(const size_t idx, const K& key) const
    {
        return idx < m_size && keys_equal(key, m_data[idx]->first);
    }

    void make_room_at(const size_t idx)
    {
        for (size_t i = m_size; i > idx; --i) {
            m_data[i] = m_data[i - 1];
        }
    }

    [[nodiscard]] size_t lower_bound_index(const K& key) const
    {
        size_t low = 0;
        size_t high = m_size;

        while (low < high) {
            size_t mid = low + (high - low) / 2;
            if (m_data[mid]->first < key) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }

        return low;
    }

    void ensure_capacity(const size_t required)
    {
        if (required > m_capacity) {
            size_t new_capacity = m_capacity == 0 ? 4 : m_capacity * 2;
            while (new_capacity < required) {
                new_capacity *= 2;
            }
            reserve(new_capacity);
        }
    }
};

template<typename K, typename T>
using SortedMap = Map<K, T>;

} // namespace atl
