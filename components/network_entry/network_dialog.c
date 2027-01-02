// SPDX-License-Identifier: MPL-2.0
#include "network_dialog.h"

#include <stdio.h>
#include <string.h>

#include "line_input.h"
#include "local_time.h"

#define PASSWORD_MIN 8 // Imposé par le WiFi, sauf pour un réseau ouvert.

static const char *const RESULTS[] = {
    [NETWORK_OK] = "Connexion réussie.",
    [NETWORK_NOT_SET] = "Aucun réseau enregistré.",
    [NETWORK_NOT_FOUND] = "Échec : réseau introuvable. Vérifier son nom.",
    [NETWORK_REFUSED] = "Échec : connexion refusée. Vérifier le mot de passe.",
    [NETWORK_NOT_JOINED] = "Échec : le réseau ne répond pas.",
    [NETWORK_SERVER_SILENT] = "Connexion réussie, mais le serveur de temps ne répond pas.",
    [NETWORK_FAILED] = "Échec : erreur interne.",
};

static bool ask(const network_dialog_port_t *port, const char *question, char *text, size_t size, bool hidden)
{
    line_input_t input;
    line_input_start(&input, text, size, hidden);
    port->write(question);
    line_state_t state;
    do {
        char echo[4];
        state = line_input_add(&input, port->read_character(), echo);
        port->write(echo);
    } while (state == LINE_READING);
    port->write("\n");
    if (state == LINE_TOO_LONG) {
        port->write("Trop long. ");
    }
    return state == LINE_DONE;
}

static void try_network(const network_dialog_port_t *port)
{
    port->write("Connexion en cours...\n");
    server_reading_t reading = port->read_server();
    port->write(RESULTS[reading.result]);
    if (reading.result == NETWORK_OK) {
        char line[40];
        int second = local_from_utc(reading.time).second;
        snprintf(line, sizeof(line), " Heure lue : %d:%02d:%02d.", second / 3600, second / 60 % 60, second % 60);
        port->write(line);
    }
    port->write("\n");
}

static void enter_network(const network_dialog_port_t *port)
{
    char name[NETWORK_NAME_SIZE], password[NETWORK_PASSWORD_SIZE] = "";
    if (!ask(port, "Nom du réseau : ", name, sizeof(name), false) || name[0] == '\0' ||
        !ask(port, "Mot de passe, non affiché (vide pour un réseau ouvert) : ", password, sizeof(password),
             true)) {
        port->write("Rien n'est changé.\n");
    } else if (password[0] != '\0' && strlen(password) < PASSWORD_MIN) {
        port->write("Un mot de passe WiFi a au moins 8 caractères. Rien n'est changé.\n");
    } else if (!port->save(name, password)) {
        port->write("Échec : réseau non enregistré.\n");
    } else {
        port->write("Réseau enregistré. ");
        try_network(port);
    }
    memset(password, 0, sizeof(password));
}

void network_dialog_run(const network_dialog_port_t *port)
{
    if (!port->start_mode()) {
        port->write("Le contrôleur est occupé, ou le WiFi de la prise est actif. Recommencer dans une minute.\n");
        return;
    }
    enter_network(port);
    port->end_mode();
}
