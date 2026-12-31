// SPDX-License-Identifier: MPL-2.0
// Essai du journal sur le matériel. Chaque ligne « OK » ou « ÉCHEC » donne un résultat.
//
// Premier démarrage : lignes sur la carte et en flash, effacement d'un vieux jour, un mois simulé en flash, puis
// plantage provoqué. Deuxième démarrage : le plantage est noté, et les lignes d'avant sont encore là.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_littlefs.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "journal.h"
#include "journal_files.h"
#include "local_time.h"

#if CONFIG_IDF_TARGET_ESP32
// M5Paper. La carte microSD partage le bus de l'écran : epd.c démarre ce bus et désélectionne les deux.
#include "epd.h"
#define PIN_CARD 4
#define WITH_SCREEN 1
#else
// Metro ESP32-S3.
#define PIN_SCK 39
#define PIN_MOSI 42
#define PIN_MISO 21
#define PIN_CARD 45
#endif

#define AT(hour, minute) ((hour) * 60 + (minute))
#define TRIAL_START 1799838000 // Mercredi 13 janvier 2027, 12:00 à Paris. La carte n'est pas à l'heure.
#define CRASH_MARK 0x17171717

static RTC_NOINIT_ATTR uint32_t crash_mark;

static program_t program;
static plug_record_t record;
static plug_report_t report;

static void check(bool ok, const char *what)
{
    printf("%s : %s\n", ok ? "OK" : "ÉCHEC", what);
}

static journal_event_t event(journal_kind_t kind)
{
    return (journal_event_t){.kind = kind, .utc = time(NULL), .temperature = 195, .battery = 87};
}

static void add_timed(journal_event_t added)
{
    int64_t start = esp_timer_get_time();
    journal_add(&added);
    printf("Écriture : %lld ms\n", (esp_timer_get_time() - start) / 1000);
}

static void add_sync(unsigned causes)
{
    journal_event_t sync = event(JOURNAL_SYNC);
    sync.sync.program = &program;
    sync.sync.record = &record;
    sync.sync.report = &report;
    sync.sync.causes = causes;
    add_timed(sync);
}

static void set_up_plug(void)
{
    slot_add(&program, "Tigre", (span_t){AT(9, 0), AT(11, 0)});
    program_set_today(&program, local_from_utc(time(NULL)).date);
    slot_set_active(&program, 0, 0, true);
    plug_record_sent(&record, &program, 0, 40);
    report = (plug_report_t){.schedule = record.schedule, .revision = 40, .source = PLUG_SOURCE_TASK,
                             .has_time = true, .time = time(NULL) + 3};
}

// Un mois dans la partition du journal, avec la même réserve que journal.c : seuls les derniers jours doivent
// rester. Chaque jour a la taille d'une journée normale, environ 20 Ko, mais en huit lignes longues : l'essai
// dure moins longtemps.
static int64_t flash_space(const char *root)
{
    (void)root;
    size_t total, used;
    return esp_littlefs_info(JOURNAL_PARTITION, &total, &used) == ESP_OK ? (int64_t)total - used : -1;
}

static const journal_store_t FLASH = {"/flash", 2 * JOURNAL_NEED, flash_space};

static void write_month(void)
{
    static char line[JOURNAL_LINE_SIZE];
    schedule_t usual = report.schedule;
    report.schedule.count = SCHEDULE_TASK_MAX;
    for (int i = 0; i < SCHEDULE_TASK_MAX; i++) {
        report.schedule.tasks[i] = (schedule_task_t){AT(20, i), true, 1440, 0x0001fffeu};
    }
    journal_event_t sync = event(JOURNAL_SYNC);
    sync.sync.program = &program;
    sync.sync.record = &record;
    sync.sync.report = &report;
    sync.sync.causes = PLUG_SCHEDULE_CHANGED;
    int64_t start = esp_timer_get_time(), longest = 0;
    int writes = 0;
    bool ok = true;
    for (int64_t utc = time(NULL) - 31 * 86400; utc < time(NULL) - 86400; utc += 86400 / 8) {
        sync.utc = utc;
        journal_line(&sync, line);
        int64_t before = esp_timer_get_time();
        ok = journal_append(&FLASH, utc, line) && ok;
        int64_t spent = esp_timer_get_time() - before;
        longest = spent > longest ? spent : longest;
        writes++;
        vTaskDelay(1);
    }
    report.schedule = usual;
    check(ok, "un mois simulé écrit en flash");
    printf("%d lignes : %lld ms en moyenne, %lld ms au plus. Place libre : %lld octets.\n", writes,
           (esp_timer_get_time() - start) / 1000 / writes, longest / 1000, flash_space(NULL));
}

// Ce que garde la flash.
static void count_lines(void)
{
    int days = 0;
    int64_t bytes = 0;
    char first[16] = "aucun";
    for (int64_t utc = time(NULL) - 40 * 86400; utc <= time(NULL); utc += 86400) {
        char path[64];
        struct tm date;
        struct stat info;
        time_t seconds = utc;
        localtime_r(&seconds, &date);
        strftime(path, sizeof path, "/flash/journal/%Y/%m/%Y%m%d.csv", &date);
        if (!stat(path, &info)) {
            if (!days++) {
                strftime(first, sizeof first, "%Y-%m-%d", &date);
            }
            bytes += info.st_size;
        }
    }
    printf("En flash : %d jours, depuis %s, %lld octets.\n", days, first, bytes);
}

// Une carte pleine, jusqu'au premier effacement.
static int full_calls;

static int64_t full_once(const char *root)
{
    (void)root;
    return full_calls++ ? JOURNAL_NEED : 0;
}

static void check_deletion(void)
{
    // Janvier 2020 : plus vieux que tout journal réel.
    journal_event_t old = event(JOURNAL_WAKE_UP);
    old.utc = 1579000000;
    journal_add(&old);
    const char *path = "/sdcard/journal/2020/01/20200114.csv";
    bool written = !access(path, F_OK);
    check(written, "vieux fichier écrit");
    if (!written) {
        return;
    }
    static char line[JOURNAL_LINE_SIZE];
    journal_event_t now = event(JOURNAL_WAKE_UP);
    journal_line(&now, line);
    check(journal_append(&(journal_store_t){"/sdcard", JOURNAL_NEED, full_once}, now.utc, line), "ligne écrite sur une carte pleine");
    check(access(path, F_OK) && access("/sdcard/journal/2020", F_OK), "vieux jour effacé, avec ses dossiers");
}

static void print_file(void)
{
    FILE *file = fopen("/sdcard/journal/2027/01/20270113.csv", "r");
    check(file, "fichier du jour relu");
    if (file) {
        static char text[JOURNAL_LINE_SIZE];
        while (fgets(text, sizeof text, file)) {
            fputs(text, stdout);
        }
        fclose(file);
    }
}

#ifdef WITH_SCREEN
static void start_bus(void)
{
    static const epd_rect_t SCREEN = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    check(epd_init() && epd_fill(SCREEN, EPD_WHITE) && epd_start(SCREEN, EPD_MODE_INIT) && epd_wait_idle(),
          "écran démarré et effacé");
}

// L'écran et la carte, tour à tour sur le même bus. Une ligne est écrite pendant que l'écran se dessine, une autre
// quand il a fini. À la fin, on doit voir huit barres noires, de même taille et sans défaut.
static void share_bus(void)
{
    bool screen = true;
    FILE *file = fopen("/sdcard/journal/2027/01/20270113.csv", "r");
    check(file, "carte présente sur le bus de l'écran");
    if (!file) {
        return;
    }
    fseek(file, 0, SEEK_END);
    long before = ftell(file);
    fclose(file);
    for (int i = 0; i < 8; i++) {
        epd_rect_t bar = {40 + i * 112, 60, 64, 420};
        screen = epd_fill(bar, EPD_BLACK) && epd_start(bar, EPD_MODE_GC16) && screen;
        add_timed(event(JOURNAL_WAKE_UP));
        screen = epd_wait_idle() && screen;
        add_timed(event(JOURNAL_WAKE_UP));
    }
    check(screen, "écran dessiné entre les lignes du journal");

    static char expected[JOURNAL_LINE_SIZE], text[JOURNAL_LINE_SIZE];
    journal_event_t wake = event(JOURNAL_WAKE_UP);
    journal_line(&wake, expected);
    int good = 0, all = 0;
    file = fopen("/sdcard/journal/2027/01/20270113.csv", "r");
    if (file) {
        fseek(file, before, SEEK_SET);
        while (fgets(text, sizeof text, file)) {
            all++;
            // Tout sauf la date et l'heure, qui avancent.
            good += !strcmp(strchr(text, '+') ? strchr(text, '+') : "", strchr(expected, '+'));
        }
        fclose(file);
    }
    printf("%d lignes intactes sur %d.\n", good, all);
    check(good == 16 && all == 16, "lignes écrites entre deux dessins");
}
#else
static void start_bus(void)
{
    spi_bus_config_t bus = {.sclk_io_num = PIN_SCK, .mosi_io_num = PIN_MOSI, .miso_io_num = PIN_MISO,
                            .quadwp_io_num = -1, .quadhd_io_num = -1};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
}
#endif

void app_main(void)
{
    vTaskDelay(pdMS_TO_TICKS(3000)); // Laisse le temps d'ouvrir la console.
    local_time_set_zone(TIMEZONE_PARIS);
    settimeofday(&(struct timeval){.tv_sec = TRIAL_START}, NULL);
    start_bus();
    journal_init(SPI2_HOST, PIN_CARD);
    set_up_plug();

    restart_t restart;
    bool crashed = journal_restarted_after_error(&restart);
    if (!crashed || crash_mark != CRASH_MARK) {
        printf("--- Premier démarrage\n");
        count_lines();
        add_timed(event(JOURNAL_WAKE_UP));
        add_sync(0);
        for (unsigned cause = PLUG_SEND_INTERRUPTED; cause <= PLUG_STATE_UNKNOWN; cause <<= 1) {
            add_sync(cause);
        }
#ifdef WITH_SCREEN
        share_bus();
#endif
        check_deletion();
        write_month();
        count_lines();
        print_file();
        journal_close();
        crash_mark = CRASH_MARK;
        printf("--- Plantage provoqué\n");
        vTaskDelay(pdMS_TO_TICKS(200));
        abort();
    }
    crash_mark = 0;
    printf("--- Après le plantage\n");
    check(restart == RESTART_CRASH, "plantage reconnu");
    journal_event_t noted = event(JOURNAL_RESTART);
    noted.restart = restart;
    add_timed(noted);
    print_file();
    count_lines();
    journal_print_kept(stdout, true);
    journal_close();
    printf("--- Fin. Retirer la carte microSD, puis redémarrer : l'essai doit aller au bout sans elle.\n");
}
