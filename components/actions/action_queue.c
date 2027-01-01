// SPDX-License-Identifier: MPL-2.0
#include "action_queue.h"

void action_queue_init(action_queue_t *queue)
{
    *queue = (action_queue_t){0};
}

bool action_queue_push(action_queue_t *queue, action_t action)
{
    if (queue->count == ACTION_QUEUE_SIZE) {
        return false;
    }
    queue->actions[(queue->first + queue->count++) % ACTION_QUEUE_SIZE] = action;
    return true;
}

size_t action_queue_pop(action_queue_t *queue, action_t *actions, size_t max)
{
    size_t count = 0;
    while (count < max && queue->count > 0) {
        actions[count++] = queue->actions[queue->first];
        queue->first = (queue->first + 1) % ACTION_QUEUE_SIZE;
        queue->count--;
    }
    return count;
}

bool action_queue_is_ready(const action_queue_t *queue)
{
    return queue->count > 0;
}
