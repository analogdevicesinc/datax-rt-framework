/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#ifndef __ZEPHYR__
#    include <string.h>
#endif

#include "framework/framework.hpp"

namespace {

int report_test_result(::testing::TestResult result, const char* filter)
{
    printf("\n[==========] %d test(s) total\n", result.total);
    printf("[  PASSED  ] %d test(s)\n", result.passed);

    if ((filter != nullptr) && (result.total == 0)) {
        printf("[  FAILED  ] No test case named '%s' found\n", filter);
        return 1;
    }
    if (result.total == 0) {
        printf("[  FAILED  ] No test cases registered\n");
        return 1;
    }
    if (result.failed > 0) {
        printf("[  FAILED  ] %d test(s)\n", result.failed);
        return 1;
    }

    return 0;
}

#ifdef __ZEPHYR__

int main_zephyr()
{
    return report_test_result(::testing::run_all_tests(), nullptr);
}

#else

int main_host(int argc, char** argv)
{
    const char* filter = nullptr;
    bool list_mode = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--list-tests") == 0) {
            list_mode = true;
        } else if (strncmp(argv[i], "--filter=", 9) == 0) {
            filter = argv[i] + 9;
        } else {
            printf("Unknown argument: %s\n", argv[i]);
            return 1;
        }
    }

    if (list_mode) {
        const int count = ::testing::list_tests();
        if (count == 0) {
            printf("[  FAILED  ] No test cases registered\n");
            return 1;
        }
        return 0;
    }

    return report_test_result(::testing::run_all_tests(filter), filter);
}

#endif

} // namespace

int main(int argc, char** argv)
{
#ifdef __ZEPHYR__
    (void) argc;
    (void) argv;
    return main_zephyr();
#else
    return main_host(argc, argv);
#endif
}
