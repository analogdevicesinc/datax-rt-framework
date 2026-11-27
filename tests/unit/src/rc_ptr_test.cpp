/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/memory.hpp"
#include "framework/test_entry.hpp"

using namespace atl;
using namespace testing;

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

} // anonymous namespace

// =============================================================================
// Construction Tests
// =============================================================================

TEST_CASE(rc_ptr_default_and_nullptr_construction)
{
    RcPtr<int> ptr1;
    RcPtr<int> ptr2(nullptr);

    ASSERT_NULL(ptr1.get());
    ASSERT_NULL(ptr2.get());
    ASSERT_FALSE(ptr1);
    ASSERT_FALSE(ptr2);
    ASSERT_EQ(ptr1.use_count(), 0u);
    ASSERT_EQ(ptr2.use_count(), 0u);
}

TEST_CASE(rc_ptr_from_raw_pointer)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        ASSERT_NOT_NULL(ptr.get());
        ASSERT_TRUE(ptr);
        ASSERT_EQ(ptr->value, 42);
        ASSERT_EQ(ptr.use_count(), 1u);
        ASSERT_TRUE(ptr.unique());
        ASSERT_EQ(construction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Copy Semantics Tests
// =============================================================================

TEST_CASE(rc_ptr_copy_construction)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));

        RcPtr<TrackedNoCopy> ptr2(ptr1); // NOLINT
        ASSERT_EQ(ptr1.use_count(), 2u);
        ASSERT_EQ(ptr2.use_count(), 2u);
        ASSERT_EQ(ptr1.get(), ptr2.get());
        ASSERT_FALSE(ptr1.unique());
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(rc_ptr_copy_assignment)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(10));
        RcPtr<TrackedNoCopy> ptr2(new TrackedNoCopy(20));

        ptr2 = ptr1;
        ASSERT_EQ(ptr1.use_count(), 2u);
        ASSERT_EQ(ptr1.get(), ptr2.get());
        ASSERT_EQ(ptr1->value, 10);
        ASSERT_EQ(destruction_count(), 1); // Old ptr2 object destroyed
    }
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(rc_ptr_self_copy_assignment)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        TrackedNoCopy* raw = ptr.get();

        // Assign through a reference alias so clang's -Wself-assign-overloaded
        // does not reject the intentional self-copy.
        RcPtr<TrackedNoCopy>& ptr_alias = ptr;
        ptr = ptr_alias;
        ASSERT_EQ(ptr.get(), raw);
        ASSERT_EQ(ptr.use_count(), 1u);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Move Semantics Tests
// =============================================================================

TEST_CASE(rc_ptr_move_construction)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));
        TrackedNoCopy* raw = ptr1.get();

        RcPtr<TrackedNoCopy> ptr2(atl::move(ptr1));
        ASSERT_NULL(ptr1.get()); // NOLINT
        ASSERT_EQ(ptr1.use_count(), 0u);
        ASSERT_EQ(ptr2.get(), raw);
        ASSERT_EQ(ptr2.use_count(), 1u);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(rc_ptr_move_assignment)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(10));
        RcPtr<TrackedNoCopy> ptr2(new TrackedNoCopy(20));
        TrackedNoCopy* raw1 = ptr1.get();

        ptr2 = atl::move(ptr1);
        ASSERT_NULL(ptr1.get()); // NOLINT
        ASSERT_EQ(ptr2.get(), raw1);
        ASSERT_EQ(ptr2.use_count(), 1u);
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(rc_ptr_self_move_assignment)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));
        TrackedNoCopy* raw = ptr.get();

        ptr = atl::move(ptr);
        ASSERT_EQ(ptr.get(), raw);
        ASSERT_EQ(ptr.use_count(), 1u);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Reference Counting Tests
// =============================================================================

TEST_CASE(rc_ptr_reference_counting)
{
    reset_counters();
    RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));
    {
        RcPtr<TrackedNoCopy> ptr2(ptr1); // NOLINT
        RcPtr<TrackedNoCopy> ptr3(ptr2); // NOLINT
        ASSERT_EQ(ptr1.use_count(), 3u);
        ASSERT_EQ(destruction_count(), 0);
    }
    // ptr2 and ptr3 destroyed, but object still alive
    ASSERT_EQ(ptr1.use_count(), 1u);
    ASSERT_EQ(destruction_count(), 0);
}

// =============================================================================
// Reset Tests
// =============================================================================

TEST_CASE(rc_ptr_reset)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(10));

        // Reset to nullptr
        ptr.reset();
        ASSERT_FALSE(ptr);
        ASSERT_EQ(ptr.use_count(), 0u);
        ASSERT_EQ(destruction_count(), 1);

        // Reset to new pointer
        ptr.reset(new TrackedNoCopy(20));
        ASSERT_EQ(ptr->value, 20);
        ASSERT_EQ(ptr.use_count(), 1u);
    }
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(rc_ptr_reset_shared)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42));
        RcPtr<TrackedNoCopy> ptr2(ptr1);
        ASSERT_EQ(ptr1.use_count(), 2u);

        // Reset one copy - object survives
        ptr1.reset();
        ASSERT_NULL(ptr1.get());
        ASSERT_EQ(ptr2.use_count(), 1u);
        ASSERT_EQ(ptr2->value, 42);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(rc_ptr_reset_with_custom_deleter)
{
    g_custom_delete_count = 0;
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(10));
        ptr.reset(new TrackedNoCopy(20), CustomDeleter{});
        ASSERT_EQ(ptr->value, 20);
    }
    ASSERT_EQ(g_custom_delete_count, 1);
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(rc_ptr_nullptr_assignment)
{
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr(new TrackedNoCopy(42));

        ptr = nullptr;
        ASSERT_FALSE(ptr);
        ASSERT_EQ(ptr.use_count(), 0u);
        ASSERT_EQ(destruction_count(), 1);
    }
}

// =============================================================================
// Comparison Operators Tests
// =============================================================================

TEST_CASE(rc_ptr_comparison_operators)
{
    RcPtr<int> empty;
    RcPtr<int> ptr1(new int(42));
    RcPtr<int> ptr2(ptr1); // NOLINT
    RcPtr<int> ptr3(new int(42));

    ASSERT_TRUE(empty == nullptr);
    ASSERT_FALSE(ptr1 == nullptr);
    ASSERT_TRUE(ptr1 == ptr2); // Same object
    ASSERT_FALSE(ptr1 == ptr3); // Different objects, same value
}

// =============================================================================
// make_rc Tests
// =============================================================================

TEST_CASE(rc_ptr_make_rc)
{
    reset_counters();
    {
        auto ptr1 = make_rc<TrackedNoCopy>();
        ASSERT_EQ(ptr1->value, 0);
        ASSERT_EQ(ptr1.use_count(), 1u);

        auto ptr2 = make_rc<TrackedNoCopy>(42);
        ASSERT_EQ(ptr2->value, 42);

        auto ptr3 = make_rc<TrackedNoCopy>(10, 20);
        ASSERT_EQ(ptr3->value, 30);

        ASSERT_EQ(construction_count(), 3);
    }
    ASSERT_EQ(destruction_count(), 3);
}

// =============================================================================
// Custom Deleter Tests
// =============================================================================

TEST_CASE(rc_ptr_custom_deleter)
{
    g_custom_delete_count = 0;
    reset_counters();
    {
        RcPtr<TrackedNoCopy> ptr1(new TrackedNoCopy(42), CustomDeleter{});
        {
            RcPtr<TrackedNoCopy> ptr2(ptr1); // NOLINT
            RcPtr<TrackedNoCopy> ptr3(ptr1); // NOLINT
            ASSERT_EQ(ptr1.use_count(), 3u);
            ASSERT_EQ(g_custom_delete_count, 0);
        }
        ASSERT_EQ(ptr1.use_count(), 1u);
        ASSERT_EQ(g_custom_delete_count, 0);
    }
    ASSERT_EQ(g_custom_delete_count, 1);
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Polymorphism / Derived-to-Base Tests
// =============================================================================

TEST_CASE(rc_ptr_derived_to_base_copy)
{
    RcPtr<Derived> derived(new Derived(42));

    RcPtr<Base> base(derived);
    ASSERT_EQ(derived.use_count(), 2u);
    ASSERT_EQ(base.use_count(), 2u);
    ASSERT_EQ(base->getValue(), 42);

    // Copy assignment
    RcPtr<Derived> derived2(new Derived(99));
    RcPtr<Base> base2;
    base2 = derived2;
    ASSERT_EQ(derived2.use_count(), 2u);
    ASSERT_EQ(base2->getValue(), 99);
}

TEST_CASE(rc_ptr_derived_to_base_move)
{
    RcPtr<Derived> derived(new Derived(42));
    Derived* raw = derived.get();

    RcPtr<Base> base(atl::move(derived));
    ASSERT_NULL(derived.get());
    ASSERT_EQ(base.get(), raw);
    ASSERT_EQ(base.use_count(), 1u);
    ASSERT_EQ(base->getValue(), 42);

    // Move assignment
    RcPtr<Derived> derived2(new Derived(99));
    RcPtr<Base> base2;
    base2 = atl::move(derived2);
    ASSERT_NULL(derived2.get());
    ASSERT_EQ(base2->getValue(), 99);
}

TEST_CASE(rc_ptr_make_rc_to_base)
{
    RcPtr<Base> base = make_rc<Derived>(789);
    ASSERT_EQ(base->getValue(), 789);
    ASSERT_EQ(base.use_count(), 1u);
}

// =============================================================================
// Accessor Tests
// =============================================================================

TEST_CASE(rc_ptr_accessors)
{
    RcPtr<Point> ptr(new Point{.x = 3, .y = 4});

    // operator*
    ASSERT_EQ((*ptr).x, 3);

    // operator->
    ASSERT_EQ(ptr->y, 4);
    ASSERT_EQ(ptr->sum(), 7);

    // Modification
    ptr->x = 10;
    ASSERT_EQ(ptr->sum(), 14);

    // Const access
    const RcPtr<Point>& const_ref = ptr;
    ASSERT_EQ(const_ref->sum(), 14);
}
