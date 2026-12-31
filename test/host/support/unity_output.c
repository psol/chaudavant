// SPDX-License-Identifier: MPL-2.0
//
// Unity écrit « \xC3\xA9 » à la place d'un « é ». On remet les lettres accentuées, pour lire nos messages.
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

void unity_output_char(int c)
{
    static char held[5];  // Début d'un code, retenu jusqu'à ce qu'on sache s'il est complet.
    static int count;
    static const char HEX[] = "0123456789ABCDEF";
    held[count++] = c;
    bool matches = count == 1   ? c == '\\'
                   : count == 2 ? c == 'x'
                                : c && strchr(count == 3 ? HEX + 8 : HEX, c);
    if (!matches) {
        // Pas un code. Le dernier caractère en commence peut-être un autre.
        bool again = c == '\\' && count > 1;
        fwrite(held, 1, count - again, stdout);
        count = again;
        held[0] = '\\';
    } else if (count == 4) {
        putchar((strchr(HEX, held[2]) - HEX) * 16 + (strchr(HEX, held[3]) - HEX));
        count = 0;
    }
}
