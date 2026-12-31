// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdint.h>

#include "esp_err.h"

#define BIT64(n) (UINT64_C(1) << (n))

typedef enum { GPIO_NUM_37 = 37, GPIO_NUM_38, GPIO_NUM_39 } gpio_num_t;
typedef enum { GPIO_MODE_INPUT = 1 } gpio_mode_t;

typedef struct {
    uint64_t pin_bit_mask;
    gpio_mode_t mode;
} gpio_config_t;

esp_err_t gpio_config(const gpio_config_t *config);
int gpio_get_level(gpio_num_t pin);
