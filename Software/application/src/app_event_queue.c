/**
 ******************************************************************************
 * @file           : app_event_queue.c
 * @brief          : Application event queue implementation
 ******************************************************************************
 * @details
 * Classic head/tail/count ring buffer. `head` is the next free slot to write
 * (push), `tail` is the next slot to read (pop); both wrap modulo
 * APP_EVENT_QUEUE_CAPACITY. `overflow_count` accumulates every push rejected
 * because the queue was full, giving callers a cheap way to detect a
 * producer that is outrunning the consumer.
 ******************************************************************************
 */

#include "app_event_queue.h"

#include <stddef.h>

/**
 * @brief Reset a queue to empty.
 * @param queue Pointer to the queue to initialize.
 */
void app_event_queue_init(App_Event_Queue_t *queue)
{
    if (queue == NULL) {
        return;
    }

    queue->head = 0U;
    queue->tail = 0U;
    queue->count = 0U;
    queue->overflow_count = 0U;
}

/**
 * @brief Push an event onto the queue.
 * @param queue Pointer to the target queue.
 * @param event Event to enqueue (copied by value).
 * @return true if enqueued, false if the queue was full or NULL.
 */
bool app_event_queue_push(App_Event_Queue_t *queue, App_Event_t event)
{
    if (queue == NULL) {
        return false;
    }

    if (queue->count >= APP_EVENT_QUEUE_CAPACITY) {
        queue->overflow_count++;
        return false;
    }

    queue->events[queue->head] = event;
    queue->head = (uint8_t)((queue->head + 1U) % APP_EVENT_QUEUE_CAPACITY);
    queue->count++;
    return true;
}

/**
 * @brief Pop the oldest event from the queue.
 * @param queue Pointer to the source queue.
 * @param event Out parameter receiving the dequeued event.
 * @return true if an event was dequeued, false if the queue was empty or
 *         either pointer was NULL.
 */
bool app_event_queue_pop(App_Event_Queue_t *queue, App_Event_t *event)
{
    if (queue == NULL || event == NULL || queue->count == 0U) {
        return false;
    }

    *event = queue->events[queue->tail];
    queue->tail = (uint8_t)((queue->tail + 1U) % APP_EVENT_QUEUE_CAPACITY);
    queue->count--;
    return true;
}

/**
 * @brief Get the number of events dropped due to a full queue.
 * @param queue Pointer to the queue to inspect.
 * @return Overflow count, or 0 if @p queue is NULL.
 */
uint32_t app_event_queue_overflow_count(const App_Event_Queue_t *queue)
{
    return queue == NULL ? 0U : queue->overflow_count;
}
