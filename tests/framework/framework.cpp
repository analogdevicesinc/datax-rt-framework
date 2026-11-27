/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "framework.hpp"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef __ZEPHYR__
#    include <zephyr/kernel.h>
#else
#    include <time.h>
#endif

namespace testing {

// Cross-platform monotonic clocks for per-test timing. POSIX uses
// CLOCK_MONOTONIC; Zephyr uses the kernel uptime. Both are monotonic and
// unaffected by wall-clock adjustments.
uint64_t monotonic_us()
{
#ifdef __ZEPHYR__
    return k_ticks_to_us_floor64(static_cast<uint64_t>(k_uptime_ticks()));
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000000U + static_cast<uint64_t>(ts.tv_nsec) / 1000U;
#endif
}

uint64_t monotonic_ms()
{
    return monotonic_us() / 1000U;
}

namespace {

    // Tests register in reverse order; the caller owns the returned array.
    TestCase** collect_in_registration_order(int& count)
    {
        count = 0;
        for (TestCase* tc = get_test_registry(); tc != nullptr; tc = tc->next) {
            count++;
        }

        if (count == 0) {
            return nullptr;
        }

        auto** tests = new TestCase*[static_cast<size_t>(count)];
        int idx = count - 1;
        for (TestCase* tc = get_test_registry(); tc != nullptr; tc = tc->next) {
            tests[idx--] = tc;
        }
        return tests;
    }

} // namespace

int list_tests()
{
    int count = 0;
    TestCase** tests = collect_in_registration_order(count);
    for (int i = 0; i < count; i++) {
        printf("%s\n", tests[i]->name);
    }

    delete[] tests;
    return count;
}

TestResult run_all_tests(const char* filter)
{
    TestResult result = {.total = 0, .passed = 0, .failed = 0};

    int count = 0;
    TestCase** tests = collect_in_registration_order(count);

    for (int i = 0; i < count; i++) {
        TestCase* tc = tests[i];
        if ((filter != nullptr) && (strcmp(tc->name, filter) != 0)) {
            continue;
        }

        result.total++;
        printf("[ RUN      ] %s\n", tc->name);
        const uint64_t start_ms = monotonic_ms();
        tc->fn();
        const uint64_t elapsed_ms = monotonic_ms() - start_ms;
        printf(
            "[       OK ] %s (%llu ms)\n", tc->name, static_cast<unsigned long long>(elapsed_ms)
        );
        result.passed++;
    }

    delete[] tests;
    return result;
}

} // namespace testing
