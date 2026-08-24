/**
 ******************************************************************************
 * @file           : app_event_queue.h
 * @brief          : Application event queue
 ******************************************************************************
 * @details
 * Fixed-capacity ring buffer used to move work out of ISR context: interrupt
 * handlers push lightweight `App_Event_t` records, and the main loop pops
 * and dispatches them. Kept free of any hardware or motor-domain knowledge
 * so it can be reused for any producer/consumer event flow.
 ******************************************************************************
 */

#ifndef APP_EVENT_QUEUE_H
#define APP_EVENT_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Application event identifiers carried on the event queue. */
typedef enum {
    APP_EVENT_NONE = 0,
    APP_EVENT_ENCODER_SAMPLE,
    APP_EVENT_CURRENT_SAMPLE,
    APP_EVENT_UI_TICK,
    APP_EVENT_MOTOR_OVERCURRENT,
    APP_EVENT_MOTOR_RESTARTING,
    APP_EVENT_MOTOR_MAX_RESTARTS
} App_Event_Type_t;

/** @brief Single queued event. */
typedef struct {
    App_Event_Type_t type;
} App_Event_t;

/** @brief Maximum number of events the queue can hold at once. */
#define APP_EVENT_QUEUE_CAPACITY 8U

/** @brief Ring buffer of pending application events. */
typedef struct {
    App_Event_t events[APP_EVENT_QUEUE_CAPACITY];
    uint8_t head;
    uint8_t tail;
    uint8_t count;
    uint32_t overflow_count;
} App_Event_Queue_t;

/**
 * @brief Reset a queue to empty.
 * @param queue Pointer to the queue to initialize.
 */
void app_event_queue_init(App_Event_Queue_t *queue);

/**
 * @brief Push an event onto the queue.
 * @param queue Pointer to the target queue.
 * @param event Event to enqueue (copied by value).
 * @return true if enqueued, false if the queue was full or NULL (also
 *         counted in the overflow counter on the full case).
 */
bool app_event_queue_push(App_Event_Queue_t *queue, App_Event_t event);

/**
 * @brief Pop the oldest event from the queue.
 * @param queue Pointer to the source queue.
 * @param event Out parameter receiving the dequeued event.
 * @return true if an event was dequeued, false if the queue was empty or
 *         either pointer was NULL.
 */
bool app_event_queue_pop(App_Event_Queue_t *queue, App_Event_t *event);

/**
 * @brief Get the number of events dropped due to a full queue.
 * @param queue Pointer to the queue to inspect.
 * @return Overflow count, or 0 if @p queue is NULL.
 */
uint32_t app_event_queue_overflow_count(const App_Event_Queue_t *queue);

#endif /* APP_EVENT_QUEUE_H */
