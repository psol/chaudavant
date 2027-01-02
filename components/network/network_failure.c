// SPDX-License-Identifier: MPL-2.0
#include "network.h"

const char *network_failure(network_result_t result)
{
    switch (result) {
    case NETWORK_OK:
        return NULL;
    case NETWORK_NOT_SET:
        return "heure non lue : aucun réseau WiFi enregistré, ou illisible";
    case NETWORK_NOT_FOUND:
        return "heure non lue : réseau WiFi introuvable";
    case NETWORK_REFUSED:
        return "heure non lue : connexion au WiFi refusée, sans doute le mot de passe";
    case NETWORK_NOT_JOINED:
        return "heure non lue : le réseau WiFi ne répond pas";
    case NETWORK_SERVER_SILENT:
        return "heure non lue : WiFi connecté, mais le serveur de temps ne répond pas";
    case NETWORK_FAILED:
        break;
    }
    return "heure non lue : erreur interne du WiFi";
}
