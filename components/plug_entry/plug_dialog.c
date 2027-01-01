// SPDX-License-Identifier: MPL-2.0
#include "plug_dialog.h"

#include <stdio.h>
#include <stdlib.h>

#include "line_input.h"

static const char *const STEPS[] = {
    [PROVISIONING_SEARCH] = "Étape 1 sur 3 : recherche de la prise...\n",
    [PROVISIONING_TIME] = "Étape 2 sur 3 : mise à l'heure de la prise...\n",
    [PROVISIONING_WIFI] = "Étape 3 sur 3 : coupure du WiFi de la prise...\n",
};

static const char *const RESULTS[] = {
    [PROVISIONING_DONE] = "Mise en service réussie. La programmation part maintenant.\n",
    [PROVISIONING_NO_TIME] = "Échec : le contrôleur n'a pas l'heure. Vérifier le réseau avec la commande wifi.\n",
    [PROVISIONING_NO_ANSWER] = "Échec : la prise ne répond pas. La rapprocher, puis recommencer.\n",
    [PROVISIONING_UNSUPPORTED] = "Échec : il faut une Shelly Plug M Gen3 en firmware 1.x.\n",
    [PROVISIONING_TIME_FAILED] = "Échec : la prise n'a pas pris l'heure. Recommencer.\n",
    [PROVISIONING_WIFI_FAILED] = "Échec : le WiFi de la prise n'est pas coupé. Recommencer.\n",
    [PROVISIONING_NOT_SAVED] = "Échec : le contrôleur n'a pas pu enregistrer la prise. Recommencer.\n",
};

// Le rappel d'une étape n'a pas de paramètre à lui : la console n'exécute qu'une commande à la fois.
static void (*write_step)(const char *text);

static void show_step(provisioning_step_t step)
{
    write_step(STEPS[step]);
}

// Le rang de la prise choisie, ou -1.
static int ask_which(const plug_dialog_port_t *port, const found_plug_t *found, int count)
{
    char line[96], text[4];
    for (int i = 0; i < count; i++) {
        snprintf(line, sizeof(line), "  %d : %s, signal %d dBm\n", i + 1, found[i].name, found[i].rssi);
        port->write(line);
    }
    port->write("Numéro de la prise à mettre en service : ");
    line_input_t input;
    line_input_start(&input, text, sizeof(text), false);
    line_state_t state;
    do {
        char echo[4];
        state = line_input_add(&input, port->read_character(), echo);
        port->write(echo);
    } while (state == LINE_READING);
    port->write("\n");
    int number = atoi(text);
    return state == LINE_DONE && number >= 1 && number <= count ? number - 1 : -1;
}

static void search_and_provision(const plug_dialog_port_t *port)
{
    show_step(PROVISIONING_SEARCH);
    found_plug_t found[PLUG_FOUND_MAX];
    int count = port->search(found);
    if (count == 0) {
        port->write("Échec : aucune prise trouvée. Vérifier qu'elle est branchée et proche, puis recommencer.\n");
        return;
    }
    int chosen = count == 1 ? 0 : ask_which(port, found, count);
    if (chosen < 0) {
        port->write("Rien n'est changé.\n");
        return;
    }
    char line[64];
    snprintf(line, sizeof(line), "Prise %s\n", found[chosen].name);
    port->write(line);
    provisioning_result_t result = port->provision(&found[chosen].address, show_step);
    if (result == PROVISIONING_DONE) {
        port->provisioned();
    }
    port->write(RESULTS[result]);
}

static bool start(const plug_dialog_port_t *port, technical_mode_t mode)
{
    write_step = port->write;
    bool started = port->start_mode(mode);
    if (!started) {
        port->write("Échec : le contrôleur est occupé. Recommencer dans une minute.\n");
    }
    return started;
}

void plug_dialog_provision(const plug_dialog_port_t *port)
{
    if (start(port, MODE_PROVISIONING)) {
        search_and_provision(port);
        port->end_mode();
    }
}

void plug_dialog_wifi(const plug_dialog_port_t *port, bool enabled)
{
    if (!port->has_plug()) {
        port->write("Aucune prise n'est en service.\n");
        return;
    }
    if (!enabled) {
        // L'échange qui suit la fin du mode le coupe de toute façon. Ici, on dit tout de suite ce qu'il en est.
        bool cut = port->switch_wifi(false);
        port->end_mode();
        port->write(cut ? "Le WiFi de la prise est coupé.\n"
                        : "Échec : la prise ne répond pas. Son WiFi sera coupé dès qu'elle répondra.\n");
        return;
    }
    if (!start(port, MODE_PLUG_WIFI)) {
        return;
    }
    if (port->switch_wifi(true)) {
        port->write("Le WiFi de la prise est actif, pendant 30 minutes au plus. Pour le couper : plug wifi off\n");
    } else {
        port->end_mode();
        port->write("Échec : la prise n'a pas activé son WiFi.\n");
    }
}
