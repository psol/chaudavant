// SPDX-License-Identifier: MPL-2.0
// Les lignes de la feuille (AFF-16) : annuler, rétablir, commander la prise et verrouiller l'écran.
#include <stdio.h>

#include "layout.h"
#include "local_time.h"
#include "zones.h"

#define LINE_SIZE 64 // Le plus long texte, avec un nom de plage.

enum {
    ROW_UNDO,
    ROW_REDO,
    ROW_PLUG,
    ROW_LOCK,
};

static void draw_row(page_t *page, targets_t *targets, int row, const char *text, const char *button, action_t action,
                     bool gray)
{
    int middle = SHEET_ROW_Y + row * SHEET_ROW_STEP;
    paint_text(page, &font_notice, text, BAND_MARGIN, middle - font_notice.cap_height / 2, ALIGN_LEFT, PAINT_BLACK);
    if (button) {
        draw_button(page, targets, &(button_look_t){
            .text = button,
            .width = row == ROW_UNDO || row == ROW_REDO ? BUTTON_NARROW : BUTTON_WIDE,
            .middle = middle,
            .top = middle - SHEET_ROW_STEP / 2,
            .height = SHEET_ROW_STEP,
            .gray = gray,
            .action = action,
        });
    }
}

// L'action telle qu'elle a été faite, qu'on l'annule ou qu'on la rétablisse.
static void describe_change(const view_t *view, const change_t *change, char text[LINE_SIZE])
{
    const char *name = view->program.slots[change->slot].name;
    text[0] = 0;
    if (change->kind == CHANGE_ACTIVE) {
        snprintf(text, LINE_SIZE, "%s : %s %s", day_name(view, change->day), name, change->active ? "choisi" : "retiré");
    } else if (change->kind == CHANGE_SPAN) {
        span_t span = change->after;
        snprintf(text, LINE_SIZE, "%s : %d:%02d à %d:%02d", name, span.start / 60, span.start % 60, span.end / 60,
                 span.end % 60);
    }
}

static void describe_unreachable(const view_t *view, char text[LINE_SIZE])
{
    local_time_t since = local_from_utc(view->since);
    int days = view->program.today - since.date, minute = since.second / 60;
    if (days <= 0) {
        snprintf(text, LINE_SIZE, "Prise inaccessible depuis %d:%02d", minute / 60, minute % 60);
    } else if (days == 1) {
        snprintf(text, LINE_SIZE, "Prise inaccessible depuis hier");
    } else {
        snprintf(text, LINE_SIZE, "Inaccessible depuis %d jours", days);
    }
}

static void draw_plug_row(const view_t *view, page_t *page, targets_t *targets)
{
    static const char *const TEXTS[] = {
        [PLUG_LINE_SYNCING] = "Synchronisation…",
        [PLUG_LINE_NO_TIME] = "Heure inconnue",
        [PLUG_LINE_NO_PLUG] = "Aucune prise en service",
        [PLUG_LINE_TURNS_ON] = "La prise va s’allumer",
        [PLUG_LINE_TURNS_OFF] = "La prise va s’éteindre",
        [PLUG_LINE_ON] = "Prise allumée",
        [PLUG_LINE_ON_BY_HAND] = "Prise allumée manuellement",
        [PLUG_LINE_OFF_BY_HAND] = "Prise éteinte manuellement",
        [PLUG_LINE_OFF] = "Prise éteinte",
    };
    static const char *const BUTTONS[BUTTON_COUNT] = {
        [BUTTON_TURN_ON] = "Allumer 1 h",
        [BUTTON_TURN_OFF] = "Éteindre",
        [BUTTON_TURN_BACK_ON] = "Rallumer",
        [BUTTON_RETRY] = "Réessayer",
    };
    char unreachable[LINE_SIZE];
    const char *text = TEXTS[view->plug_line];
    if (view->plug_line == PLUG_LINE_UNREACHABLE) {
        describe_unreachable(view, unreachable);
        text = unreachable;
    }
    draw_row(page, targets, ROW_PLUG, text, BUTTONS[view->plug_button],
             (action_t){.type = ACTION_BUTTON, .button = view->plug_button}, false);
}

void draw_sheet(const view_t *view, page_t *page, targets_t *targets)
{
    char text[LINE_SIZE];
    paint_rect(page, (rect_t){0, SHEET_Y, SCREEN_WIDTH, BAND_LINE}, PAINT_BLACK);
    describe_change(view, &view->undo, text);
    draw_row(page, targets, ROW_UNDO, text, "Annuler",
             (action_t){.type = ACTION_BUTTON, .button = BUTTON_UNDO, .change = view->undo.number}, !view->can_undo);
    describe_change(view, &view->redo, text);
    draw_row(page, targets, ROW_REDO, text, "Rétablir",
             (action_t){.type = ACTION_BUTTON, .button = BUTTON_REDO, .change = view->redo.number}, !view->can_redo);
    draw_plug_row(view, page, targets);
    draw_row(page, targets, ROW_LOCK, "Verrouiller l’écran", "Verrouiller",
             (action_t){.type = ACTION_BUTTON, .button = BUTTON_LOCK}, false);
}
