/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>

#include "atl/memory.hpp"
#include "framework/test_entry.hpp"

using namespace testing;
using namespace atl;

// =============================================================================
// Custom Deleters for Testing
// =============================================================================

namespace {

int g_custom_delete_count = 0;

struct CustomDeleter
{
    void operator()(TrackedNoCopy* ptr) const
    {
        g_custom_delete_count++;
        delete ptr;
    }
};

struct StatefulDeleter
{
    int id;

    explicit StatefulDeleter(int i = 0) : id(i) {}

    void operator()(TrackedNoCopy* ptr) const { delete ptr; }
};

struct RequiredArgDeleter
{
    int marker;

    explicit RequiredArgDeleter(int m) : marker(m) {}

    RequiredArgDeleter() = delete;

    void operator()(TrackedNoCopy* ptr) const { delete ptr; }
};

int g_array_destruct_count = 0;

struct ArrayTracked
{
    ArrayTracked() = default;

    ~ArrayTracked() { g_array_destruct_count++; }
};

} // anonymous namespace

// =============================================================================
// Construction Tests
// =============================================================================

TEST_CASE(unique_ptr_default_and_nullptr_construction)
{
    UniquePtr<int> ptr1;
    UniquePtr<int> ptr2(nullptr);

    ASSERT_NULL(ptr1.get());
    ASSERT_NULL(ptr2.get());
    ASSERT_FALSE(ptr1);
    ASSERT_FALSE(ptr2);
}

TEST_CASE(unique_ptr_raw_pointer_construction)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        ASSERT_NOT_NULL(ptr.get());
        ASSERT_TRUE(ptr);
        ASSERT_EQ(ptr->value, 42);
        ASSERT_EQ(construction_count(), 1);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(unique_ptr_custom_deleter)
{
    g_custom_delete_count = 0;
    reset_counters();
    {
        CustomDeleter deleter;
        UniquePtr<TrackedNoCopy, CustomDeleter> ptr(new TrackedNoCopy(42), deleter);
        ASSERT_NOT_NULL(ptr.get());
        ASSERT_EQ(ptr->value, 42);
    }
    ASSERT_EQ(g_custom_delete_count, 1);
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Move Semantics Tests
// =============================================================================

TEST_CASE(unique_ptr_move_construction)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));
        TrackedNoCopy* raw = ptr1.get();

        UniquePtr<TrackedNoCopy> ptr2(atl::move(ptr1));
        ASSERT_NULL(ptr1.get()); // NOLINT
        ASSERT_FALSE(ptr1);
        ASSERT_EQ(ptr2.get(), raw);
        ASSERT_EQ(ptr2->value, 42);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(unique_ptr_move_assignment)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr1(new TrackedNoCopy(10));
        UniquePtr<TrackedNoCopy> ptr2(new TrackedNoCopy(20));
        UniquePtr<TrackedNoCopy> ptr3;

        TrackedNoCopy* raw1 = ptr1.get();

        // Move to non-empty (destroys old)
        ptr2 = atl::move(ptr1);
        ASSERT_NULL(ptr1.get()); // NOLINT
        ASSERT_EQ(ptr2.get(), raw1);
        ASSERT_EQ(ptr2->value, 10);
        ASSERT_EQ(destruction_count(), 1);

        // Move to empty
        ptr3 = atl::move(ptr2);
        ASSERT_NULL(ptr2.get()); // NOLINT
        ASSERT_EQ(ptr3->value, 10);
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(unique_ptr_self_move_assignment)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        TrackedNoCopy* raw = ptr.get();

        ptr = atl::move(ptr);
        ASSERT_EQ(ptr.get(), raw);
        ASSERT_EQ(ptr->value, 42);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(unique_ptr_nullptr_assignment)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        ASSERT_TRUE(ptr);

        ptr = nullptr;
        ASSERT_FALSE(ptr);
        ASSERT_NULL(ptr.get());
        ASSERT_EQ(destruction_count(), 1);
    }
}

TEST_CASE(unique_ptr_no_object_move_on_ptr_move)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));
        UniquePtr<TrackedNoCopy> ptr2(atl::move(ptr1));
        ASSERT_EQ(move_count(), 0);
    }
}

// =============================================================================
// Release and Reset Tests
// =============================================================================

TEST_CASE(unique_ptr_release)
{
    reset_counters();
    TrackedNoCopy* raw = nullptr;
    {
        UniquePtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        raw = ptr.release();

        ASSERT_NULL(ptr.get());
        ASSERT_FALSE(ptr);
        ASSERT_NOT_NULL(raw);
        ASSERT_EQ(raw->value, 42);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 0);
    delete raw;
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(unique_ptr_reset)
{
    reset_counters();
    {
        UniquePtr<TrackedNoCopy> ptr(new TrackedNoCopy(10));

        // Reset to nullptr
        ptr.reset();
        ASSERT_FALSE(ptr);
        ASSERT_EQ(destruction_count(), 1);

        // Reset on already-empty is safe
        ptr.reset();
        ASSERT_EQ(destruction_count(), 1);

        // Reset to new pointer
        ptr.reset(new TrackedNoCopy(20));
        ASSERT_EQ(ptr->value, 20);
        ASSERT_EQ(construction_count(), 2);
    }
    ASSERT_EQ(destruction_count(), 2);
}

// =============================================================================
// Accessor Tests
// =============================================================================

TEST_CASE(unique_ptr_accessors)
{
    UniquePtr<Point> ptr(new Point{.x = 3, .y = 4});

    // get()
    ASSERT_NOT_NULL(ptr.get());

    // operator*
    ASSERT_EQ((*ptr).x, 3);

    // operator->
    ASSERT_EQ(ptr->y, 4); // NOLINT
    ASSERT_EQ(ptr->sum(), 7);

    // Modification through accessors
    ptr->x = 10;
    ASSERT_EQ(ptr->sum(), 14);

    // Const access
    const UniquePtr<Point>& const_ref = ptr;
    ASSERT_EQ(const_ref->sum(), 14);
}

TEST_CASE(unique_ptr_get_deleter)
{
    StatefulDeleter deleter(123);
    UniquePtr<TrackedNoCopy, StatefulDeleter> ptr(new TrackedNoCopy(42), deleter);

    ASSERT_EQ(ptr.get_deleter().id, 123);
    ptr.get_deleter().id = 456;
    ASSERT_EQ(ptr.get_deleter().id, 456);

    const auto& const_ptr = ptr;
    ASSERT_EQ(const_ptr.get_deleter().id, 456);
}

// =============================================================================
// make_unique Tests
// =============================================================================

TEST_CASE(unique_ptr_make_unique)
{
    reset_counters();
    {
        auto ptr1 = make_unique<TrackedNoCopy>();
        ASSERT_EQ(ptr1->value, 0);

        auto ptr2 = make_unique<TrackedNoCopy>(42);
        ASSERT_EQ(ptr2->value, 42);

        auto ptr3 = make_unique<TrackedNoCopy>(10, 20);
        ASSERT_EQ(ptr3->value, 30);

        ASSERT_EQ(construction_count(), 3);
    }
    ASSERT_EQ(destruction_count(), 3);
}

// =============================================================================
// Deleter Variants Tests
// =============================================================================

TEST_CASE(unique_ptr_free_deleter)
{
    int* raw = static_cast<int*>(malloc(sizeof(int)));
    *raw = 42;

    {
        UniquePtr<int, free_deleter<int>> ptr(raw);
        ASSERT_TRUE(ptr);
        ASSERT_EQ(*ptr, 42);
    }
}

TEST_CASE(unique_ptr_array_deleter)
{
    g_array_destruct_count = 0;
    {
        auto* arr = new ArrayTracked[5];
        default_deleter<ArrayTracked[]> deleter;
        deleter(arr);
    }
    ASSERT_EQ(g_array_destruct_count, 5);
}

TEST_CASE(unique_ptr_stateful_deleter_preserved_on_move)
{
    reset_counters();
    {
        StatefulDeleter deleter(42);
        UniquePtr<TrackedNoCopy, StatefulDeleter> ptr1(new TrackedNoCopy(10), deleter);

        // Move construction preserves deleter
        UniquePtr<TrackedNoCopy, StatefulDeleter> ptr2(atl::move(ptr1));
        ASSERT_EQ(ptr2.get_deleter().id, 42);

        // Move assignment preserves deleter
        StatefulDeleter deleter2(100);
        UniquePtr<TrackedNoCopy, StatefulDeleter> ptr3(new TrackedNoCopy(20), deleter2);
        ptr3 = atl::move(ptr2);
        ASSERT_EQ(ptr3.get_deleter().id, 42);
    }
}

TEST_CASE(unique_ptr_non_default_constructible_deleter)
{
    reset_counters();
    {
        RequiredArgDeleter deleter(999);
        UniquePtr<TrackedNoCopy, RequiredArgDeleter> ptr1(new TrackedNoCopy(42), deleter);
        ASSERT_EQ(ptr1.get_deleter().marker, 999);

        UniquePtr<TrackedNoCopy, RequiredArgDeleter> ptr2(atl::move(ptr1));
        ASSERT_EQ(ptr2.get_deleter().marker, 999);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Polymorphism / Converting Constructor Tests
// =============================================================================

TEST_CASE(unique_ptr_derived_to_base_conversion)
{
    struct Base
    {
        virtual ~Base() = default;
        [[nodiscard]] virtual int getValue() const = 0;
    };

    struct Derived : Base
    {
        int value;

        explicit Derived(int v) : value(v) {}

        [[nodiscard]] int getValue() const override { return value; }
    };

    // Converting move construction
    UniquePtr<Derived> derived = make_unique<Derived>(42);
    Derived* raw = derived.get();
    UniquePtr<Base> base(atl::move(derived));

    ASSERT_NULL(derived.get());
    ASSERT_EQ(base.get(), raw);
    ASSERT_EQ(base->getValue(), 42);

    // Converting move assignment
    UniquePtr<Derived> derived2 = make_unique<Derived>(99);
    base = atl::move(derived2);
    ASSERT_NULL(derived2.get());
    ASSERT_EQ(base->getValue(), 99);

    // Direct assignment from make_unique
    UniquePtr<Base> base2 = make_unique<Derived>(123);
    ASSERT_EQ(base2->getValue(), 123);
}

// =============================================================================
// Const Correctness Tests
// =============================================================================

TEST_CASE(unique_ptr_const_correctness)
{
    const UniquePtr<int> ptr(new int(42));

    ASSERT_NOT_NULL(ptr.get());
    ASSERT_EQ(*ptr, 42);
    ASSERT_TRUE(ptr);

    // Can modify pointee through const UniquePtr
    int* raw = ptr.get();
    *raw = 100;
    ASSERT_EQ(*ptr, 100);
}

// =============================================================================
// Array UniquePtr Tests
// =============================================================================

TEST_CASE(unique_ptr_array_specialization)
{
    // Default and nullptr construction
    {
        UniquePtr<int[]> ptr1;
        UniquePtr<int[]> ptr2(nullptr);
        ASSERT_NULL(ptr1.get());
        ASSERT_NULL(ptr2.get());
        ASSERT_FALSE(ptr1);
        ASSERT_FALSE(ptr2);
    }

    // Raw pointer construction with destruction counting
    g_array_destruct_count = 0;
    {
        UniquePtr<ArrayTracked[]> arr(new ArrayTracked[5]);
        ASSERT_NOT_NULL(arr.get());
        ASSERT_TRUE(arr);
    }
    ASSERT_EQ(g_array_destruct_count, 5);

    // operator[] read/write
    {
        UniquePtr<int[]> arr(new int[5]);
        for (size_t i = 0; i < 5; ++i) {
            arr[i] = static_cast<int>(i * 10);
        }
        ASSERT_EQ(arr[0], 0);
        ASSERT_EQ(arr[1], 10);
        ASSERT_EQ(arr[2], 20);
        ASSERT_EQ(arr[3], 30);
        ASSERT_EQ(arr[4], 40);
    }

    // Move construction
    g_array_destruct_count = 0;
    {
        UniquePtr<ArrayTracked[]> arr1(new ArrayTracked[3]);
        ArrayTracked* raw = arr1.get();
        UniquePtr<ArrayTracked[]> arr2(atl::move(arr1));
        ASSERT_NULL(arr1.get());
        ASSERT_EQ(arr2.get(), raw);
        ASSERT_EQ(g_array_destruct_count, 0);
    }
    ASSERT_EQ(g_array_destruct_count, 3);

    // Move assignment
    g_array_destruct_count = 0;
    {
        UniquePtr<ArrayTracked[]> arr1(new ArrayTracked[2]);
        UniquePtr<ArrayTracked[]> arr2(new ArrayTracked[3]);
        ArrayTracked* raw1 = arr1.get();
        arr2 = atl::move(arr1);
        ASSERT_NULL(arr1.get());
        ASSERT_EQ(arr2.get(), raw1);
        ASSERT_EQ(g_array_destruct_count, 3);
    }
    ASSERT_EQ(g_array_destruct_count, 5);

    // release()
    g_array_destruct_count = 0;
    {
        UniquePtr<ArrayTracked[]> arr(new ArrayTracked[4]);
        ArrayTracked* raw = arr.release();
        ASSERT_NULL(arr.get());
        ASSERT_NOT_NULL(raw);
        ASSERT_EQ(g_array_destruct_count, 0);
        delete[] raw;
    }
    ASSERT_EQ(g_array_destruct_count, 4);

    // reset()
    g_array_destruct_count = 0;
    {
        UniquePtr<ArrayTracked[]> arr(new ArrayTracked[2]);
        arr.reset();
        ASSERT_FALSE(arr);
        ASSERT_EQ(g_array_destruct_count, 2);
        arr.reset(new ArrayTracked[3]);
        ASSERT_TRUE(arr);
    }
    ASSERT_EQ(g_array_destruct_count, 5);

    // Custom deleter
    {
        static int custom_count = 0;
        custom_count = 0;

        struct ArrayDeleter
        {
            void operator()(int* ptr) const
            {
                custom_count++;
                delete[] ptr;
            }
        };

        {
            ArrayDeleter deleter;
            UniquePtr<int[], ArrayDeleter> arr(new int[5], deleter);
            arr[0] = 42;
            ASSERT_EQ(arr[0], 42);
        }
        ASSERT_EQ(custom_count, 1);
    }
}

TEST_CASE(unique_ptr_make_unique_array)
{
    // Basic array creation and destruction
    g_array_destruct_count = 0;
    {
        auto arr = make_unique<ArrayTracked[]>(5);
        ASSERT_NOT_NULL(arr.get());
        ASSERT_TRUE(arr);
    }
    ASSERT_EQ(g_array_destruct_count, 5);

    // Value initialization (zeros for POD)
    {
        auto arr = make_unique<int[]>(10);
        for (size_t i = 0; i < 10; ++i) {
            ASSERT_EQ(arr[i], 0); // NOLINT(clang-analyzer-core.uninitialized.Assign)
        }
    }

    // Subscript access
    {
        auto arr = make_unique<int[]>(5);
        arr[2] = 42;
        ASSERT_EQ(arr[2], 42);
    }

    // Move semantics
    {
        auto arr1 = make_unique<int[]>(5);
        arr1[0] = 100;
        int* raw = arr1.get();
        auto arr2 = atl::move(arr1);
        ASSERT_NULL(arr1.get());
        ASSERT_EQ(arr2.get(), raw);
        ASSERT_EQ(arr2[0], 100);
    }
}
