// SPDX-License-Identifier: MPL-2.0
//
// Protocole de l'IT8951 : commandes et registres vérifiés dans les pilotes M5EPD (MIT) et
// M5GFX (BSD) de M5Stack.
#include "epd.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Broches du M5Paper v1.1.
#define PIN_MAIN_POWER GPIO_NUM_2
#define PIN_EXT_POWER GPIO_NUM_5
#define PIN_EPD_POWER GPIO_NUM_23
#define PIN_SD_CS GPIO_NUM_4
#define PIN_CS GPIO_NUM_15
#define PIN_SCK GPIO_NUM_14
#define PIN_MOSI GPIO_NUM_12
#define PIN_MISO GPIO_NUM_13
#define PIN_READY GPIO_NUM_27

// Réglages.
#define WRITE_CLOCK_HZ 40000000  // Comme M5GFX sur le M5Paper. M5EPD se limite à 10 MHz.
#define READ_CLOCK_HZ 2000000
#define READY_TIMEOUT_US 3000000
#define IDLE_TIMEOUT_US 5000000
#define POWER_OFF_MS 200
#define POWER_ON_MS 1000  // Comme M5EPD.
#define VCOM_MV 2300      // -2,30 V, comme M5EPD.
#define CHUNK_BYTES 3840

// Commandes et registres.
#define CMD_SYS_RUN 0x0001
#define CMD_REG_READ 0x0010
#define CMD_REG_WRITE 0x0011
#define CMD_LOAD_AREA 0x0021
#define CMD_LOAD_END 0x0022
#define CMD_DISPLAY_BUFFER 0x0037
#define CMD_VCOM 0x0039
#define CMD_DEVICE_INFO 0x0302
#define REG_PACKED_WRITE 0x0004
#define REG_IMAGE_ADDRESS 0x0208
#define REG_ENGINES 0x1224
#define PREAMBLE_COMMAND 0x6000
#define PREAMBLE_WRITE 0x0000
#define PREAMBLE_READ 0x1000
#define LOAD_FORMAT 0x0120  // Gros-boutiste, 4 bits par pixel, sans rotation.

static spi_device_handle_t writer;
static spi_device_handle_t reader;
static uint8_t *chunk;
static uint32_t image_address;

static bool wait_ready(void)
{
    int64_t start = esp_timer_get_time();
    while (!gpio_get_level(PIN_READY)) {
        int64_t elapsed = esp_timer_get_time() - start;
        if (elapsed > READY_TIMEOUT_US) {
            return false;
        }
        if (elapsed > 2000) {
            vTaskDelay(1);
        }
    }
    return true;
}

static bool send(const uint8_t *data, int size)
{
    spi_transaction_t transaction = {.length = size * 8};
    if (size <= 4) {
        transaction.flags = SPI_TRANS_USE_TXDATA;
        memcpy(transaction.tx_data, data, size);
    } else {
        transaction.tx_buffer = data;
    }
    return spi_device_polling_transmit(writer, &transaction) == ESP_OK;
}

static bool send_word(uint16_t word)
{
    uint8_t bytes[2] = {word >> 8, word & 0xff};
    return send(bytes, sizeof(bytes));
}

static bool packet(uint16_t preamble, uint16_t word)
{
    if (!wait_ready()) {
        return false;
    }
    gpio_set_level(PIN_CS, 0);
    bool ok = send_word(preamble) && wait_ready() && send_word(word);
    gpio_set_level(PIN_CS, 1);
    return ok;
}

static bool command(uint16_t code, const uint16_t *args, int count)
{
    bool ok = packet(PREAMBLE_COMMAND, code);
    for (int i = 0; ok && i < count; i++) {
        ok = packet(PREAMBLE_WRITE, args[i]);
    }
    return ok;
}

static bool read_words(uint16_t *words, int count)
{
    if (!wait_ready()) {
        return false;
    }
    gpio_set_level(PIN_CS, 0);
    bool ok = send_word(PREAMBLE_READ) && wait_ready();
    // Le premier mot lu n'a pas de sens.
    for (int i = -1; ok && i < count; i++) {
        spi_transaction_t transaction = {.flags = SPI_TRANS_USE_RXDATA, .rxlength = 16};
        ok = wait_ready() && spi_device_polling_transmit(reader, &transaction) == ESP_OK;
        if (i >= 0) {
            words[i] = transaction.rx_data[0] << 8 | transaction.rx_data[1];
        }
    }
    gpio_set_level(PIN_CS, 1);
    return ok;
}

static bool write_register(uint16_t address, uint16_t value)
{
    return command(CMD_REG_WRITE, (uint16_t[]){address, value}, 2);
}

static bool add_device(int hz, spi_device_handle_t *device)
{
    spi_device_interface_config_t config = {
        .clock_speed_hz = hz,
        .mode = 0,
        .spics_io_num = -1,
        .queue_size = 1,
        .flags = SPI_DEVICE_HALFDUPLEX,
    };
    return spi_bus_add_device(SPI2_HOST, &config, device) == ESP_OK;
}

static bool init_bus(void)
{
    gpio_config_t outputs = {
        .pin_bit_mask = BIT64(PIN_MAIN_POWER) | BIT64(PIN_EXT_POWER) | BIT64(PIN_EPD_POWER) |
                        BIT64(PIN_SD_CS) | BIT64(PIN_CS),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config_t inputs = {.pin_bit_mask = BIT64(PIN_READY), .mode = GPIO_MODE_INPUT};
    spi_bus_config_t bus = {
        .sclk_io_num = PIN_SCK,
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = PIN_MISO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = CHUNK_BYTES,
    };
    // Niveau avant direction : PIN_MAIN_POWER maintient l'alimentation sur batterie.
    gpio_set_level(PIN_MAIN_POWER, 1);
    if (gpio_config(&outputs) != ESP_OK || gpio_config(&inputs) != ESP_OK) {
        return false;
    }
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_set_level(PIN_EXT_POWER, 1);
    gpio_set_level(PIN_SD_CS, 1);
    gpio_set_level(PIN_CS, 1);
    chunk = heap_caps_malloc(CHUNK_BYTES, MALLOC_CAP_DMA);
    return chunk && spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) == ESP_OK &&
           add_device(WRITE_CLOCK_HZ, &writer) && add_device(READ_CLOCK_HZ, &reader);
}

static void print_text(const char *label, const uint16_t *words)
{
    printf("%s ", label);
    for (int i = 0; i < 8; i++) {
        for (int shift = 8; shift >= 0; shift -= 8) {
            char c = words[i] >> shift & 0xff;
            putchar(c >= ' ' && c < 127 ? c : '.');
        }
    }
    printf("\n");
}

bool epd_init(void)
{
    if (!chunk && !init_bus()) {
        return false;
    }
    gpio_set_level(PIN_EPD_POWER, 0);
    vTaskDelay(pdMS_TO_TICKS(POWER_OFF_MS));
    gpio_set_level(PIN_EPD_POWER, 1);
    vTaskDelay(pdMS_TO_TICKS(POWER_ON_MS));

    uint16_t info[20] = {0};
    if (!command(CMD_SYS_RUN, NULL, 0) || !command(CMD_DEVICE_INFO, NULL, 0) ||
        !read_words(info, 20)) {
        return false;
    }
    printf("EPD panel %ux%u, image buffer %04x%04x\n", info[0], info[1], info[3], info[2]);
    if (info[0] != EPD_WIDTH || info[1] != EPD_HEIGHT) {
        return false;
    }
    print_text("EPD firmware", &info[4]);
    print_text("EPD waveform", &info[12]);
    image_address = (uint32_t)info[3] << 16 | info[2];
    return write_register(REG_PACKED_WRITE, 1) &&
           command(CMD_VCOM, (uint16_t[]){1, VCOM_MV}, 2) &&
           write_register(REG_IMAGE_ADDRESS + 2, image_address >> 16) &&
           write_register(REG_IMAGE_ADDRESS, image_address & 0xffff);
}

bool epd_set_write_clock(int hz)
{
    return spi_bus_remove_device(writer) == ESP_OK && add_device(hz, &writer);
}

static bool begin_load(epd_rect_t rect)
{
    uint16_t args[] = {LOAD_FORMAT, rect.x, rect.y, rect.w, rect.h};
    if (!command(CMD_LOAD_AREA, args, 5) || !wait_ready()) {
        return false;
    }
    gpio_set_level(PIN_CS, 0);
    return send_word(PREAMBLE_WRITE);
}

static bool end_load(bool ok)
{
    gpio_set_level(PIN_CS, 1);
    return ok && command(CMD_LOAD_END, NULL, 0) && wait_ready();
}

bool epd_fill(epd_rect_t rect, uint8_t shade)
{
    int left = rect.w * rect.h / 2;
    memset(chunk, shade << 4 | shade, CHUNK_BYTES);
    bool ok = begin_load(rect);
    while (ok && left > 0) {
        int size = left < CHUNK_BYTES ? left : CHUNK_BYTES;
        ok = wait_ready() && send(chunk, size);
        left -= size;
    }
    return end_load(ok);
}

bool epd_load(epd_rect_t rect, epd_shader_t shader, const void *context)
{
    int used = 0;
    bool ok = begin_load(rect);
    for (int y = rect.y; ok && y < rect.y + rect.h; y++) {
        for (int x = rect.x; x < rect.x + rect.w; x += 2) {
            chunk[used++] = shader(x, y, context) << 4 | shader(x + 1, y, context);
        }
        if (used + rect.w / 2 > CHUNK_BYTES || y == rect.y + rect.h - 1) {
            ok = wait_ready() && send(chunk, used);
            used = 0;
        }
    }
    return end_load(ok);
}

bool epd_start(epd_rect_t rect, epd_mode_t mode)
{
    uint16_t args[] = {rect.x, rect.y, rect.w, rect.h, mode, image_address & 0xffff,
                       image_address >> 16};
    return command(CMD_DISPLAY_BUFFER, args, 7);
}

bool epd_active(uint16_t *engines)
{
    return command(CMD_REG_READ, (uint16_t[]){REG_ENGINES}, 1) && read_words(engines, 1);
}

bool epd_wait_idle(void)
{
    int64_t start = esp_timer_get_time();
    uint16_t engines;
    while (epd_active(&engines)) {
        if (!engines) {
            return true;
        }
        if (esp_timer_get_time() - start > IDLE_TIMEOUT_US) {
            return false;
        }
        vTaskDelay(1);
    }
    return false;
}

bool epd_overlap(epd_rect_t a, epd_rect_t b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

epd_rect_t epd_union(epd_rect_t a, epd_rect_t b)
{
    int x = a.x < b.x ? a.x : b.x;
    int y = a.y < b.y ? a.y : b.y;
    int right = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
    int bottom = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
    return (epd_rect_t){x, y, right - x, bottom - y};
}
