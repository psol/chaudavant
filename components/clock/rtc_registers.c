// SPDX-License-Identifier: MPL-2.0
#include "rtc_registers.h"

#include <time.h>

#include "local_time.h"

#define DAY_SECONDS 86400
#define LOW_VOLTAGE 0x80 // Dans les secondes : l'alimentation a trop baissé depuis le dernier réglage.

enum { SECOND, MINUTE, HOUR, DAY, WEEKDAY, MONTH, YEAR };

// Les bits sans signification sont à ignorer.
static const uint8_t MASKS[RTC_REGISTER_COUNT] = {0x7F, 0x7F, 0x3F, 0x3F, 0x07, 0x1F, 0xFF};

static uint8_t to_bcd(int value)
{
    return value / 10 << 4 | value % 10;
}

static int from_bcd(uint8_t value)
{
    return (value >> 4) * 10 + (value & 0x0F);
}

void rtc_registers_from_utc(int64_t utc, uint8_t registers[RTC_REGISTER_COUNT])
{
    const time_t time = utc;
    struct tm date;
    gmtime_r(&time, &date);
    registers[SECOND] = to_bcd(date.tm_sec);
    registers[MINUTE] = to_bcd(date.tm_min);
    registers[HOUR] = to_bcd(date.tm_hour);
    registers[DAY] = to_bcd(date.tm_mday);
    registers[WEEKDAY] = date.tm_wday;
    registers[MONTH] = to_bcd(date.tm_mon + 1);
    registers[YEAR] = to_bcd(date.tm_year % 100);
}

// mktime suit le fuseau local, et timegm n'existe pas partout.
static int64_t days_since_1970(int year, int month, int day)
{
    static const int BEFORE_MONTH[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    int leap_days = (year - 1968) / 4 - (year % 4 == 0 && month <= 2); // Juste de 1970 à 2099.
    return (year - 1970) * 365 + leap_days + BEFORE_MONTH[month - 1] + day - 1;
}

bool rtc_registers_to_utc(const uint8_t registers[RTC_REGISTER_COUNT], int64_t *utc)
{
    int month = from_bcd(registers[MONTH] & MASKS[MONTH]);
    if (registers[SECOND] & LOW_VOLTAGE || month < 1 || month > 12) {
        return false;
    }
    int64_t time = days_since_1970(2000 + from_bcd(registers[YEAR]), month,
                                   from_bcd(registers[DAY] & MASKS[DAY])) * DAY_SECONDS +
                   from_bcd(registers[HOUR] & MASKS[HOUR]) * 3600 +
                   from_bcd(registers[MINUTE] & MASKS[MINUTE]) * 60 +
                   from_bcd(registers[SECOND] & MASKS[SECOND]);
    // Une date possible redonne les mêmes registres. Le jour de la semaine ne sert pas.
    uint8_t expected[RTC_REGISTER_COUNT];
    rtc_registers_from_utc(time, expected);
    for (int i = 0; i < RTC_REGISTER_COUNT; i++) {
        if (i != WEEKDAY && (registers[i] & MASKS[i]) != expected[i]) {
            return false;
        }
    }
    *utc = time;
    return time >= EARLIEST_UTC;
}
