#ifndef APP_FSM_H
#define APP_FSM_H

#include <stdint.h>
#include <stdbool.h>

/* 1. Όλες οι πιθανές καταστάσεις του κόμβου */
typedef enum {
    STATE_INIT = 0,
    STATE_SENSE,
    STATE_PROCESS_AND_TRANSMIT,
    STATE_PREPARE_SLEEP,
    STATE_SLEEP,
    STATE_ERROR
} AppState_t;

/* 2. Τα γεγονότα που προκαλούν αλλαγή κατάστασης */
typedef enum {
    EVENT_NONE = 0,
    EVENT_BOOT_COMPLETE,
    EVENT_ADC_DONE,
    EVENT_TX_DONE,
    EVENT_WAKEUP_RTC,
    EVENT_WAKEUP_BUTTON,
    EVENT_FAULT
} AppEvent_t;

/* 3. Η "μνήμη" της State Machine (Context) */
typedef struct {
    AppState_t current_state;
    AppEvent_t pending_event;
    uint32_t   wakeup_count;
    float      temperature_c;
    uint16_t   vdda_mv;
    uint32_t   active_time_us;
} AppContext_t;

/* Δημόσιες συναρτήσεις του module */
void AppFSM_Init(AppContext_t *ctx);
void AppFSM_PostEvent(AppContext_t *ctx, AppEvent_t event);
void AppFSM_Run(AppContext_t *ctx);

#endif /* APP_FSM_H */