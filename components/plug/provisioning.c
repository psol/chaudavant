// SPDX-License-Identifier: MPL-2.0
#include "provisioning.h"

#include "plug_check.h"
#include "plug_commands.h"

// Réglages.
#define ATTEMPTS 3
#define RETRY_MS 1000

static provisioning_result_t result_of(plug_answer_t answer, provisioning_result_t refused)
{
    return answer == PLUG_DONE ? PROVISIONING_DONE : answer == PLUG_REFUSED ? refused : PROVISIONING_NO_ANSWER;
}

static provisioning_result_t set_up_time(const plug_port_t *port)
{
    plug_answer_t answer = plug_set_zone(port);
    if (answer == PLUG_DONE) {
        answer = plug_set_time(port);
    }
    plug_reading_t reading;
    if (answer == PLUG_DONE) {
        answer = plug_read(port, &reading);
    }
    if (answer == PLUG_DONE) {
        int64_t gap = reading.report.time - port->now_ms() / 1000;
        bool right = reading.report.has_time && gap >= -PLUG_CLOCK_TOLERANCE && gap <= PLUG_CLOCK_TOLERANCE;
        answer = right ? PLUG_DONE : PLUG_REFUSED;
    }
    return result_of(answer, PROVISIONING_TIME_FAILED);
}

static provisioning_result_t set_up(const plug_port_t *port, void (*on_step)(provisioning_step_t))
{
    bool supported;
    provisioning_result_t result = result_of(plug_read_model(port, &supported), PROVISIONING_UNSUPPORTED);
    if (result != PROVISIONING_DONE) {
        return result;
    }
    if (!supported) {
        return PROVISIONING_UNSUPPORTED;
    }
    on_step(PROVISIONING_TIME);
    result = set_up_time(port);
    if (result != PROVISIONING_DONE) {
        return result;
    }
    on_step(PROVISIONING_WIFI);
    return result_of(plug_set_wifi(port, false), PROVISIONING_WIFI_FAILED);
}

static bool connect(const plug_port_t *port, const plug_address_t *address)
{
    for (int attempt = 1; !port->connect(address); attempt++) {
        port->disconnect();
        if (attempt == ATTEMPTS) {
            return false;
        }
        port->wait_ms(RETRY_MS);
    }
    return true;
}

provisioning_result_t provision_plug(const plug_port_t *port, const plug_address_t *address,
                                     void (*on_step)(provisioning_step_t step))
{
    provisioning_result_t result = connect(port, address) ? set_up(port, on_step) : PROVISIONING_NO_ANSWER;
    port->disconnect();
    return result;
}

bool switch_plug_wifi(const plug_port_t *port, const plug_address_t *address, bool enabled)
{
    bool done = connect(port, address) && plug_set_wifi(port, enabled) == PLUG_DONE;
    port->disconnect();
    return done;
}
