/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/drivers/gpio.h>

namespace ADI::dxrt {

// The DevKit's LED0: blue while the keyword spotter listens, green on a keyword. The two colours
// are on different GPIO ports, so the nodes driving them from their own threads don't share a
// port register.
inline const gpio_dt_spec LED_LISTENING = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
inline const gpio_dt_spec LED_KEYWORD = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

// Set once by init_leds(), before the nodes run
inline bool g_leds_ready = false;

inline bool init_leds()
{
    const gpio_dt_spec* const leds[] = {&LED_LISTENING, &LED_KEYWORD};
    for (const gpio_dt_spec* led : leds) {
        if (!gpio_is_ready_dt(led) || gpio_pin_configure_dt(led, GPIO_OUTPUT_INACTIVE) != 0) {
            return false;
        }
    }
    g_leds_ready = true;
    return true;
}

inline void set_led(const gpio_dt_spec& led, bool on)
{
    if (g_leds_ready) {
        gpio_pin_set_dt(&led, on ? 1 : 0);
    }
}

} // namespace ADI::dxrt
