// Stands in for ESP-IDF's driver/gpio.h in the PC tests.
#pragma once
typedef int gpio_num_t;
inline int gpio_pullup_en(gpio_num_t) { return 0; }
