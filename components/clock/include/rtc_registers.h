// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les registres de date de l'horloge RTC BM8563 du M5Paper, réglée en UTC. Fonctions pures.

#include <stdbool.h>
#include <stdint.h>

#define RTC_REGISTER_COUNT 7 // Des secondes à l'année.

void rtc_registers_from_utc(int64_t utc, uint8_t registers[RTC_REGISTER_COUNT]);

// Faux si l'heure n'est pas fiable : alimentation trop basse, ou date impossible.
bool rtc_registers_to_utc(const uint8_t registers[RTC_REGISTER_COUNT], int64_t *utc);
