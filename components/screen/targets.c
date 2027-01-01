// SPDX-License-Identifier: MPL-2.0
#include "targets.h"

#include <math.h>

#include "layout.h"

static void add(targets_t *targets, target_t target)
{
    if (targets->count < TARGET_MAX) {
        targets->targets[targets->count++] = target;
    }
}

void targets_add_rect(targets_t *targets, rect_t rect, action_t action)
{
    add(targets, (target_t){.rect = rect, .action = action});
}

void targets_add_sector(targets_t *targets, point_t center, sector_t sector, action_t action)
{
    add(targets, (target_t){.is_sector = true, .center = center, .sector = sector, .action = action});
}

static float distance_to_rect(rect_t rect, int x, int y)
{
    int dx = x < rect.x ? rect.x - x : x - (rect.x + rect.w - 1);
    int dy = y < rect.y ? rect.y - y : y - (rect.y + rect.h - 1);
    return fmaxf(0, dx > dy ? dx : dy);
}

static float distance_to_sector(point_t center, sector_t sector, int x, int y)
{
    float dx = x - center.x, dy = y - center.y, radius = hypotf(dx, dy);
    // L'angle depuis le milieu du secteur, entre un demi-tour à gauche et un demi-tour à droite.
    float middle = (sector.from + sector.to) / 2;
    float angle = remainderf(atan2f(dx, -dy) - middle, 2 * (float)M_PI);
    float across = fmaxf(sector.inner - radius, radius - sector.outer);
    float along = (fabsf(angle) - (sector.to - sector.from) / 2) * radius;
    return fmaxf(0, fmaxf(across, along));
}

action_t screen_action_at(const targets_t *targets, int x, int y)
{
    action_t action = {.type = ACTION_ELSEWHERE};
    float best = TOUCH_MARGIN;
    // À distance égale, la dernière gagne : elle est dessinée par-dessus.
    for (int i = 0; i < targets->count; i++) {
        const target_t *target = &targets->targets[i];
        float distance = target->is_sector ? distance_to_sector(target->center, target->sector, x, y)
                                           : distance_to_rect(target->rect, x, y);
        if (distance < TOUCH_MARGIN && distance <= best) {
            best = distance;
            action = target->action;
        }
    }
    return action;
}
