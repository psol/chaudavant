// SPDX-License-Identifier: MPL-2.0
// La boucle principale avec FreeRTOS : la file d'actions sous son verrou, la notification et les boîtes aux lettres.
#include "main_loop.h"

#include "action_queue.h"
#include "durations.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "inbox.h"
#include "loop.h"

#define NOTE_COUNT 6 // Un échange note moins d'événements.
#define RETRY_MS 10 // Entre deux essais, si la file d'actions est pleine.
// Le plus long échange, puis le temps que la boucle le voie.
#define CONSOLE_WAIT_MS (EXCHANGE_MAX_MS + 10 * SECOND_MS)

// On ne sait attendre qu'un bit levé : il en faut un pour chaque réponse.
#define CONSOLE_READY (1 << 0)
#define CONSOLE_NOT_READY (1 << 1)

static struct {
    SemaphoreHandle_t lock;
    StaticSemaphore_t lock_memory;
    action_queue_t queue; // Protégée par `lock`.
    QueueHandle_t report; // Boîte aux lettres : une file d'une seule place.
    StaticQueue_t report_memory;
    uint8_t report_storage[sizeof(exchange_report_t)];
    QueueHandle_t notes;  // Les événements à noter au journal.
    StaticQueue_t notes_memory;
    uint8_t notes_storage[NOTE_COUNT * sizeof(journal_note_t)];
    EventGroupHandle_t console;
    StaticEventGroup_t console_memory;
    TaskHandle_t volatile task;
} inbox;

static loop_t loop; // Trop grande pour la pile.

static void lock(void)
{
    xSemaphoreTake(inbox.lock, portMAX_DELAY);
}

static void unlock(void)
{
    xSemaphoreGive(inbox.lock);
}

static void wake_loop(void)
{
    // Sinon, la boucle n'a pas commencé : elle videra ses files à son premier tour.
    if (inbox.task) {
        xTaskNotifyGive(inbox.task);
    }
}

static bool try_to_post(action_t action)
{
    lock();
    bool posted = action_queue_push(&inbox.queue, action);
    unlock();
    wake_loop();
    return posted;
}

void post_action(action_t action)
{
    configASSERT(inbox.task != xTaskGetCurrentTaskHandle());
    while (!try_to_post(action)) {
        vTaskDelay(pdMS_TO_TICKS(RETRY_MS));
    }
}

void post_finger_move(int x, int y, uint32_t ms)
{
    try_to_post((action_t){.type = ACTION_MOVE, .point = {x, y, ms}});
}

void post_exchange_report(const exchange_report_t *report)
{
    xQueueOverwrite(inbox.report, report);
    post_action((action_t){.type = ACTION_EXCHANGE_DONE, .exchange.number = report->number});
}

void post_journal_event(const journal_event_t *event)
{
    configASSERT(inbox.task != xTaskGetCurrentTaskHandle());
    journal_note_t note; // Environ 1 Ko.
    journal_note_copy(&note, event);
    xQueueSend(inbox.notes, &note, portMAX_DELAY);
    wake_loop();
}

bool start_technical_mode(technical_mode_t mode)
{
    post_action((action_t){.type = ACTION_MODE_STARTED, .mode = mode});
    EventBits_t bits =
        xEventGroupWaitBits(inbox.console, CONSOLE_READY, pdFALSE, pdFALSE, pdMS_TO_TICKS(CONSOLE_WAIT_MS));
    return bits & CONSOLE_READY;
}

void end_technical_mode(void)
{
    post_action((action_t){.type = ACTION_MODE_ENDED});
    // Sinon, un nouveau mode demandé aussitôt croirait la boucle déjà prête.
    xEventGroupWaitBits(inbox.console, CONSOLE_NOT_READY, pdFALSE, pdFALSE, pdMS_TO_TICKS(CONSOLE_WAIT_MS));
}

void inbox_set_console_ready(bool ready)
{
    xEventGroupClearBits(inbox.console, ready ? CONSOLE_NOT_READY : CONSOLE_READY);
    xEventGroupSetBits(inbox.console, ready ? CONSOLE_READY : CONSOLE_NOT_READY);
}

size_t inbox_take(action_t *actions, size_t max)
{
    lock();
    size_t count = action_queue_pop(&inbox.queue, actions, max);
    unlock();
    return count;
}

bool inbox_is_ready(void)
{
    lock();
    bool ready = action_queue_is_ready(&inbox.queue);
    unlock();
    return ready;
}

bool inbox_read_report(exchange_report_t *report)
{
    return xQueuePeek(inbox.report, report, 0);
}

bool inbox_take_note(journal_note_t *note)
{
    return xQueueReceive(inbox.notes, note, 0);
}

void main_loop_init(const main_loop_functions_t *functions)
{
    inbox.lock = xSemaphoreCreateMutexStatic(&inbox.lock_memory);
    inbox.report = xQueueCreateStatic(1, sizeof(exchange_report_t), inbox.report_storage, &inbox.report_memory);
    inbox.notes =
        xQueueCreateStatic(NOTE_COUNT, sizeof(journal_note_t), inbox.notes_storage, &inbox.notes_memory);
    inbox.console = xEventGroupCreateStatic(&inbox.console_memory);
    action_queue_init(&inbox.queue);
    // En mémoire interne : l'envoi à l'écran serait huit fois plus lent depuis la mémoire externe. Réservée au démarrage, car les
    // données fixes de l'ESP32 n'ont pas la place. Voir specs/design.md, « Les deux images de l'écran ».
    uint8_t *page_bits =
        heap_caps_malloc(PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    configASSERT(page_bits);
    loop_init(&loop, functions, page_bits);
}

_Noreturn void main_loop_run(const main_loop_start_t *start)
{
    inbox.task = xTaskGetCurrentTaskHandle();
    loop_start(&loop, start);
    while (true) {
        loop_turn(&loop);
        // Une notification arrivée depuis inbox_take() fait revenir tout de suite. Le tic en plus évite de se réveiller
        // juste avant l'échéance, pour rien.
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(loop_wait_ms(&loop)) + 1);
    }
}
