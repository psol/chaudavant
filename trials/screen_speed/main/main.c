// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #7. Il propose un essai au doigt et des mesures automatiques,
// écrites sur le port série. Le déroulé est dans README.md.
#include <stdio.h>

#include "epd.h"
#include "touch.h"
#include "trial.h"

void app_main(void)
{
    printf("screen_speed\n");
    bool screen_ok = epd_init();
    if (!screen_ok) {
        printf("EPD FAILED: no answer from the screen controller\n");
        return;
    }
    if (!touch_init()) {
        printf("TOUCH FAILED: no answer from the touch controller\n");
        return;
    }
    // Un blocage du contrôleur d'écran est un résultat possible : on le relance et on continue.
    while (screen_ok) {
        trial_run();
        screen_ok = epd_init();
    }
    printf("EPD FAILED: no answer after a restart\n");
}
