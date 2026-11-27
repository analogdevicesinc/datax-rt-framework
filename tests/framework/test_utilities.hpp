/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

namespace testing {

// =============================================================================
// Lifecycle Counter Functions (defined in test_utilities.cpp)
// =============================================================================

int& construction_count();
int& destruction_count();
int& copy_count();
int& move_count();
void reset_counters();

// =============================================================================
// Tracked - Full lifecycle tracking class (defined in test_utilities.cpp)
// =============================================================================

class Tracked
{
public:
    int value;

    Tracked();
    explicit Tracked(int v);
    Tracked(int a, int b);
    Tracked(const Tracked& other);
    Tracked(Tracked&& other) noexcept;
    Tracked& operator=(const Tracked& other);
    Tracked& operator=(Tracked&& other) noexcept;
    ~Tracked();
};

// =============================================================================
// TrackedNoCopy - Move-only version of Tracked (defined in test_utilities.cpp)
// =============================================================================

class TrackedNoCopy
{
public:
    int value;

    TrackedNoCopy();
    explicit TrackedNoCopy(int v);
    TrackedNoCopy(int a, int b);
    TrackedNoCopy(const TrackedNoCopy&) = delete;
    TrackedNoCopy& operator=(const TrackedNoCopy&) = delete;
    TrackedNoCopy(TrackedNoCopy&& other) noexcept;
    TrackedNoCopy& operator=(TrackedNoCopy&& other) noexcept;
    ~TrackedNoCopy();
};

// =============================================================================
// MoveOnly - Move-only type without lifecycle tracking (inline - trivial)
// =============================================================================

class MoveOnly
{
public:
    int value;

    explicit MoveOnly(int v) : value(v) {}

    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;

    MoveOnly(MoveOnly&& other) noexcept : value(other.value) { other.value = -1; }

    MoveOnly& operator=(MoveOnly&& other) noexcept
    {
        value = other.value;
        other.value = -1;
        return *this;
    }

    ~MoveOnly() = default;
};

// =============================================================================
// NoDefault - Type without default constructor (inline - trivial)
// =============================================================================

class NoDefault
{
public:
    int value;

    explicit NoDefault(int v) : value(v) {}
};

// =============================================================================
// LargeStruct - 256-byte struct (defined in test_utilities.cpp)
// =============================================================================

struct LargeStruct
{
    int data[64]; // 256 bytes

    LargeStruct();
    explicit LargeStruct(int fill);
};

// =============================================================================
// Point - Simple struct for operator-> testing (inline - trivial)
// =============================================================================

struct Point
{
    int x;
    int y;

    [[nodiscard]] int sum() const { return x + y; }
};

} // namespace testing
