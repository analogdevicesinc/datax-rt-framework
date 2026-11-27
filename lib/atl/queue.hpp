/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/fwassert.hpp"
#include "atl/option.hpp"
#include "atl/type_traits.hpp"
#include "atl/utility.hpp"

namespace atl {

template<typename T, size_t BlockSize = 16>
class Queue
{
    struct Block
    {
        alignas(T) unsigned char storage[sizeof(T) * BlockSize];
        Block* next = nullptr;

        constexpr T* data() noexcept { return reinterpret_cast<T*>(storage); }

        [[nodiscard]] constexpr const T* data() const noexcept
        {
            return reinterpret_cast<const T*>(storage);
        }
    };

    Block* head_ = nullptr;
    Block* tail_ = nullptr;
    Block* free_ = nullptr;
    size_t head_idx_ = 0;
    size_t tail_idx_ = 0;
    size_t size_ = 0;

    constexpr Block* allocBlock()
    {
        if (free_) {
            Block* b = free_;
            free_ = nullptr;
            b->next = nullptr;
            return b;
        }
        return new Block{};
    }

    constexpr void freeBlock(Block* b) noexcept
    {
        if (!free_) {
            free_ = b;
            b->next = nullptr;
        } else {
            delete b;
        }
    }

    constexpr void destroyAll()
    {
        if constexpr (!atl::is_trivially_destructible_v<T>) {
            while (head_) {
                size_t end = (head_ == tail_) ? tail_idx_ : BlockSize;
                for (size_t i = head_idx_; i < end; ++i) {
                    head_->data()[i].~T();
                }
                Block* next = head_->next;
                delete head_;
                head_ = next;
                head_idx_ = 0;
            }
        } else {
            while (head_) {
                Block* next = head_->next; // NOLINT: warns next might be null
                delete head_;
                head_ = next;
            }
        }
        tail_ = nullptr;
        head_idx_ = tail_idx_ = size_ = 0;
    }

public:
    constexpr Queue() noexcept = default;

    constexpr ~Queue()
    {
        destroyAll();
        delete free_;
    }

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    constexpr Queue(Queue&& other) noexcept :
        head_(atl::exchange(other.head_, nullptr)),
        tail_(atl::exchange(other.tail_, nullptr)),
        free_(atl::exchange(other.free_, nullptr)),
        head_idx_(atl::exchange(other.head_idx_, 0)),
        tail_idx_(atl::exchange(other.tail_idx_, 0)),
        size_(atl::exchange(other.size_, 0))
    {
    }

    constexpr Queue& operator=(Queue&& other) noexcept
    {
        if (this != &other) {
            destroyAll();
            delete free_;
            head_ = atl::exchange(other.head_, nullptr);
            tail_ = atl::exchange(other.tail_, nullptr);
            free_ = atl::exchange(other.free_, nullptr);
            head_idx_ = atl::exchange(other.head_idx_, 0);
            tail_idx_ = atl::exchange(other.tail_idx_, 0);
            size_ = atl::exchange(other.size_, 0);
        }
        return *this;
    }

    [[nodiscard]] constexpr size_t size() const noexcept { return size_; }

    [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }

    [[nodiscard]] constexpr Option<T&> front() noexcept
    {
        if (size_ == 0) {
            return None;
        }
        return head_->data()[head_idx_];
    }

    [[nodiscard]] constexpr Option<const T&> front() const noexcept
    {
        if (size_ == 0) {
            return None;
        }
        return head_->data()[head_idx_];
    }

    template<typename... Args>
    constexpr T& emplace(Args&&... args)
    {
        if (!tail_ || tail_idx_ == BlockSize) {
            Block* b = allocBlock();
            if (tail_) {
                tail_->next = b;
            } else {
                head_ = b;
            }
            tail_ = b;
            tail_idx_ = 0;
        }
        T* ptr = tail_->data() + tail_idx_++;
        new (ptr) T(atl::forward<Args>(args)...);
        ++size_;
        return *ptr;
    }

    constexpr void push(const T& value) { emplace(value); }

    constexpr void push(T&& value) { emplace(atl::move(value)); }

    constexpr Option<T> pop()
    {
        if (empty()) {
            return None;
        }

        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage) - head_ non-null when !empty()
        Option<T> result(atl::move(head_->data()[head_idx_]));

        if constexpr (!atl::is_trivially_destructible_v<T>) {
            head_->data()[head_idx_].~T();
        }
        ++head_idx_;
        --size_;

        if (head_idx_ == BlockSize) {
            Block* old = head_;
            head_ = head_->next;
            head_idx_ = 0;
            if (!head_) {
                tail_ = nullptr;
                tail_idx_ = 0;
            }
            freeBlock(old);
        } else if (head_ == tail_ && head_idx_ == tail_idx_) {
            freeBlock(head_);
            head_ = tail_ = nullptr;
            head_idx_ = tail_idx_ = 0;
        }

        return result;
    }

    constexpr void clear() { destroyAll(); }
};

} // namespace atl
