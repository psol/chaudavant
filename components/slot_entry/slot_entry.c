// SPDX-License-Identifier: MPL-2.0
#include "slot_entry.h"

#include <string.h>

#define HOUR_INVALID (-1) // span_is_valid() la refuse.

static bool is_digit(char character)
{
    return character >= '0' && character <= '9';
}

static int read_hour(const char *text)
{
    int hour = 0, digits = 0;
    for (; is_digit(*text) && digits < 2; digits++) {
        hour = hour * 10 + *text++ - '0';
    }
    if (!digits || text[0] != ':' || !is_digit(text[1]) || !is_digit(text[2]) || text[3]) {
        return HOUR_INVALID;
    }
    int minute = (text[1] - '0') * 10 + text[2] - '0';
    return minute < 60 ? hour * 60 + minute : HOUR_INVALID;
}

// Faux si le nom ne tient pas dans la demande.
static bool copy_name(slot_request_t *request, const char *name)
{
    size_t length = strlen(name);
    if (length >= sizeof(request->name)) {
        return false;
    }
    memcpy(request->name, name, length + 1);
    return true;
}

slot_result_t slot_entry_add(slot_change_t change, const char *start, const char *end, const char *name)
{
    slot_request_t request = {.span = {read_hour(start), read_hour(end)}};
    return copy_name(&request, name) ? change(ACTION_SLOT_ADDED, &request) : SLOT_REFUSED_NAME;
}

slot_result_t slot_entry_rename(slot_change_t change, int slot, const char *name)
{
    slot_request_t request = {.slot = slot};
    return copy_name(&request, name) ? change(ACTION_SLOT_RENAMED, &request) : SLOT_REFUSED_NAME;
}

slot_result_t slot_entry_remove(slot_change_t change, int slot)
{
    return change(ACTION_SLOT_REMOVED, &(slot_request_t){.slot = slot});
}

const char *slot_entry_text(slot_result_t result)
{
    switch (result) {
    case SLOT_OK:
        return "C'est fait.";
    case SLOT_REFUSED_FULL:
        return "Refusé : il y a déjà cinq plages. En retirer une d'abord.";
    case SLOT_REFUSED_FEW:
        return "Refusé : il doit rester au moins deux plages.";
    case SLOT_REFUSED_NAME:
        return "Refusé : le nom est vide ou trop long.";
    case SLOT_REFUSED_WIDE:
        return "Refusé : l'écran ne peut pas montrer ce nom. Il est trop large, ou contient un caractère inconnu.";
    case SLOT_REFUSED_TAKEN:
        return "Refusé : une autre plage porte déjà ce nom.";
    case SLOT_REFUSED_SPAN:
        return "Refusé : la plage va de 0:00 à 24:00 au plus, par pas de 5 minutes, et dure au moins 15 minutes.";
    case SLOT_REFUSED_UNKNOWN:
        return "Refusé : cette plage n'existe pas.";
    case SLOT_REFUSED_BUSY:
        return "Refusé : le contrôleur est occupé. Recommencer.";
    }
    return "";
}
_Static_assert(SLOT_MAX == 5 && SLOT_COUNT_MIN == 2 && SLOT_STEP == 5 && SLOT_MIN == 15, "Ces phrases citent les limites");
