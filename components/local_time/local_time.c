// SPDX-License-Identifier: MPL-2.0
#include "local_time.h"

#include <stdlib.h>
#include <time.h>

#define DAY_SECONDS 86400

void local_time_set_zone(const char *zone)
{
    setenv("TZ", zone, 1);
    tzset();
}

static struct tm local_tm(int64_t utc)
{
    time_t time = utc;
    struct tm local;
    localtime_r(&time, &local);
    return local;
}

static struct tm date_tm(int32_t date)
{
    time_t time = (time_t)date * DAY_SECONDS;
    struct tm calendar;
    gmtime_r(&time, &calendar);
    return calendar;
}

local_time_t local_from_utc(int64_t utc)
{
    struct tm local = local_tm(utc);
    int32_t date = utc / DAY_SECONDS;
    // La date locale est celle d'UTC, la veille ou le lendemain.
    int day = date_tm(date).tm_mday;
    if (local.tm_mday != day) {
        date += local.tm_mday == date_tm(date + 1).tm_mday ? 1 : -1;
    }
    return (local_time_t){date, (local.tm_hour * 60 + local.tm_min) * 60 + local.tm_sec};
}

int64_t utc_from_local(int32_t date, int second)
{
    struct tm local = date_tm(date);
    // En secondes seules, mktime se tromperait d'une heure le jour d'un changement d'heure.
    local.tm_hour = second / 3600;
    local.tm_min = second / 60 % 60;
    local.tm_sec = second % 60;
    local.tm_isdst = -1;
    return mktime(&local);
}

bool summer_time_started_today(int64_t utc)
{
    int64_t midnight = utc_from_local(local_from_utc(utc).date, 0);
    return local_tm(utc).tm_isdst > 0 && local_tm(midnight).tm_isdst == 0;
}

int64_t summer_time_start(int64_t from, int64_t to)
{
    if (local_tm(from).tm_isdst > 0 || local_tm(to).tm_isdst <= 0) {
        return 0;
    }
    while (to - from > 1) {
        int64_t middle = from + (to - from) / 2;
        if (local_tm(middle).tm_isdst > 0) {
            to = middle;
        } else {
            from = middle;
        }
    }
    return to;
}

int day_of_month(int32_t date)
{
    return date_tm(date).tm_mday;
}
