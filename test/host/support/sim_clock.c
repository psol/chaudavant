// SPDX-License-Identifier: MPL-2.0
#include "sim_clock.h"

#include "unity.h"

#define DAY_S INT64_C(86400)

void sim_clock_init(sim_clock_t *clock, int64_t unix_ms)
{
    *clock = (sim_clock_t){.start_ms = unix_ms};
}

int64_t sim_clock_ms(const sim_clock_t *clock)
{
    return clock->start_ms + clock->us / 1000;
}

int64_t sim_clock_us(const sim_clock_t *clock)
{
    return clock->us;
}

void sim_clock_advance_us(sim_clock_t *clock, int64_t us)
{
    TEST_ASSERT_TRUE_MESSAGE(us >= 0, "Le temps simulé ne recule pas");
    clock->us += us;
}

void sim_clock_advance(sim_clock_t *clock, int64_t ms)
{
    sim_clock_advance_us(clock, ms * 1000);
}

void sim_clock_go_to(sim_clock_t *clock, int64_t unix_ms)
{
    sim_clock_advance_us(clock, (unix_ms - clock->start_ms) * 1000 - clock->us);
}

void sim_clock_just_before(sim_clock_t *clock, int64_t deadline_ms)
{
    sim_clock_go_to(clock, deadline_ms - 1);
}

void sim_clock_just_after(sim_clock_t *clock, int64_t deadline_ms)
{
    sim_clock_go_to(clock, deadline_ms);
}

// Heure de Paris ----------------------------------------------------------------------------

static int64_t floor_div(int64_t a, int64_t b)
{
    return a / b - (a % b < 0);
}

// Jours entre le 1er janvier 1970 et une date, dans le calendrier grégorien. L'année commence ici en
// mars : le 29 février est alors le dernier jour.
static int64_t days_from_date(int year, int month, int day)
{
    int64_t y = month <= 2 ? year - 1 : year;
    int64_t era = floor_div(y, 400), year_of_era = y - era * 400;
    int64_t day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year - 719468;
}

// Dernier dimanche d'un mois de 31 jours, à 1:00 UTC.
static int64_t last_sunday_s(int year, int month)
{
    int64_t last = days_from_date(year, month, 31);
    int64_t weekday = (last + 4) % 7;  // Le 1er janvier 1970 est un jeudi.
    return (last - weekday) * DAY_S + 3600;
}

int64_t sim_paris_summer_start_s(int year)
{
    return last_sunday_s(year, 3);
}

int64_t sim_paris_winter_start_s(int year)
{
    return last_sunday_s(year, 10);
}

sim_date_t sim_date(int64_t unix_s, int offset_s)
{
    int64_t local = unix_s + offset_s, days = floor_div(local, DAY_S), rest = local - days * DAY_S;
    int64_t shifted = days + 719468, era = floor_div(shifted, 146097), day_of_era = shifted - era * 146097;
    int64_t year_of_era =
        (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t shifted_month = (5 * day_of_year + 2) / 153;
    int month = shifted_month < 10 ? shifted_month + 3 : shifted_month - 9;
    return (sim_date_t){
        .year = year_of_era + era * 400 + (month <= 2),
        .month = month,
        .day = day_of_year - (153 * shifted_month + 2) / 5 + 1,
        .hour = rest / 3600,
        .minute = rest / 60 % 60,
        .second = rest % 60,
        .weekday = ((days + 4) % 7 + 7) % 7,
    };
}

int sim_paris_offset_s(int64_t unix_s)
{
    int year = sim_date(unix_s, 0).year;
    return unix_s >= sim_paris_summer_start_s(year) && unix_s < sim_paris_winter_start_s(year) ? 7200 : 3600;
}

sim_date_t sim_paris_date(int64_t unix_ms)
{
    int64_t unix_s = floor_div(unix_ms, 1000);
    return sim_date(unix_s, sim_paris_offset_s(unix_s));
}

int64_t sim_paris_ms(int year, int month, int day, int hour, int minute, int second)
{
    int64_t local = days_from_date(year, month, day) * DAY_S + hour * 3600 + minute * 60 + second;
    bool summer = sim_paris_offset_s(local - 7200) == 7200;
    return (local - (summer ? 7200 : 3600)) * 1000;
}
