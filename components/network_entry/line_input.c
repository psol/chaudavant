// SPDX-License-Identifier: MPL-2.0
#include "line_input.h"

#include <string.h>

#define CTRL_C 0x03
#define BACKSPACE 0x08
#define ESCAPE 0x1B
#define DELETE 0x7F

void line_input_start(line_input_t *input, char *text, size_t size, bool hidden)
{
    *input = (line_input_t){.text = text, .size = size, .hidden = hidden};
    text[0] = '\0';
}

// Une flèche envoie plusieurs caractères. Dans un mot de passe caché, personne ne verrait l'erreur.
static bool is_in_escape(line_input_t *input, unsigned char character)
{
    if (character == ESCAPE) {
        input->escape = ESCAPE_START;
        return true;
    }
    if (input->escape == ESCAPE_START) {
        input->escape = character == '[' || character == 'O' ? ESCAPE_SEQUENCE : ESCAPE_NONE;
        return true;
    }
    if (input->escape == ESCAPE_SEQUENCE) {
        if (character >= '@' && character <= '~') {
            input->escape = ESCAPE_NONE;
        }
        return true;
    }
    return false;
}

static bool is_continuation(char character)
{
    return ((unsigned char)character & 0xC0) == 0x80; // Suite d'une lettre accentuée, en UTF-8.
}

static void remove_last(line_input_t *input)
{
    while (input->length > 0 && is_continuation(input->text[--input->length])) {
    }
    input->text[input->length] = '\0';
}

line_state_t line_input_add(line_input_t *input, char character, char echo[4])
{
    echo[0] = '\0';
    if (character == '\n' || character == '\r') {
        return input->too_long ? LINE_TOO_LONG : LINE_DONE;
    }
    if (character == CTRL_C) {
        return LINE_CANCELLED;
    }
    if (is_in_escape(input, character)) {
        return LINE_READING;
    }
    if (character == BACKSPACE || character == DELETE) {
        if (input->length > 0) {
            remove_last(input);
            strcpy(echo, input->hidden ? "" : "\b \b");
        }
        return LINE_READING;
    }
    if ((unsigned char)character < ' ') {
        return LINE_READING;
    }
    if (input->length + 1 >= input->size) {
        input->too_long = true; // On refusera la ligne, plutôt que la couper sans le dire.
        return LINE_READING;
    }
    input->text[input->length++] = character;
    input->text[input->length] = '\0';
    if (!input->hidden) {
        echo[0] = character;
        echo[1] = '\0';
    }
    return LINE_READING;
}
