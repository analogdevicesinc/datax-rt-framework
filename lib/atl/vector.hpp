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

template<typename T>
class Vector
{
public:
    using iterator = T*;
    using const_iterator = const T*;

    // Constructor
    Vector() = default;

    explicit Vector(size_t count) : m_capacity(count), m_size(count)
    {
        if (count > 0) {
            m_data = atl::aligned_allocate<T>(count);
            always_assert(m_data);
            for (size_t i = 0; i < count; ++i) {
                new (static_cast<void*>(&m_data[i])) T();
            }
        }
    }

    Vector(size_t count, const T& value) : m_capacity(count), m_size(count)
    {
        if (count > 0) {
            m_data = atl::aligned_allocate<T>(count);
            always_assert(m_data);
            for (size_t i = 0; i < count; ++i) {
                new (static_cast<void*>(&m_data[i])) T(value);
            }
        }
    }

    Vector(std::initializer_list<T> init) : m_capacity(init.size()), m_size(init.size())
    {
        if (m_size > 0) {
            m_data = atl::aligned_allocate<T>(m_size);
            always_assert(m_data);
            size_t index = 0;
            for (const auto& item : init) {
                new (static_cast<void*>(&m_data[index++])) T(item);
            }
        }
    }

    template<typename InputIt>
    Vector(InputIt first, InputIt last)
        requires(!atl::is_integral_v<InputIt>)
    {
        for (; first != last; ++first) {
            push_back(*first);
        }
    }

    Vector(const Vector<T>& other) : m_capacity(other.size()), m_size(other.size())
    {
        if (m_size > 0U) {
            m_data = atl::aligned_allocate<T>(m_capacity);
            always_assert(m_data);
            for (size_t i = 0U; i < m_size; i++) {
                new (static_cast<void*>(&m_data[i])) T(other.m_data[i]);
            }
        }
    }

    Vector(Vector<T>&& other) noexcept :
        m_data(atl::exchange(other.m_data, nullptr)),
        m_capacity(atl::exchange(other.m_capacity, 0)),
        m_size(atl::exchange(other.m_size, 0))
    {
    }

    Vector<T>& operator=(const Vector<T>& other)
    {
        if (this == &other) {
            return *this;
        }
        destroy_all();
        free(static_cast<void*>(m_data));
        if (other.m_size > 0) {
            m_data = atl::aligned_allocate<T>(other.size());
            always_assert(m_data);
            for (size_t i = 0; i < other.m_size; i++) {
                new (static_cast<void*>(&m_data[i])) T(other.m_data[i]);
            }
        } else {
            m_data = nullptr;
        }
        m_size = other.m_size;
        m_capacity = other.m_size;
        return *this;
    }

    Vector<T>& operator=(Vector<T>&& other) noexcept
    {
        if (this == &other) {
            return *this;
        }
        destroy_all();
        free(static_cast<void*>(m_data));
        m_data = atl::exchange(other.m_data, nullptr);
        m_capacity = atl::exchange(other.m_capacity, 0);
        m_size = atl::exchange(other.m_size, 0);
        return *this;
    }

    Vector& operator=(std::initializer_list<T> init)
    {
        clear();
        reserve(init.size());
        size_t index = 0;
        for (const auto& item : init) {
            new (static_cast<void*>(&m_data[index++])) T(item);
        }
        m_size = init.size();
        return *this;
    }

    // Destructor
    ~Vector()
    {
        destroy_all();
        free(static_cast<void*>(m_data));
    }

    iterator begin() noexcept { return m_data; }

    iterator end() noexcept { return m_data + m_size; }

    [[nodiscard]] const_iterator begin() const noexcept { return m_data; }

    [[nodiscard]] const_iterator end() const noexcept { return m_data + m_size; }

    [[nodiscard]] const_iterator cbegin() const noexcept { return begin(); }

    [[nodiscard]] const_iterator cend() const noexcept { return end(); }

    [[nodiscard]] Option<const T&> front() const noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<const T&>(m_data[0]);
    }

    [[nodiscard]] Option<const T&> back() const noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<const T&>(m_data[m_size - 1]);
    }

    [[nodiscard]] Option<T&> front() noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<T&>(m_data[0]);
    }

    [[nodiscard]] Option<T&> back() noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<T&>(m_data[m_size - 1]);
    }

    // Add an element to the end
    T& push_back(const T& value)
    {
        if (m_size == m_capacity) {
            grow();
        }
        new (static_cast<void*>(&m_data[m_size])) T(value);
        return m_data[m_size++];
    }

    T& push_back(T&& value)
    {
        if (m_size == m_capacity) {
            grow();
        }
        new (static_cast<void*>(&m_data[m_size])) T(atl::move(value));
        return m_data[m_size++];
    }

    // Construct an element in-place at the end
    template<typename... Args>
    T& emplace_back(Args&&... args)
    {
        if (m_size == m_capacity) {
            grow();
        }
        new (static_cast<void*>(&m_data[m_size])) T(atl::forward<Args>(args)...);
        return m_data[m_size++];
    }

    // Remove the last element
    void pop_back() noexcept
    {
        if (m_size > 0U) {
            --m_size;
            if constexpr (!atl::is_trivially_destructible_v<T>) {
                m_data[m_size].~T();
            }
        }
    }

    // Access an element by index
    [[nodiscard]] const T& operator[](size_t index) const noexcept
    {
        assert(m_size > index);
        return m_data[index];
    }

    [[nodiscard]] T& operator[](size_t index) noexcept
    {
        assert(m_size > index);
        return m_data[index];
    }

    [[nodiscard]] Option<T&> at(const size_t index) noexcept
    {
        if (index >= m_size) {
            return None;
        }
        return Option<T&>(m_data[index]);
    }

    [[nodiscard]] Option<const T&> at(const size_t index) const noexcept
    {
        if (index >= m_size) {
            return None;
        }
        return Option<const T&>(m_data[index]);
    }

    void reserve(size_t new_capacity)
    {
        if (new_capacity <= m_capacity) {
            return;
        }
        T* new_data = atl::aligned_allocate<T>(new_capacity);
        always_assert(new_data);
        for (size_t i = 0; i < m_size; ++i) {
            new (static_cast<void*>(&new_data[i])) T(atl::move(m_data[i]));
        }
        destroy_all();
        free(static_cast<void*>(m_data));
        m_data = new_data;
        m_capacity = new_capacity;
    }

    void shrink_to_fit()
    {
        if (m_size == 0) {
            free(static_cast<void*>(m_data));
            m_data = nullptr;
            m_capacity = 0;
            return;
        }
        if (m_capacity == m_size) {
            return;
        }
        T* new_data = atl::aligned_allocate<T>(m_size);
        always_assert(new_data);
        for (size_t i = 0; i < m_size; ++i) {
            new (static_cast<void*>(&new_data[i])) T(atl::move(m_data[i]));
        }
        destroy_all();
        free(static_cast<void*>(m_data));
        m_data = new_data;
        m_capacity = m_size;
    }

    [[nodiscard]] bool empty() const noexcept { return m_size == 0; }

    void clear() noexcept
    {
        destroy_all();
        m_size = 0;
    }

    void resize(size_t new_size)
    {
        if (new_size > m_capacity) {
            reserve(new_size);
        }
        if (new_size > m_size) {
            for (size_t i = m_size; i < new_size; ++i) {
                new (static_cast<void*>(&m_data[i])) T();
            }
        } else if (new_size < m_size) {
            destroy_range(new_size, m_size);
        }
        m_size = new_size;
    }

    void resize(size_t new_size, const T& value)
    {
        if (new_size > m_capacity) {
            reserve(new_size);
        }
        if (new_size > m_size) {
            for (size_t i = m_size; i < new_size; ++i) {
                new (static_cast<void*>(&m_data[i])) T(value);
            }
        } else if (new_size < m_size) {
            destroy_range(new_size, m_size);
        }
        m_size = new_size;
    }

    [[nodiscard]] size_t size() const noexcept { return m_size; }

    [[nodiscard]] size_t capacity() const noexcept { return m_capacity; }

    void fill(const T& value)
    {
        for (size_t i = 0; i < size(); ++i) {
            m_data[i] = value;
        }
    }

    [[nodiscard]] const_iterator find(const T& value) const
    {
        for (size_t i = 0; i < m_size; ++i) {
            if (m_data[i] == value) {
                return m_data + i;
            }
        }
        return end();
    }

    template<typename Predicate>
    [[nodiscard]] const_iterator find_if(Predicate pred) const
    {
        for (size_t i = 0; i < m_size; ++i) {
            if (pred(m_data[i])) {
                return m_data + i;
            }
        }
        return end();
    }

    [[nodiscard]] bool contains(const T& value) const { return find(value) != end(); }

    iterator erase(size_t index)
    {
        if (index >= m_size) {
            return end();
        }
        m_size--;
        for (size_t i = index; i < m_size; i++) {
            m_data[i] = atl::move(m_data[i + 1]);
        }
        if constexpr (!atl::is_trivially_destructible_v<T>) {
            m_data[m_size].~T();
        }
        return m_data + index;
    }

    iterator erase(const_iterator it) { return erase(static_cast<size_t>(it - cbegin())); }

    template<typename Predicate>
    void retain(Predicate pred)
    {
        size_t write = 0;
        for (size_t read = 0; read < m_size; ++read) {
            if (pred(m_data[read])) {
                if (write != read) {
                    m_data[write] = atl::move(m_data[read]);
                }
                ++write;
            }
        }
        destroy_range(write, m_size);
        m_size = write;
    }

    [[nodiscard]] const T* data() const noexcept { return m_data; }

    [[nodiscard]] T* data() noexcept { return m_data; }

    // Move all elements from other into this vector, leaving other empty
    void append(Vector<T>& other)
    {
        if (other.empty()) {
            return;
        }
        reserve(m_size + other.m_size);
        for (size_t i = 0; i < other.m_size; ++i) {
            new (static_cast<void*>(&m_data[m_size + i])) T(atl::move(other.m_data[i]));
        }
        m_size += other.m_size;
        other.clear();
    }

private:
    T* m_data = nullptr; // Pointer to the array
    size_t m_capacity = 0; // Total allocated memory
    size_t m_size = 0; // Current number of elements

    void destroy_range(size_t first, size_t last)
    {
        if constexpr (!atl::is_trivially_destructible_v<T>) {
            for (size_t i = first; i < last; ++i) {
                m_data[i].~T();
            }
        }
    }

    void destroy_all() { destroy_range(0, m_size); }

    void grow() { reserve(m_capacity == 0 ? 2 : m_capacity * 2); }
};

} // namespace atl
