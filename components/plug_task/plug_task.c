// SPDX-License-Identifier: MPL-2.0
#include "plug_task.h"

#include <sys/time.h>

#include "controller_clock.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "local_time.h"
#include "main_loop.h"
#include "plug_exchange.h"
#include "plug_link.h"
#include "plug_store.h"

static const char *TAG = "plug_task";

#define STACK_SIZE 10240
#define PRIORITY 4
#define ANSWER_COUNT 4

// Ce que demande la console.
typedef struct {
    enum { COMMAND_SEARCH, COMMAND_PROVISION, COMMAND_WIFI_ON, COMMAND_WIFI_OFF } kind;
    plug_address_t address;
} command_t;

// Ce qu'elle reçoit : des étapes, puis une réponse.
typedef struct {
    bool is_step;
    provisioning_step_t step;
    provisioning_result_t result;
    bool done;
    int count;
    found_plug_t found[PLUG_FOUND_MAX];
} answer_t;

static struct {
    TaskHandle_t task;
    SemaphoreHandle_t work;  // Une boîte aux lettres vient de recevoir quelque chose.
    QueueHandle_t requests;  // Boîtes aux lettres : une seule place.
    QueueHandle_t commands;
    QueueHandle_t answers;
    uint32_t number;         // L'échange en cours. Seule la tâche s'en sert.
} plug;

// L'accord et l'abandon ---------------------------------------------------------------------------------

// Une seule valeur porte le numéro de l'échange et la réponse. La dernière gagne : un abandon remplace un accord pas encore
// lu, et une réponse à un ancien échange ne convient pas au suivant.
static uint32_t verdict(uint32_t number, bool abandoned)
{
    return number << 1 | abandoned;
}

void plug_allow_correction(uint32_t number)
{
    xTaskNotify(plug.task, verdict(number, false), eSetValueWithOverwrite);
}

void plug_abandon_exchange(uint32_t number)
{
    xTaskNotify(plug.task, verdict(number, true), eSetValueWithOverwrite);
}

static uint32_t last_verdict(void)
{
    return ulTaskNotifyValueClear(NULL, 0); // N'efface rien : aucun bit n'est donné.
}

static bool is_abandoned(uint32_t number)
{
    return last_verdict() == verdict(number, true);
}

static bool ask_agreement(uint32_t number)
{
    post_action((action_t){.type = ACTION_CORRECTION_STARTED, .exchange.number = number});
    while (last_verdict() != verdict(number, false)) {
        if (is_abandoned(number)) {
            return false;
        }
        // Si la réponse est arrivée entre-temps, n'attend pas. La boucle répond toujours : un accord, ou un abandon.
        xTaskNotifyWait(0, 0, NULL, portMAX_DELAY);
    }
    return true;
}

// Ce dont l'échange a besoin ------------------------------------------------------------------------------

static bool call(const char *method, const char *params, char *response, size_t size)
{
    return !is_abandoned(plug.number) && plug_link_call(method, params, response, size);
}

static int64_t now_ms(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec * INT64_C(1000) + now.tv_usec / 1000;
}

static void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static const plug_exchange_functions_t FUNCTIONS = {
    .port = {plug_link_connect, plug_link_disconnect, call, now_ms, wait_ms},
    .read_server = controller_clock_read_server,
    .ask_agreement = ask_agreement,
    .is_abandoned = is_abandoned,
    .post = post_action,
    .finish = post_exchange_report,
    .note = post_journal_event,
};

// Les commandes de la console -----------------------------------------------------------------------------

static void send_step(provisioning_step_t step)
{
    answer_t answer = {.is_step = true, .step = step};
    xQueueSend(plug.answers, &answer, portMAX_DELAY);
}

static provisioning_result_t provision(const plug_address_t *address)
{
    if (now_ms() / 1000 < EARLIEST_UTC) {
        bool answered = controller_clock_read_server().result == NETWORK_OK;
        post_action((action_t){.type = answered ? ACTION_SERVER_READ : ACTION_SERVER_SILENT});
        if (!answered) {
            return PROVISIONING_NO_TIME;
        }
    }
    provisioning_result_t result = provision_plug(&FUNCTIONS.port, address, send_step);
    return result == PROVISIONING_DONE && !plug_store_save(address) ? PROVISIONING_NOT_SAVED : result;
}

static void run_command(const command_t *command)
{
    static answer_t answer;
    answer = (answer_t){0};
    plug.number = 0; // Aucun échange : rien ne peut être abandonné.
    plug_address_t address;
    switch (command->kind) {
    case COMMAND_SEARCH:
        answer.count = plug_link_search(answer.found);
        break;
    case COMMAND_PROVISION:
        answer.result = provision(&command->address);
        break;
    case COMMAND_WIFI_ON:
    case COMMAND_WIFI_OFF:
        answer.done = plug_store_load(&address) &&
                      switch_plug_wifi(&FUNCTIONS.port, &address, command->kind == COMMAND_WIFI_ON);
        break;
    }
    xQueueSend(plug.answers, &answer, portMAX_DELAY);
}

// La tâche -----------------------------------------------------------------------------------------------

static void run(void *context)
{
    static exchange_request_t request; // Trop grande pour la pile.
    while (true) {
        xSemaphoreTake(plug.work, portMAX_DELAY);
        command_t command;
        if (xQueueReceive(plug.commands, &command, 0)) {
            run_command(&command);
        }
        if (xQueueReceive(plug.requests, &request, 0)) {
            plug.number = request.number;
            plug_address_t address;
            bool known = plug_store_load(&address);
            plug_exchange_run(&request, known ? &address : NULL, &FUNCTIONS);
        }
    }
}

void plug_start_exchange(const exchange_request_t *request)
{
    xQueueOverwrite(plug.requests, request);
    xSemaphoreGive(plug.work);
}

// Attend la réponse, et fait suivre les étapes.
static void ask(const command_t *command, answer_t *answer, void (*on_step)(provisioning_step_t))
{
    xQueueSend(plug.commands, command, portMAX_DELAY);
    xSemaphoreGive(plug.work);
    while (xQueueReceive(plug.answers, answer, portMAX_DELAY) && answer->is_step) {
        on_step(answer->step);
    }
}

bool plug_is_known(void)
{
    plug_address_t address;
    return plug_store_load(&address);
}

int plug_search(found_plug_t found[PLUG_FOUND_MAX])
{
    answer_t answer;
    ask(&(command_t){.kind = COMMAND_SEARCH}, &answer, NULL);
    for (int i = 0; i < answer.count; i++) {
        found[i] = answer.found[i];
    }
    return answer.count;
}

provisioning_result_t plug_provision(const plug_address_t *address, void (*on_step)(provisioning_step_t step))
{
    answer_t answer;
    ask(&(command_t){.kind = COMMAND_PROVISION, .address = *address}, &answer, on_step);
    return answer.result;
}

bool plug_switch_wifi(bool enabled)
{
    answer_t answer;
    ask(&(command_t){.kind = enabled ? COMMAND_WIFI_ON : COMMAND_WIFI_OFF}, &answer, NULL);
    return answer.done;
}

bool plug_task_start(void)
{
    plug.work = xSemaphoreCreateBinary();
    plug.requests = xQueueCreate(1, sizeof(exchange_request_t));
    plug.commands = xQueueCreate(1, sizeof(command_t));
    plug.answers = xQueueCreate(ANSWER_COUNT, sizeof(answer_t));
    if (!plug.work || !plug.requests || !plug.commands || !plug.answers || !plug_link_init() ||
        xTaskCreate(run, "plug", STACK_SIZE, NULL, PRIORITY, &plug.task) != pdPASS) {
        ESP_LOGE(TAG, "Bluetooth non démarré");
        return false;
    }
    return true;
}
