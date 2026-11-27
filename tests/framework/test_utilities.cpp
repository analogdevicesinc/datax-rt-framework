/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "test_utilities.hpp"

namespace testing {

// =============================================================================
// Lifecycle Counter Storage
// =============================================================================

namespace {
    int g_construction_count = 0;
    int g_destruction_count = 0;
    int g_copy_count = 0;
    int g_move_count = 0;
} // anonymous namespace

int& construction_count()
{
    return g_construction_count;
}

int& destruction_count()
{
    return g_destruction_count;
}

int& copy_count()
{
    return g_copy_count;
}

int& move_count()
{
    return g_move_count;
}

void reset_counters()
{
    g_construction_count = 0;
    g_destruction_count = 0;
    g_copy_count = 0;
    g_move_count = 0;
}

// =============================================================================
// Tracked Implementation
// =============================================================================

Tracked::Tracked() : value(0)
{
    construction_count()++;
}

Tracked::Tracked(int v) : value(v)
{
    construction_count()++;
}

Tracked::Tracked(int a, int b) : value(a + b)
{
    construction_count()++;
}

Tracked::Tracked(const Tracked& other) : value(other.value)
{
    construction_count()++;
    copy_count()++;
}

Tracked::Tracked(Tracked&& other) noexcept : value(other.value)
{
    other.value = -1;
    construction_count()++;
    move_count()++;
}

Tracked& Tracked::operator=(const Tracked& other)
{
    value = other.value;
    copy_count()++;
    return *this;
}

Tracked& Tracked::operator=(Tracked&& other) noexcept
{
    value = other.value;
    other.value = -1;
    move_count()++;
    return *this;
}

Tracked::~Tracked()
{
    destruction_count()++;
}

// =============================================================================
// TrackedNoCopy Implementation
// =============================================================================

TrackedNoCopy::TrackedNoCopy() : value(0)
{
    construction_count()++;
}

TrackedNoCopy::TrackedNoCopy(int v) : value(v)
{
    construction_count()++;
}

TrackedNoCopy::TrackedNoCopy(int a, int b) : value(a + b)
{
    construction_count()++;
}

TrackedNoCopy::TrackedNoCopy(TrackedNoCopy&& other) noexcept : value(other.value)
{
    other.value = -1;
    construction_count()++;
    move_count()++;
}

TrackedNoCopy& TrackedNoCopy::operator=(TrackedNoCopy&& other) noexcept
{
    value = other.value;
    other.value = -1;
    move_count()++;
    return *this;
}

TrackedNoCopy::~TrackedNoCopy()
{
    destruction_count()++;
}

// =============================================================================
// LargeStruct Implementation
// =============================================================================

LargeStruct::LargeStruct()
{
    for (int& i : data) {
        i = 0;
    }
}

LargeStruct::LargeStruct(int fill)
{
    for (int& i : data) {
        i = fill;
    }
}

} // namespace testing
