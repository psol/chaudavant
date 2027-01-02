// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire des tickets #34 à #37. Il assemble les composants du produit. L'horloge et la prise sont simulées, et les
// choix ne sont pas gardés en flash. Seul le journal est vrai. Le déroulé est dans README.md.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_console.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "fake_plug.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "journal.h"
#include "local_time.h"
#include "main_loop.h"
#include "nvs_flash.h"
#include "paper.h"

#define ANSWER_MS 2000 // La prise répond en 2 secondes.
#define START_DATE 20831 // Le mercredi 13 janvier 2027,
#define START_MINUTE (7 * 60 + 30) // à 7:30.
#define CHARGE 80
#define MAGIC 0x64617935

// Les plages d'essai. La commande `example` les choisit.
typedef struct {
    int count;
    struct {
        const char *name;
        span_t span;
    } slots[SLOT_MAX];
} example_t;

#define AT(hour, minute) ((hour) * 60 + (minute))
static const example_t EXAMPLES[] = {
    {4, {{"Tigre", {AT(7, 0), AT(7, 45)}},
         {"Glacier", {AT(8, 30), AT(9, 15)}},
         {"Long", {AT(20, 0), AT(22, 30)}},
         {"Objectif", {AT(14, 0), AT(16, 0)}}}}, // À régler sur 14:45, puis 9:15 (SAI-10).
    {5, {{"Tigre", {AT(7, 0), AT(7, 45)}},
         {"Télétravail", {AT(7, 30), AT(9, 15)}},
         {"Musique", {AT(11, 0), AT(13, 0)}},
         {"Après-midi", {AT(14, 0), AT(18, 0)}},
         {"Balai", {AT(23, 0), AT(24, 0)}}}},
    {3, {{"Tigre", {AT(7, 0), AT(7, 45)}},
         {"Glacier", {AT(8, 30), AT(9, 15)}},
         {"Objectif", {AT(17, 0), AT(19, 0)}}}},
    {2, {{"Tigre", {AT(7, 0), AT(7, 45)}}, {"Objectif", {AT(17, 0), AT(19, 0)}}}},
};
#define EXAMPLE_COUNT (sizeof(EXAMPLES) / sizeof(EXAMPLES[0]))

// Gardés pendant un redémarrage, pas sans courant.
static RTC_NOINIT_ATTR struct {
    uint32_t magic;
    uint32_t example;
} kept;

static int64_t start_utc;
static int64_t shown_us;

static instant_t now(void)
{
    int64_t ms = esp_timer_get_time() / 1000;
    return (instant_t){.utc = start_utc + ms / 1000, .ms = ms};
}

// La prise simulée, dans sa propre tâche -----------------------------------------------------------------

static QueueHandle_t requests; // Boîte aux lettres.
static TaskHandle_t plug_task;
static fake_plug_t plug;
static SemaphoreHandle_t plug_lock;   // La console appuie aussi sur son bouton.
static volatile bool is_unplugged;    // La commande `plug` : elle ne répond plus.

static void start_exchange(const exchange_request_t *request)
{
    printf("EXCHANGE %" PRIu32 "\n", request->number);
    xQueueOverwrite(requests, request);
}

static void correct(uint32_t number)
{
    xTaskNotify(plug_task, number, eSetValueWithOverwrite);
}

static void abandon_exchange(uint32_t number)
{
    printf("ABANDONED %" PRIu32 "\n", number); // N'arrive pas : débranchée, elle échoue aussitôt.
}

// Débranchée, ses tâches ne se font pas, et elle est éteinte en revenant.
static void set_plug(bool unplugged)
{
    xSemaphoreTake(plug_lock, portMAX_DELAY);
    fake_plug_advance(&plug, now().utc);
    if (unplugged) {
        plug.on = false;
        plug.off_at = 0;
    }
    is_unplugged = unplugged;
    xSemaphoreGive(plug_lock);
}

static bool needs_correction(const exchange_request_t *request)
{
    xSemaphoreTake(plug_lock, portMAX_DELAY);
    bool needs = fake_plug_needs_correction(&plug, request, now().utc);
    xSemaphoreGive(plug_lock);
    return needs;
}

static void fail(const exchange_request_t *request)
{
    printf("FAILED %" PRIu32 ", plug unplugged\n", request->number);
    post_action((action_t){.type = ACTION_EXCHANGE_FAILED, .exchange.number = request->number});
}

// Comme le fera l'échange avec la vraie prise.
static void note_sync(const exchange_request_t *request)
{
    int64_t utc = now().utc;
    program_t program = request->program;
    program_set_today(&program, local_from_utc(utc).date);
    plug_report_t report = {.schedule = plug.schedule, .revision = plug.revision, .on = plug.on,
                            .source = plug.source, .has_time = true, .time = utc};
    unsigned causes = plug_check(&program, &request->record, utc, &report);
    post_journal_event(&(journal_event_t){
        .kind = JOURNAL_SYNC, .utc = utc, .sync = {&program, &request->record, &report, causes}});
}

static void note_correction(const exchange_request_t *request, const exchange_report_t *report)
{
    if (report->sent) {
        program_t program = request->program;
        program_set_today(&program, report->sent_today);
        post_journal_event(&(journal_event_t){
            .kind = JOURNAL_SENDING,
            .utc = report->utc,
            .sending = {&program, report->sent_day, report->plug.revision, true},
        });
    }
    if (report->switched) {
        post_journal_event(&(journal_event_t){
            .kind = JOURNAL_ORDER,
            .utc = report->utc,
            .order = {report->plug.on, (report->plug.seconds_left + 59) / 60, true},
        });
    }
}

static void run_plug(void *context)
{
    (void)context;
    static exchange_request_t request;
    while (true) {
        xQueueReceive(requests, &request, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(ANSWER_MS));
        if (is_unplugged) {
            fail(&request);
            continue;
        }
        bool needs = needs_correction(&request);
        note_sync(&request);
        if (needs) {
            post_action((action_t){.type = ACTION_CORRECTION_STARTED, .exchange.number = request.number});
            uint32_t allowed = 0;
            while (allowed != request.number) {
                xTaskNotifyWait(0, 0, &allowed, portMAX_DELAY);
            }
            vTaskDelay(pdMS_TO_TICKS(ANSWER_MS));
        }
        static exchange_report_t report;
        xSemaphoreTake(plug_lock, portMAX_DELAY);
        report = fake_plug_answer(&plug, &request, now().utc);
        xSemaphoreGive(plug_lock);
        printf("ANSWER %" PRIu32 ", plug %s\n", request.number, plug.on ? "on" : "off");
        note_correction(&request, &report);
        post_exchange_report(&report);
    }
}

// Le M5Paper --------------------------------------------------------------------------------------------

// Chaque tracé s'écrit « ms,x,y », un point par ligne : les tests de l'hôte peuvent le rejouer (sim_stroke_read).
static uint32_t stroke_ms;

static void touched(int x, int y, uint32_t ms)
{
    stroke_ms = ms;
    post_action((action_t){.type = ACTION_TOUCH, .point = {x, y, ms}});
    printf("STROKE at %" PRIu32 "\n0,%d,%d\n", ms, x, y);
}

static void moved(int x, int y, uint32_t ms)
{
    post_finger_move(x, y, ms);
    printf("%" PRIu32 ",%d,%d\n", ms - stroke_ms, x, y);
}

static void lifted(void)
{
    post_action((action_t){.type = ACTION_LIFT});
    printf("LIFT\n");
}

static void wheel(wheel_t direction)
{
    if (direction == WHEEL_UP || direction == WHEEL_DOWN) {
        post_action((action_t){.type = direction == WHEEL_UP ? ACTION_WHEEL_UP : ACTION_WHEEL_DOWN});
    }
}

static void drawn(void)
{
    printf("DRAWN in %d ms\n", (int)((esp_timer_get_time() - shown_us) / 1000));
    post_action((action_t){.type = ACTION_SCREEN_DRAWN});
}

static void show(const page_t *page, show_t what)
{
    static const char *const NAMES[] = {[SHOW_SCREEN] = "screen", [SHOW_MINUTE] = "minute", [SHOW_DIAL] = "dial"};
    shown_us = esp_timer_get_time();
    paper_show(page, what == SHOW_DIAL ? PAPER_FAST : PAPER_CHANGES);
    printf("SHOW %s, sent in %d ms\n", NAMES[what], (int)((esp_timer_get_time() - shown_us) / 1000));
}

static bool save(const app_saved_t *saved)
{
    for (int i = 0; i < saved->program.count; i++) {
        const slot_t *slot = &saved->program.slots[i];
        printf("%s%s %d:%02d-%d:%02d", i ? ", " : "KEPT ", slot->name, slot->span.start / 60, slot->span.start % 60,
               slot->span.end / 60, slot->span.end % 60);
    }
    printf("\n");
    return true;
}

static void write_journal(const journal_event_t *event)
{
    static char line[JOURNAL_LINE_SIZE]; // Trop grande pour la pile.
    int64_t start = esp_timer_get_time();
    journal_add(event);
    int spent = (esp_timer_get_time() - start) / 1000;
    journal_line(event, line);
    printf("JOURNAL written in %d ms: %s", spent, line);
}

static void sleep_now(int seconds)
{
    printf("SLEEP %d s, not done in this trial\n", seconds);
}

// La console, par le port série -------------------------------------------------------------------------

static int cmd_example(int argc, char **argv)
{
    int example = argc == 2 ? atoi(argv[1]) : 0;
    if (example < 1 || example > (int)EXAMPLE_COUNT) {
        printf("example 1 to %d\n", (int)EXAMPLE_COUNT);
        return 1;
    }
    kept.example = example - 1;
    esp_restart();
}

static int cmd_button(int argc, char **argv)
{
    if (is_unplugged) {
        printf("The plug is unplugged\n");
        return 1;
    }
    xSemaphoreTake(plug_lock, portMAX_DELAY);
    fake_plug_advance(&plug, now().utc);
    fake_plug_press(&plug);
    printf("Plug %s by its button\n", plug.on ? "on" : "off");
    xSemaphoreGive(plug_lock);
    return 0;
}

static int cmd_plug(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "in") && strcmp(argv[1], "out"))) {
        printf("plug in|out\n");
        return 1;
    }
    set_plug(!strcmp(argv[1], "out"));
    return 0;
}

static void start_console(void)
{
    static const esp_console_cmd_t COMMANDS[] = {
        {.command = "example", .help = "example 1|2|3|4: restarts with 4, 5, 3 or 2 slots", .func = cmd_example},
        {.command = "button", .help = "Presses the button of the plug", .func = cmd_button},
        {.command = "plug", .help = "plug out|in: the plug stops answering, or answers again", .func = cmd_plug},
    };
    esp_console_repl_t *repl;
    esp_console_repl_config_t config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    esp_console_dev_uart_config_t device = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    config.prompt = ">";
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&device, &config, &repl));
    for (size_t i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&COMMANDS[i]));
    }
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
}

static main_loop_start_t make_start(void)
{
    main_loop_start_t start = {.clock_known = true, .charge = CHARGE, .cause = ACTION_WOKEN_BY_WHEEL};
    app_saved_t *saved = &start.saved;
    const example_t *example = &EXAMPLES[kept.example];
    program_set_today(&saved->program, START_DATE);
    for (int i = 0; i < example->count; i++) {
        slot_add(&saved->program, example->slots[i].name, example->slots[i].span);
        // Chaque plage un jour sur trois, la première dès aujourd'hui.
        for (int day = i % 3; day < DAY_COUNT; day += 3) {
            slot_set_active(&saved->program, i, day, true);
        }
    }
    saved->accepted = saved->program;
    saved->provisioned = saved->reached = true;
    saved->contact_utc = saved->verified_at = saved->tried_at = start_utc;
    plug.schedule = schedule_for_day(&saved->program, 0);
    day_union_t today = day_union(&saved->program, 0);
    // Conforme au départ.
    plug.on = union_is_on(&today, START_MINUTE * 60);
    plug.source = PLUG_SOURCE_TASK;
    plug.utc = start_utc;
    int left = minutes_left_on(&saved->program, START_MINUTE);
    plug.off_at = left ? start_utc + left * 60 : 0;
    plug_record_sent(&saved->record, &saved->program, 0, plug.revision);
    return start;
}

void app_main(void)
{
    static const main_loop_functions_t FUNCTIONS = {now, save, show, start_exchange, correct, abandon_exchange,
                                                     write_journal, sleep_now};
    static const paper_events_t EVENTS = {touched, moved, lifted, wheel, drawn};
    if (kept.magic != MAGIC || kept.example >= EXAMPLE_COUNT) {
        kept.magic = MAGIC;
        kept.example = 0;
    }
    printf("day_screen, %d slots\n", EXAMPLES[kept.example].count);
    local_time_set_zone(TIMEZONE_PARIS);
    start_utc = utc_from_local(START_DATE, START_MINUTE * 60);
    static main_loop_start_t start;
    start = make_start();
    // Jamais effacée ici : elle contient la calibration du toucher.
    if (nvs_flash_init() != ESP_OK) {
        printf("NVS FAILED: no touch calibration\n");
    }
    main_loop_init(&FUNCTIONS);
    requests = xQueueCreate(1, sizeof(exchange_request_t));
    plug_lock = xSemaphoreCreateMutex();
    if (!requests || !plug_lock || xTaskCreate(run_plug, "plug", 4096, NULL, 4, &plug_task) != pdPASS) {
        printf("FAILED: no memory\n");
        return;
    }
    if (!paper_init(&EVENTS)) {
        printf("PAPER FAILED: no answer from the screen, the touch controller or the wheel\n");
        return;
    }
    journal_init(PAPER_SPI_HOST, PAPER_CARD_SELECT);
    restart_t restart;
    if (journal_restarted_after_error(&restart)) {
        post_journal_event(&(journal_event_t){.kind = JOURNAL_RESTART, .utc = now().utc, .restart = restart});
    }
    start_console();
    main_loop_run(&start);
}
