/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/option.hpp"

#include <stdio.h>

#include "framework/test_entry.hpp"

using namespace testing;

// atl::Option<T> should be trivially copyable when T is trivially copyable
#ifndef __XTENSA__
static_assert(atl::is_trivially_copyable_v<atl::Option<int>>);
static_assert(atl::is_trivially_copyable_v<atl::Option<float>>);
static_assert(!atl::is_trivially_copyable_v<atl::Option<Tracked>>);
#endif

namespace {

struct ThrowingMoveConstruction
{
    ThrowingMoveConstruction(ThrowingMoveConstruction&&) noexcept(false) {}

    ThrowingMoveConstruction& operator=(ThrowingMoveConstruction&&) noexcept = default;
};

struct ThrowingMoveAssignment
{
    ThrowingMoveAssignment(ThrowingMoveAssignment&&) noexcept = default;

    ThrowingMoveAssignment& operator=(ThrowingMoveAssignment&&) noexcept(false) { return *this; }
};

template<typename T>
constexpr bool option_move_constructs_nothrow =
    noexcept(atl::Option<T>(atl::declval<atl::Option<T>&&>()));

template<typename T>
constexpr bool option_move_assigns_nothrow =
    noexcept(atl::declval<atl::Option<T>&>() = atl::declval<atl::Option<T>&&>());

static_assert(option_move_constructs_nothrow<int>);
static_assert(option_move_assigns_nothrow<int>);
static_assert(option_move_constructs_nothrow<Tracked>);
static_assert(option_move_assigns_nothrow<Tracked>);
static_assert(!option_move_constructs_nothrow<ThrowingMoveConstruction>);
static_assert(!option_move_assigns_nothrow<ThrowingMoveConstruction>);
static_assert(option_move_constructs_nothrow<ThrowingMoveAssignment>);
static_assert(!option_move_assigns_nothrow<ThrowingMoveAssignment>);

} // namespace

// =============================================================================
// Construction Tests
// =============================================================================

// NOLINTBEGIN

TEST_CASE(option_empty_construction)
{
    atl::Option<int> opt1;
    ASSERT_TRUE(opt1.is_none());
    ASSERT_FALSE(opt1.is_some());
    ASSERT_FALSE(opt1);

    atl::Option<int> opt2(atl::None);
    ASSERT_TRUE(opt2.is_none());
    ASSERT_FALSE(opt2.is_some());
    ASSERT_FALSE(opt2);
}

TEST_CASE(option_value_construction)
{
    atl::Option<int> opt(42);
    ASSERT_TRUE(opt.is_some());
    ASSERT_FALSE(opt.is_none());
    ASSERT_TRUE(opt);
    ASSERT_EQ(opt.get_unsafe(), 42);
}

TEST_CASE(option_move_value_construction)
{
    reset_counters();
    {
        Tracked t(42);
        ASSERT_EQ(construction_count(), 1);

        atl::Option<Tracked> opt(atl::move(t));
        ASSERT_TRUE(opt.is_some());
        ASSERT_EQ(opt.get_unsafe().value, 42);
        ASSERT_EQ(move_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(option_inplace_construction)
{
    reset_counters();
    {
        atl::Option<Tracked> opt(10, 20);
        ASSERT_TRUE(opt.is_some());
        ASSERT_EQ(opt.get_unsafe().value, 30);
        ASSERT_EQ(construction_count(), 1);
        ASSERT_EQ(copy_count(), 0);
        ASSERT_EQ(move_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Copy/Move Constructor Tests
// =============================================================================

TEST_CASE(option_copy_constructor)
{
    atl::Option<int> opt1(42);
    atl::Option<int> opt2(opt1);

    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt2.is_some());
    ASSERT_EQ(opt1.get_unsafe(), 42);
    ASSERT_EQ(opt2.get_unsafe(), 42);

    atl::Option<int> empty1;
    atl::Option<int> empty2(empty1);
    ASSERT_TRUE(empty2.is_none());
}

TEST_CASE(option_move_constructor)
{
    reset_counters();
    {
        atl::Option<Tracked> opt1(42);
        ASSERT_EQ(construction_count(), 1);

        atl::Option<Tracked> opt2(atl::move(opt1));
        ASSERT_TRUE(opt2.is_some());
        ASSERT_EQ(opt2.get_unsafe().value, 42);
        ASSERT_EQ(move_count(), 1);

        ASSERT_TRUE(opt1.is_none());
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 2);

    atl::Option<int> empty1;
    atl::Option<int> empty2(atl::move(empty1));
    ASSERT_TRUE(empty2.is_none());
    ASSERT_TRUE(empty1.is_none());
}

// =============================================================================
// Assignment Tests
// =============================================================================

TEST_CASE(option_copy_assignment)
{
    atl::Option<int> opt1(42);
    atl::Option<int> opt2;

    opt2 = opt1;
    ASSERT_TRUE(opt2.is_some());
    ASSERT_EQ(opt2.get_unsafe(), 42);

    atl::Option<int> opt3(100);
    opt3 = opt1;
    ASSERT_EQ(opt3.get_unsafe(), 42);

    atl::Option<int> opt4(200);
    atl::Option<int> empty;
    opt4 = empty;
    ASSERT_TRUE(opt4.is_none());

    atl::Option<int> opt5(55);
    // Assign through a reference alias so clang's -Wself-assign-overloaded does
    // not reject the intentional self-copy.
    atl::Option<int>& opt5_alias = opt5;
    opt5 = opt5_alias;
    ASSERT_EQ(opt5.get_unsafe(), 55);
}

TEST_CASE(option_move_assignment)
{
    reset_counters();
    {
        atl::Option<Tracked> opt1(42);
        atl::Option<Tracked> opt2;

        opt2 = atl::move(opt1);
        ASSERT_TRUE(opt2.is_some());
        ASSERT_EQ(opt2.get_unsafe().value, 42);
    }

    reset_counters();
    {
        atl::Option<Tracked> opt1(10);
        atl::Option<Tracked> opt2(20);
        opt2 = atl::move(opt1);
        ASSERT_EQ(opt2.get_unsafe().value, 10);
    }

    atl::Option<int> opt3(100);
    atl::Option<int> empty;
    opt3 = atl::move(empty);
    ASSERT_TRUE(opt3.is_none());
}

TEST_CASE(option_none_assignment)
{
    atl::Option<int> opt(42);
    ASSERT_TRUE(opt.is_some());
    ASSERT_TRUE(opt);

    opt = atl::None;
    ASSERT_TRUE(opt.is_none());
    ASSERT_FALSE(opt);

    opt = atl::None;
    ASSERT_TRUE(opt.is_none());
    ASSERT_FALSE(opt);
}

// =============================================================================
// Swap Tests
// =============================================================================

TEST_CASE(option_swap)
{
    atl::Option<int> opt1(1);
    atl::Option<int> opt2(2);
    opt1.swap(opt2);
    ASSERT_EQ(opt1.get_unsafe(), 2);
    ASSERT_EQ(opt2.get_unsafe(), 1);

    atl::Option<int> opt3(42);
    atl::Option<int> empty;
    opt3.swap(empty);
    ASSERT_TRUE(opt3.is_none());
    ASSERT_TRUE(empty.is_some());
    ASSERT_EQ(empty.get_unsafe(), 42);

    atl::Option<int> opt4;
    atl::Option<int> opt5(99);
    opt4.swap(opt5);
    ASSERT_TRUE(opt4.is_some());
    ASSERT_EQ(opt4.get_unsafe(), 99);
    ASSERT_TRUE(opt5.is_none());

    atl::Option<int> empty1;
    atl::Option<int> empty2;
    empty1.swap(empty2);
    ASSERT_TRUE(empty1.is_none());
    ASSERT_TRUE(empty2.is_none());

    atl::Option<int> self_opt(42);
    self_opt.swap(self_opt);
    ASSERT_TRUE(self_opt.is_some());
    ASSERT_EQ(self_opt.get_unsafe(), 42);

    atl::Option<int> self_empty;
    self_empty.swap(self_empty);
    ASSERT_TRUE(self_empty.is_none());
}

// =============================================================================
// Insert Tests
// =============================================================================

TEST_CASE(option_insert)
{
    atl::Option<int> opt;
    atl::Option<int> old = opt.insert(42);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 42);
    ASSERT_TRUE(old.is_none());

    old = opt.insert(100);
    ASSERT_EQ(opt.get_unsafe(), 100);
    ASSERT_TRUE(old.is_some());
    ASSERT_EQ(old.get_unsafe(), 42);

    reset_counters();
    {
        atl::Option<Tracked> tracked_opt;
        atl::Option<Tracked> tracked_old = tracked_opt.insert(10, 20);
        ASSERT_TRUE(tracked_opt.is_some());
        ASSERT_EQ(tracked_opt.get_unsafe().value, 30);
        ASSERT_TRUE(tracked_old.is_none());

        tracked_old = tracked_opt.insert(5, 5);
        ASSERT_EQ(tracked_opt.get_unsafe().value, 10);
        ASSERT_TRUE(tracked_old.is_some());
        ASSERT_EQ(tracked_old.get_unsafe().value, 30);
    }
}

// =============================================================================
// Reset Tests
// =============================================================================

TEST_CASE(option_reset)
{
    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        ASSERT_TRUE(opt.is_some());
        ASSERT_TRUE(opt);
        ASSERT_EQ(destruction_count(), 0);

        opt.reset();
        ASSERT_TRUE(opt.is_none());
        ASSERT_FALSE(opt);
        ASSERT_EQ(destruction_count(), 1);

        opt.reset();
        ASSERT_TRUE(opt.is_none());
        ASSERT_FALSE(opt);
        ASSERT_EQ(destruction_count(), 1);
    }
}

// =============================================================================
// Take Tests
// =============================================================================

TEST_CASE(option_take)
{
    atl::Option<int> opt(42);
    ASSERT_TRUE(opt);
    atl::Option<int> taken = opt.take();
    ASSERT_TRUE(opt.is_none());
    ASSERT_FALSE(opt);
    ASSERT_TRUE(taken.is_some());
    ASSERT_TRUE(taken);
    ASSERT_EQ(taken.get_unsafe(), 42);

    atl::Option<int> empty;
    ASSERT_FALSE(empty);
    atl::Option<int> taken2 = empty.take();
    ASSERT_TRUE(empty.is_none());
    ASSERT_FALSE(empty);
    ASSERT_TRUE(taken2.is_none());
    ASSERT_FALSE(taken2);

    reset_counters();
    {
        atl::Option<Tracked> tracked_opt(42);
        ASSERT_EQ(construction_count(), 1);

        atl::Option<Tracked> tracked_taken = tracked_opt.take();
        ASSERT_TRUE(tracked_opt.is_none());
        ASSERT_TRUE(tracked_taken.is_some());
        ASSERT_EQ(tracked_taken.get_unsafe().value, 42);
        ASSERT_EQ(move_count(), 1);
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 2);
}

// =============================================================================
// get_unsafe Tests
// =============================================================================

TEST_CASE(option_get_unsafe)
{
    atl::Option<int> opt(42);
    int& ref = opt.get_unsafe();
    ASSERT_EQ(ref, 42);
    ref = 100;
    ASSERT_EQ(opt.get_unsafe(), 100);

    const atl::Option<int> const_opt(55);
    const int& const_ref = const_opt.get_unsafe();
    ASSERT_EQ(const_ref, 55);

    atl::Option<int> rval_opt(77);
    int val = atl::move(rval_opt).get_unsafe();
    ASSERT_EQ(val, 77);
}

// =============================================================================
// get_or Tests
// =============================================================================

TEST_CASE(option_get_or_default)
{
    atl::Option<int> some(42);
    atl::Option<int> none;

    ASSERT_EQ(some.get_or_default(), 42);
    ASSERT_EQ(none.get_or_default(), 0);

    ASSERT_EQ(atl::Option<int>(99).get_or_default(), 99);
    ASSERT_EQ(atl::Option<int>().get_or_default(), 0);
}

TEST_CASE(option_get_or)
{
    atl::Option<int> some(42);
    atl::Option<int> none;

    ASSERT_EQ(some.get_or(100), 42);
    ASSERT_EQ(none.get_or(100), 100);

    ASSERT_EQ(atl::Option<int>(55).get_or(100), 55);
    ASSERT_EQ(atl::Option<int>().get_or(100), 100);
}

TEST_CASE(option_get_or_else)
{
    atl::Option<int> some(42);
    atl::Option<int> none;

    bool called = false;
    auto generator = [&called]() {
        called = true;
        return 999;
    };

    called = false;
    ASSERT_EQ(some.get_or_else(generator), 42);
    ASSERT_FALSE(called);

    called = false;
    ASSERT_EQ(none.get_or_else(generator), 999);
    ASSERT_TRUE(called);

    called = false;
    ASSERT_EQ(atl::Option<int>(77).get_or_else(generator), 77);
    ASSERT_FALSE(called);

    called = false;
    ASSERT_EQ(atl::Option<int>().get_or_else(generator), 999);
    ASSERT_TRUE(called);
}

// =============================================================================
// Map Tests
// =============================================================================

TEST_CASE(option_map)
{
    atl::Option<int> some(10);
    atl::Option<int> mapped = some.map([](int x) { return x * 2; });
    ASSERT_TRUE(mapped.is_some());
    ASSERT_EQ(mapped.get_unsafe(), 20);
    ASSERT_TRUE(some.is_some());

    atl::Option<int> none;
    atl::Option<int> mapped_none = none.map([](int x) { return x * 2; });
    ASSERT_TRUE(mapped_none.is_none());

    atl::Option<int> num(42);
    atl::Option<bool> is_positive = num.map([](int x) { return x > 0; });
    ASSERT_TRUE(is_positive.is_some());
    ASSERT_EQ(is_positive.get_unsafe(), true);

    atl::Option<int> result = atl::Option<int>(5).map([](int x) { return x + 10; });
    ASSERT_EQ(result.get_unsafe(), 15);

    atl::Option<int> empty_result = atl::Option<int>().map([](int x) { return x + 10; });
    ASSERT_TRUE(empty_result.is_none());
}

// =============================================================================
// Filter Tests
// =============================================================================

TEST_CASE(option_filter)
{
    atl::Option<int> some(42);

    atl::Option<int> filtered = some.filter([](int x) { return x > 10; });
    ASSERT_TRUE(filtered.is_some());
    ASSERT_EQ(filtered.get_unsafe(), 42);

    atl::Option<int> filtered_out = some.filter([](int x) { return x > 100; });
    ASSERT_TRUE(filtered_out.is_none());

    atl::Option<int> none;
    atl::Option<int> filtered_none = none.filter([](int x) { return true; });
    ASSERT_TRUE(filtered_none.is_none());

    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        atl::Option<Tracked> filtered_tracked =
            opt.filter([](const Tracked& t) { return t.value > 10; });
        ASSERT_TRUE(filtered_tracked.is_some());
        ASSERT_EQ(filtered_tracked.get_unsafe().value, 42);
        ASSERT_EQ(copy_count(), 1);
        ASSERT_TRUE(opt.is_some());
    }

    reset_counters();
    {
        atl::Option<Tracked> opt(5);
        atl::Option<Tracked> filtered_tracked =
            opt.filter([](const Tracked& t) { return t.value > 10; });
        ASSERT_TRUE(filtered_tracked.is_none());
        ASSERT_EQ(copy_count(), 0);
    }
}

// =============================================================================
// Inspect Tests
// =============================================================================

TEST_CASE(option_inspect)
{
    int inspected_value = 0;

    atl::Option<int> some(42);
    const atl::Option<int>& result =
        some.inspect([&inspected_value](int x) { inspected_value = x; });
    ASSERT_EQ(inspected_value, 42);
    ASSERT_EQ(&result, &some);

    inspected_value = 0;
    atl::Option<int> none;
    none.inspect([&inspected_value](int x) { inspected_value = x; });
    ASSERT_EQ(inspected_value, 0);
}

// =============================================================================
// Chaining Tests
// =============================================================================

TEST_CASE(option_chaining)
{
    atl::Option<int> opt(10);

    int result = opt.map(
                        [](int x) { return x * 2; }
    ).filter([](int x) {
         return x > 15;
     }).map([](int x) {
           return x + 5;
       }).get_or(0);

    ASSERT_EQ(result, 25);

    int result2 = opt.map(
                         [](int x) { return x * 2; }
    ).filter([](int x) {
         return x > 100;
     }).map([](int x) {
           return x + 5;
       }).get_or(999);

    ASSERT_EQ(result2, 999);

    int inspected = 0;
    int mapped_inspected = 0;

    int result3 = opt.inspect(
                         [&inspected](int x) { inspected = x; }
    ).map([](int x) {
         return x * 2;
     }).inspect([&mapped_inspected](int x) {
           mapped_inspected = x;
       }).get_or(0);

    ASSERT_EQ(result3, 20);
    ASSERT_EQ(inspected, 10);
    ASSERT_EQ(mapped_inspected, 20);
}

// =============================================================================
// Lifecycle Tests
// =============================================================================

TEST_CASE(option_non_trivial_destructor)
{
    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        ASSERT_EQ(construction_count(), 1);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);

    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        opt.reset();
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 1);

    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        opt = atl::None;
        ASSERT_EQ(destruction_count(), 1);
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Pointer Type Tests
// =============================================================================

TEST_CASE(option_pointer_type)
{
    int value = 42;
    atl::Option<int*> opt(&value);

    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(*opt.get_unsafe(), 42);

    *opt.get_unsafe() = 100;
    ASSERT_EQ(value, 100);

    atl::Option<int*> none;
    ASSERT_TRUE(none.is_none());
    ASSERT_NULL(none.get_or(nullptr));
}

// =============================================================================
// Constexpr Tests
// =============================================================================

namespace {
constexpr atl::Option<int> make_constexpr_option(bool has_value)
{
    if (has_value) {
        return atl::Option<int>(42);
    }
    return atl::Option<int>();
}

constexpr int constexpr_get_or_test()
{
    atl::Option<int> some(100);
    atl::Option<int> none;
    return some.get_or(0) + none.get_or(50);
}
} // anonymous namespace

TEST_CASE(option_constexpr)
{
    constexpr atl::Option<int> some = make_constexpr_option(true);
    constexpr atl::Option<int> none = make_constexpr_option(false);

    static_assert(some.is_some(), "constexpr some should be some");
    static_assert(none.is_none(), "constexpr none should be none");
    static_assert(some.get_or(0) == 42, "constexpr get_or should work");
    static_assert(none.get_or(99) == 99, "constexpr get_or on none should return default");

    constexpr int result = constexpr_get_or_test();
    static_assert(result == 150, "constexpr chained get_or should work");
}

// =============================================================================
// MoveOnly Type Tests
// =============================================================================

TEST_CASE(option_move_only_type)
{
    atl::Option<MoveOnly> opt(MoveOnly(42));
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe().value, 42);

    atl::Option<MoveOnly> opt2(atl::move(opt));
    ASSERT_TRUE(opt2.is_some());
    ASSERT_EQ(opt2.get_unsafe().value, 42);

    atl::Option<MoveOnly> opt3;
    opt3 = atl::move(opt2);
    ASSERT_TRUE(opt3.is_some());
    ASSERT_EQ(opt3.get_unsafe().value, 42);

    atl::Option<MoveOnly> taken = opt3.take();
    ASSERT_TRUE(opt3.is_none());
    ASSERT_TRUE(taken.is_some());
    ASSERT_EQ(taken.get_unsafe().value, 42);

    atl::Option<int> mapped = atl::move(taken).map([](MoveOnly m) { return m.value * 2; });
    ASSERT_EQ(mapped.get_unsafe(), 84);
}

// =============================================================================
// NoDefault Type Tests
// =============================================================================

TEST_CASE(option_no_default_constructor)
{
    atl::Option<NoDefault> opt(NoDefault(42));
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe().value, 42);

    NoDefault result = opt.get_or(NoDefault(99));
    ASSERT_EQ(result.value, 42);

    atl::Option<NoDefault> empty;
    NoDefault result2 = empty.get_or(NoDefault(99));
    ASSERT_EQ(result2.value, 99);

    NoDefault result3 = empty.get_or_else([]() { return NoDefault(123); });
    ASSERT_EQ(result3.value, 123);

    atl::Option<int> mapped = opt.map([](const NoDefault& nd) { return nd.value * 2; });
    ASSERT_EQ(mapped.get_unsafe(), 84);
}

// =============================================================================
// Function Pointer Tests
// =============================================================================

namespace {
int double_it(int x)
{
    return x * 2;
}

int triple_it(int x)
{
    return x * 3;
}
} // anonymous namespace

TEST_CASE(option_function_pointer)
{
    using FuncPtr = int (*)(int);

    atl::Option<FuncPtr> opt(double_it);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe()(5), 10);

    opt = triple_it;
    ASSERT_EQ(opt.get_unsafe()(5), 15);

    atl::Option<FuncPtr> empty;
    FuncPtr fn = empty.get_or(double_it);
    ASSERT_EQ(fn(7), 14);
}

// =============================================================================
// Empty Struct Tests
// =============================================================================

TEST_CASE(option_empty_struct)
{
    struct Empty
    {};

    atl::Option<Empty> opt(Empty{});
    ASSERT_TRUE(opt.is_some());

    opt.reset();
    ASSERT_TRUE(opt.is_none());

    opt = Empty{};
    ASSERT_TRUE(opt.is_some());

    atl::Option<Empty> taken = opt.take();
    ASSERT_TRUE(opt.is_none());
    ASSERT_TRUE(taken.is_some());
}

// =============================================================================
// Assignment Copy/Move Count Tests
// =============================================================================

TEST_CASE(option_assignment_copy_move_counts)
{
    reset_counters();
    {
        atl::Option<Tracked> opt1(10);
        atl::Option<Tracked> opt2(20);
        ASSERT_EQ(construction_count(), 2);

        opt2 = opt1;
        ASSERT_EQ(opt2.get_unsafe().value, 10);
        ASSERT_EQ(copy_count(), 1);
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 2);

    reset_counters();
    {
        atl::Option<Tracked> opt1(10);
        atl::Option<Tracked> opt2(20);
        ASSERT_EQ(construction_count(), 2);

        opt2 = atl::move(opt1);
        ASSERT_EQ(opt2.get_unsafe().value, 10);
        ASSERT_EQ(move_count(), 1);
        ASSERT_EQ(destruction_count(), 0);
    }
}

// =============================================================================
// Struct with Members Tests
// =============================================================================

TEST_CASE(option_struct_with_members)
{
    struct Point3D
    {
        int x, y, z;

        Point3D() : x(0), y(0), z(0) {}

        Point3D(int x_, int y_, int z_) : x(x_), y(y_), z(z_) {}
    };

    atl::Option<Point3D> opt(1, 2, 3);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe().x, 1);
    ASSERT_EQ(opt.get_unsafe().y, 2);
    ASSERT_EQ(opt.get_unsafe().z, 3);

    opt.get_unsafe().x = 100;
    ASSERT_EQ(opt.get_unsafe().x, 100);

    atl::Option<int> sum = opt.map([](const Point3D& p) { return p.x + p.y + p.z; });
    ASSERT_EQ(sum.get_unsafe(), 105);
}

// =============================================================================
// Reuse After Reset Tests
// =============================================================================

TEST_CASE(option_reuse_after_reset)
{
    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        ASSERT_TRUE(opt.is_some());

        opt.reset();
        ASSERT_TRUE(opt.is_none());
        ASSERT_FALSE(opt);
        ASSERT_EQ(destruction_count(), 1);

        opt = Tracked(100);
        ASSERT_TRUE(opt.is_some());
        ASSERT_TRUE(opt);
        ASSERT_EQ(opt.get_unsafe().value, 100);
        ASSERT_EQ(construction_count(), 4);
    }

    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        atl::Option<Tracked> taken = opt.take();
        ASSERT_TRUE(opt.is_none());

        opt = Tracked(200);
        ASSERT_TRUE(opt.is_some());
        ASSERT_EQ(opt.get_unsafe().value, 200);
    }
}

// =============================================================================
// Map Move Semantics Tests
// =============================================================================

TEST_CASE(option_map_move_semantics)
{
    reset_counters();
    {
        atl::Option<Tracked> opt(42);
        ASSERT_EQ(construction_count(), 1);

        atl::Option<int> result = opt.map([](const Tracked& t) { return t.value * 2; });
        ASSERT_EQ(result.get_unsafe(), 84);
        ASSERT_TRUE(opt.is_some());
        ASSERT_EQ(copy_count(), 0);
    }

    reset_counters();
    {
        atl::Option<Tracked> opt(42);

        atl::Option<int> result = atl::move(opt).map([](Tracked t) { return t.value * 2; });
        ASSERT_EQ(result.get_unsafe(), 84);
        ASSERT_EQ(move_count(), 1);
    }
}

// =============================================================================
// get_or Convertible Tests
// =============================================================================

TEST_CASE(option_get_or_convertible)
{
    atl::Option<long> opt(42L);

    long result = opt.get_or(100);
    ASSERT_EQ(result, 42L);

    atl::Option<long> empty;
    long result2 = empty.get_or(100);
    ASSERT_EQ(result2, 100L);
}

// =============================================================================
// Large Struct Tests
// =============================================================================

TEST_CASE(option_large_struct)
{
    atl::Option<LargeStruct> opt(42);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe().data[0], 42);
    ASSERT_EQ(opt.get_unsafe().data[63], 42);

    atl::Option<LargeStruct> copy = opt;
    ASSERT_EQ(copy.get_unsafe().data[32], 42);

    opt.reset();
    ASSERT_TRUE(opt.is_none());

    opt = LargeStruct(99);
    ASSERT_EQ(opt.get_unsafe().data[0], 99);
}

// =============================================================================
// Reference Type Tests
// =============================================================================

TEST_CASE(option_reference_construction)
{
    int value = 42;
    atl::Option<int&> opt(value);

    ASSERT_TRUE(opt.is_some());
    ASSERT_FALSE(opt.is_none());
    ASSERT_TRUE(opt);
    ASSERT_EQ(opt.get_unsafe(), 42);

    // Modify through the reference
    opt.get_unsafe() = 100;
    ASSERT_EQ(value, 100);

    // Default construction (atl::None)
    atl::Option<int&> empty;
    ASSERT_TRUE(empty.is_none());
    ASSERT_FALSE(empty.is_some());
    ASSERT_FALSE(empty);

    // atl::None construction
    atl::Option<int&> none(atl::None);
    ASSERT_TRUE(none.is_none());
}

TEST_CASE(option_const_reference)
{
    int value = 42;
    atl::Option<const int&> opt(value);

    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 42);

    // Cannot modify through const reference (compile-time enforced)
    // opt.get_unsafe() = 100; // Should not compile

    // Const correctness
    const int& ref = opt.get_unsafe();
    ASSERT_EQ(ref, 42);

    // Value can still be modified directly
    value = 55;
    ASSERT_EQ(opt.get_unsafe(), 55);
}

TEST_CASE(option_reference_copy_move)
{
    int value1 = 42;
    int value2 = 100;

    atl::Option<int&> opt1(value1);
    atl::Option<int&> opt2(opt1);

    // Both should point to the same object
    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt2.is_some());
    ASSERT_EQ(opt1.get_unsafe(), 42);
    ASSERT_EQ(opt2.get_unsafe(), 42);

    opt1.get_unsafe() = 50;
    ASSERT_EQ(opt2.get_unsafe(), 50); // Same underlying object
    ASSERT_EQ(value1, 50);

    // Move - source keeps pointing to same object (copying a pointer)
    atl::Option<int&> opt3(atl::move(opt1));
    ASSERT_TRUE(opt1.is_some()); // Source still has value
    ASSERT_TRUE(opt3.is_some());
    ASSERT_EQ(opt1.get_unsafe(), 50);
    ASSERT_EQ(opt3.get_unsafe(), 50);

    // Assignment - can rebind to different object
    atl::Option<int&> opt4;
    opt4 = opt3;
    ASSERT_TRUE(opt4.is_some());
    ASSERT_EQ(opt4.get_unsafe(), 50);

    // Rebind to different object
    atl::Option<int&> opt5(value2);
    opt4 = opt5;
    ASSERT_EQ(opt4.get_unsafe(), 100);
    opt4.get_unsafe() = 200;
    ASSERT_EQ(value2, 200);
}

TEST_CASE(option_reference_swap)
{
    int value1 = 10;
    int value2 = 20;

    atl::Option<int&> opt1(value1);
    atl::Option<int&> opt2(value2);

    opt1.swap(opt2);

    // Swapped pointers
    ASSERT_EQ(opt1.get_unsafe(), 20);
    ASSERT_EQ(opt2.get_unsafe(), 10);

    // Modify to verify correct binding
    opt1.get_unsafe() = 200;
    opt2.get_unsafe() = 100;
    ASSERT_EQ(value1, 100);
    ASSERT_EQ(value2, 200);

    // Swap with empty
    atl::Option<int&> empty;
    opt1.swap(empty);
    ASSERT_TRUE(opt1.is_none());
    ASSERT_TRUE(empty.is_some());
    ASSERT_EQ(empty.get_unsafe(), 200);
}

TEST_CASE(option_reference_get_or)
{
    int value = 42;
    int default_value = 100;

    atl::Option<int&> some(value);
    atl::Option<int&> none;

    // get_or with lvalue reference
    ASSERT_EQ(some.get_or(default_value), 42);
    ASSERT_EQ(none.get_or(default_value), 100);

    // get_or_else
    ASSERT_EQ(some.get_or_else([&default_value]() -> int& { return default_value; }), 42);
    ASSERT_EQ(none.get_or_else([&default_value]() -> int& { return default_value; }), 100);
}

TEST_CASE(option_reference_map)
{
    int value = 42;
    atl::Option<int&> opt(value);

    // Map to a new value type
    atl::Option<int> mapped = opt.map([](int x) { return x * 2; });
    ASSERT_TRUE(mapped.is_some());
    ASSERT_EQ(mapped.get_unsafe(), 84);

    // Map on empty
    atl::Option<int&> empty;
    atl::Option<int> mapped_empty = empty.map([](int x) { return x * 2; });
    ASSERT_TRUE(mapped_empty.is_none());
}

TEST_CASE(option_reference_filter)
{
    int value = 42;
    atl::Option<int&> opt(value);

    // Filter passes
    atl::Option<int&> filtered = opt.filter([](int x) { return x > 10; });
    ASSERT_TRUE(filtered.is_some());
    ASSERT_EQ(filtered.get_unsafe(), 42);

    // Filter fails
    atl::Option<int&> filtered_out = opt.filter([](int x) { return x > 100; });
    ASSERT_TRUE(filtered_out.is_none());

    // Filter on empty
    atl::Option<int&> empty;
    atl::Option<int&> filtered_empty = empty.filter([](int) { return true; });
    ASSERT_TRUE(filtered_empty.is_none());
}

TEST_CASE(option_reference_inspect)
{
    int value = 42;
    int inspected = 0;

    atl::Option<int&> opt(value);
    opt.inspect([&inspected](int x) { inspected = x; });
    ASSERT_EQ(inspected, 42);

    inspected = 0;
    atl::Option<int&> empty;
    empty.inspect([&inspected](int x) { inspected = x; });
    ASSERT_EQ(inspected, 0);
}

TEST_CASE(option_reference_comparison)
{
    int value1 = 42;
    int value2 = 42;
    int value3 = 100;

    atl::Option<int&> opt1(value1);
    atl::Option<int&> opt2(value2);
    atl::Option<int&> opt3(value3);
    atl::Option<int&> empty;

    // Equality - compares values, not addresses
    ASSERT_TRUE(opt1 == opt2);
    ASSERT_FALSE(opt1 == opt3);
    ASSERT_FALSE(opt1 == empty);
    ASSERT_TRUE(empty == atl::None);
    ASSERT_FALSE(opt1 == atl::None);

    // Ordering
    ASSERT_TRUE(opt1 < opt3);
    ASSERT_FALSE(opt3 < opt1);
    ASSERT_TRUE(empty < opt1); // atl::None < atl::Some
}

TEST_CASE(option_reference_reset)
{
    int value = 42;
    atl::Option<int&> opt(value);

    ASSERT_TRUE(opt.is_some());
    opt.reset();
    ASSERT_TRUE(opt.is_none());

    // Value is unchanged
    ASSERT_EQ(value, 42);

    // Reset on empty is safe
    opt.reset();
    ASSERT_TRUE(opt.is_none());
}

TEST_CASE(option_reference_assignment)
{
    int value1 = 42;
    int value2 = 100;

    atl::Option<int&> opt1(value1);
    atl::Option<int&> opt2;

    // Copy assignment from atl::Some
    opt2 = opt1;
    ASSERT_TRUE(opt2.is_some());
    ASSERT_EQ(opt2.get_unsafe(), 42);

    // Both point to same value
    opt1.get_unsafe() = 50;
    ASSERT_EQ(opt2.get_unsafe(), 50);

    // Assignment from atl::None
    opt1 = atl::None;
    ASSERT_TRUE(opt1.is_none());

    // Move assignment (refs don't truly "move" - copies pointer)
    atl::Option<int&> opt3(value2);
    opt1 = atl::move(opt3);
    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt3.is_some()); // Source still has value
    ASSERT_EQ(opt1.get_unsafe(), 100);
}

// =============================================================================
// Void Type Tests
// =============================================================================

TEST_CASE(option_void_construction)
{
    // Default construction (atl::None)
    atl::Option<void> opt;
    ASSERT_TRUE(opt.is_none());
    ASSERT_FALSE(opt.is_some());
    ASSERT_FALSE(opt);

    // atl::None construction
    atl::Option<void> none(atl::None);
    ASSERT_TRUE(none.is_none());
}

TEST_CASE(option_void_emplace)
{
    atl::Option<void> opt;
    ASSERT_TRUE(opt.is_none());

    // Emplace to atl::Some
    opt.emplace();
    ASSERT_TRUE(opt.is_some());
    ASSERT_FALSE(opt.is_none());
    ASSERT_TRUE(opt);

    // Emplace again (idempotent)
    opt.emplace();
    ASSERT_TRUE(opt.is_some());
}

TEST_CASE(option_void_reset)
{
    atl::Option<void> opt;
    opt.emplace();
    ASSERT_TRUE(opt.is_some());

    opt.reset();
    ASSERT_TRUE(opt.is_none());

    // Reset on atl::None is safe
    opt.reset();
    ASSERT_TRUE(opt.is_none());
}

TEST_CASE(option_void_copy_move)
{
    atl::Option<void> opt1;
    opt1.emplace();

    // Copy
    atl::Option<void> opt2(opt1);
    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt2.is_some());

    // Copy atl::None
    atl::Option<void> none1;
    atl::Option<void> none2(none1);
    ASSERT_TRUE(none1.is_none());
    ASSERT_TRUE(none2.is_none());

    // Move
    atl::Option<void> opt3(atl::move(opt1));
    ASSERT_TRUE(opt3.is_some());

    // Assignment
    atl::Option<void> opt4;
    opt4 = opt3;
    ASSERT_TRUE(opt4.is_some());

    opt4 = atl::None;
    ASSERT_TRUE(opt4.is_none());
}

TEST_CASE(option_void_swap)
{
    atl::Option<void> opt1;
    atl::Option<void> opt2;

    opt1.emplace();

    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt2.is_none());

    opt1.swap(opt2);

    ASSERT_TRUE(opt1.is_none());
    ASSERT_TRUE(opt2.is_some());

    // Swap two atl::Some
    opt1.emplace();
    opt1.swap(opt2);
    ASSERT_TRUE(opt1.is_some());
    ASSERT_TRUE(opt2.is_some());

    // Swap two atl::None
    opt1.reset();
    opt2.reset();
    opt1.swap(opt2);
    ASSERT_TRUE(opt1.is_none());
    ASSERT_TRUE(opt2.is_none());
}

TEST_CASE(option_void_comparison)
{
    atl::Option<void> some1;
    atl::Option<void> some2;
    atl::Option<void> none1;
    atl::Option<void> none2;

    some1.emplace();
    some2.emplace();

    // Equality
    ASSERT_TRUE(some1 == some2);
    ASSERT_TRUE(none1 == none2);
    ASSERT_FALSE(some1 == none1);

    // Comparison with atl::None
    ASSERT_TRUE(none1 == atl::None);
    ASSERT_FALSE(some1 == atl::None);
}

// =============================================================================
// Const Reference Type Tests (atl::Option<const T&>)
// =============================================================================

// Note: Most atl::Option<const T&> behavior is identical to atl::Option<T&> and tested above.
// These tests cover const-specific scenarios.

TEST_CASE(option_const_reference_from_const_value)
{
    const int const_value = 42;
    atl::Option<const int&> opt(const_value);

    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 42);

    // Verify const correctness is maintained
    const int& ref = opt.get_unsafe();
    ASSERT_EQ(ref, 42);
}

// =============================================================================
// and_then Tests
// =============================================================================

TEST_CASE(option_and_then_some)
{
    atl::Option<int> opt(42);
    auto result = opt.and_then([](int x) { return atl::Option<int>(x * 2); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 84);
}

TEST_CASE(option_and_then_none)
{
    atl::Option<int> empty;
    auto result = empty.and_then([](int x) { return atl::Option<int>(x * 2); });
    ASSERT_TRUE(result.is_none());
}

TEST_CASE(option_and_then_chaining)
{
    auto result = atl::Option<int>(5).and_then(
                                         [](int x) { return atl::Option<int>(x + 1); }
    ).and_then([](int x) { return atl::Option<int>(x * 2); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 12);
}

TEST_CASE(option_and_then_type_change)
{
    atl::Option<int> opt(42);
    auto result = opt.and_then([](int x) { return atl::Option<bool>(x > 0); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), true);
}

TEST_CASE(option_and_then_returns_none)
{
    atl::Option<int> opt(42);
    auto result = opt.and_then([](int) { return atl::Option<int>(); });
    ASSERT_TRUE(result.is_none());
}

TEST_CASE(option_and_then_rvalue)
{
    auto result = atl::Option<int>(10).and_then([](int x) { return atl::Option<int>(x * 3); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 30);
}

TEST_CASE(option_and_then_reference)
{
    int value = 42;
    atl::Option<int&> opt(value);
    auto result = opt.and_then([](int x) { return atl::Option<int>(x * 2); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 84);
}

// =============================================================================
// or_else Tests
// =============================================================================

TEST_CASE(option_or_else_some)
{
    atl::Option<int> some(42);
    auto result = atl::move(some).or_else([] { return atl::Option<int>(0); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 42);
}

TEST_CASE(option_or_else_none)
{
    atl::Option<int> none;
    auto result = atl::move(none).or_else([] { return atl::Option<int>(99); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 99);
}

TEST_CASE(option_or_else_chaining)
{
    auto result = atl::Option<int>().or_else([] { return atl::Option<int>(); }).or_else([] {
        return atl::Option<int>(7);
    });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 7);
}

TEST_CASE(option_or_else_fallback_returns_none)
{
    auto result = atl::Option<int>().or_else([] { return atl::Option<int>(); });
    ASSERT_TRUE(result.is_none());
}

TEST_CASE(option_or_else_lvalue)
{
    atl::Option<int> opt(42);
    auto result = opt.or_else([] { return atl::Option<int>(0); });
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 42);
    // Original unchanged
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 42);
}

// NOLINTEND