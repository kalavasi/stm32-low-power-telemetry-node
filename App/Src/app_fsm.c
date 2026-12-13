#include "app_fsm.h"
#include "power_mgr.h"
#include "telemetry_proto.h"

void AppFSM_Init(AppContext_t *ctx) {
    ctx->current_state  = STATE_INIT;
    ctx->pending_event  = EVENT_BOOT_COMPLETE;
    ctx->wakeup_count   = 0;
    ctx->temperature_c  = 0.0f;
    ctx->vdda_mv        = 0;
    ctx->active_time_us = 0;
}

/* Καλείται από Interrupts (RTC / Button) για να δηλώσει ένα νέο συμβάν */
void AppFSM_PostEvent(AppContext_t *ctx, AppEvent_t event) {
    ctx->pending_event = event;
}

void AppFSM_Run(AppContext_t *ctx) {
    /* Διαβάζουμε και καθαρίζουμε ατομικά το event */
    AppEvent_t ev = ctx->pending_event;
    ctx->pending_event = EVENT_NONE;

    switch (ctx->current_state) {

        case STATE_INIT:
            if (ev == EVENT_BOOT_COMPLETE) {
                PowerMgr_Init();
                ctx->current_state = STATE_SENSE;
            }
            break;

        case STATE_SENSE:
            /* Ξεκινάμε χρονόμετρο ενεργού χρόνου & διαβάζουμε ADC (Temp + Vrefint) */
            PowerMgr_StartActiveTimer();
            if (PowerMgr_ReadSensors(&ctx->temperature_c, &ctx->vdda_mv)) {
                ctx->wakeup_count++;
                ctx->current_state = STATE_PROCESS_AND_TRANSMIT;
            } else {
                ctx->current_state = STATE_ERROR;
            }
            break;

        case STATE_PROCESS_AND_TRANSMIT:
            ctx->active_time_us = PowerMgr_GetActiveTimeUs();
            /* Πακετάρουμε σε binary frame με CRC16 και στέλνουμε μέσω UART */
            Telemetry_SendPacket(ctx->wakeup_count,
                                 ctx->temperature_c,
                                 ctx->vdda_mv,
                                 ctx->active_time_us);
            ctx->current_state = STATE_PREPARE_SLEEP;
            break;

        case STATE_PREPARE_SLEEP:
            /* Κλείνουμε περιφερειακά για μηδενική διαρροή ρεύματος */
            PowerMgr_PrepareForStop();
            ctx->current_state = STATE_SLEEP;
            break;

        case STATE_SLEEP:
            /* Ο επεξεργαστής σταματάει ΕΔΩ (STOP Mode) μέχρι να έρθει Interrupt */
            PowerMgr_EnterStopMode();

            /* --- ΜΟΛΙΣ ΞΥΠΝΗΣΕΙ, ΣΥΝΕΧΙΖΕΙ ΑΠΟ ΑΥΤΗ ΤΗ ΓΡΑΜΜΗ --- */
            PowerMgr_RestoreSystemClock();
            ctx->current_state = STATE_SENSE;
            break;

        case STATE_ERROR:
            /* Blink LED γρήγορα, reset peripherals και προσπάθεια ανάκαμψης */
            PowerMgr_HandleError();
            ctx->current_state = STATE_PREPARE_SLEEP;
            break;

        default:
            ctx->current_state = STATE_ERROR;
            break;
    }
}