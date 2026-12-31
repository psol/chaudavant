// SPDX-License-Identifier: MPL-2.0
#include "journal.h"

#include "driver/sdspi_host.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "journal_files.h"

#define FLASH_ROOT "/flash"
#define CARD_ROOT "/sdcard"
#define CARD_RETRY_US (60 * 1000000LL) // Chercher une carte absente prend 200 ms : on ne le fait pas à chaque ligne.

static const char *TAG = "journal";

static struct {
    spi_host_device_t host;
    gpio_num_t card_select;
    sdmmc_card_t *card;  // NULL si la carte n'est pas montée.
    int64_t next_try_us; // Avant cet instant, on ne cherche plus la carte.
    bool flash;          // La partition du journal est montée.
} journal;

static char line[JOURNAL_LINE_SIZE]; // Trop grande pour la pile.

static int64_t flash_space(const char *root)
{
    (void)root;
    size_t total, used;
    return esp_littlefs_info(JOURNAL_PARTITION, &total, &used) == ESP_OK ? (int64_t)total - used : -1;
}

static int64_t card_space(const char *root)
{
    uint64_t total, available;
    return esp_vfs_fat_info(root, &total, &available) == ESP_OK ? (int64_t)available : -1;
}

static const journal_store_t FLASH = {FLASH_ROOT, 2 * JOURNAL_NEED, flash_space};
static const journal_store_t CARD = {CARD_ROOT, 1024 * 1024, card_space};

static void mount_flash(void)
{
    if (journal.flash) {
        return;
    }
    // La partition ne contient que le journal : illisible, on la formate.
    esp_vfs_littlefs_conf_t config = {
        .base_path = FLASH_ROOT,
        .partition_label = JOURNAL_PARTITION,
        .format_if_mount_failed = true,
    };
    esp_err_t error = esp_vfs_littlefs_register(&config);
    journal.flash = error == ESP_OK;
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "partition du journal : %s", esp_err_to_name(error));
    }
}

void journal_init(spi_host_device_t host, gpio_num_t card_select)
{
    journal.host = host;
    journal.card_select = card_select;
    esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE); // Une carte absente n'est pas une erreur.
    mount_flash();
}

static bool mount_card(void)
{
    if (journal.card) {
        return true;
    }
    if (esp_timer_get_time() < journal.next_try_us) {
        return false;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = journal.host;
    sdspi_device_config_t device = SDSPI_DEVICE_CONFIG_DEFAULT();
    device.host_id = journal.host;
    device.gpio_cs = journal.card_select;
    // Jamais de formatage : la carte appartient à l'utilisateur.
    esp_vfs_fat_mount_config_t mount = {.format_if_mount_failed = false, .max_files = 1};
    esp_err_t error = esp_vfs_fat_sdspi_mount(CARD_ROOT, &host, &device, &mount, &journal.card);
    if (error != ESP_OK) {
        journal.card = NULL;
        journal.next_try_us = esp_timer_get_time() + CARD_RETRY_US;
        ESP_LOGI(TAG, "pas de carte microSD utilisable : %s", esp_err_to_name(error));
    }
    return error == ESP_OK;
}

static void unmount_card(void)
{
    if (journal.card) {
        esp_vfs_fat_sdcard_unmount(CARD_ROOT, journal.card);
        journal.card = NULL;
    }
}

void journal_close(void)
{
    unmount_card();
    if (journal.flash) {
        esp_vfs_littlefs_unregister(JOURNAL_PARTITION);
        journal.flash = false;
    }
}

void journal_add(const journal_event_t *event)
{
    journal_line(event, line);
    mount_flash();
    if (journal.flash && !journal_append(&FLASH, event->utc, line)) {
        ESP_LOGE(TAG, "écriture impossible dans la mémoire du contrôleur");
    }
    if (mount_card() && !journal_append(&CARD, event->utc, line)) {
        ESP_LOGW(TAG, "écriture impossible sur la carte microSD");
        unmount_card(); // Retirée, peut-être. On la cherchera de nouveau.
    }
}

bool journal_restarted_after_error(restart_t *restart)
{
    switch (esp_reset_reason()) {
    case ESP_RST_PANIC:
    case ESP_RST_CPU_LOCKUP:
        *restart = RESTART_CRASH;
        return true;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        *restart = RESTART_WATCHDOG;
        return true;
    case ESP_RST_BROWNOUT:
    case ESP_RST_PWR_GLITCH:
        *restart = RESTART_LOW_VOLTAGE;
        return true;
    default:
        return false;
    }
}

void journal_print_kept(FILE *output, bool incidents_only)
{
    mount_flash();
    if (journal.flash) {
        journal_print(&FLASH, output, incidents_only);
    }
}
