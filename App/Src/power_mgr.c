#include "power_mgr.h"
#include "main.h"

/* Εξωτερικά handles και συναρτήσεις που παρήγαγε το CubeMX στο main.c */
extern ADC_HandleTypeDef hadc1;
extern RTC_HandleTypeDef hrtc;
extern void SystemClock_Config(void);

/* Σταθερές διευθύνσεις System Memory (ROM) για STM32F411xE (από το Datasheet) */
//#define VREFINT_CAL_ADDR   ((const uint16_t *)0x1FFF7A2AUL)
#define TS_CAL1_ADDR       ((const uint16_t *)0x1FFF7A2CUL) /* 30°C @ 3.3V */
#define TS_CAL2_ADDR       ((const uint16_t *)0x1FFF7A2EUL) /* 110°C @ 3.3V */

#define VREFINT_CAL_MV     3300UL
#define TS_CAL1_TEMP       30.0f
#define TS_CAL2_TEMP       110.0f

/* Χρόνος ύπνου RTC: 10 δευτερόλεπτα (με ρολόι LSI ~32 kHz / 16 = 2000 Hz -> 20000 ticks) */
#define RTC_WAKEUP_TICKS   20000U

static uint32_t active_start_cycles = 0;

void PowerMgr_Init(void) {
    /* Ενεργοποίηση του ARM Cortex-M4 DWT Cycle Counter για ακριβή μέτρηση χρόνου */
    /* Ενεργοποιεί το debug interface (ST-Link) ακόμα και μέσα στο STOP Mode */
    HAL_DBGMCU_EnableDBGStopMode();

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void PowerMgr_StartActiveTimer(void) {
    DWT->CYCCNT = 0;
    active_start_cycles = DWT->CYCCNT;
}

uint32_t PowerMgr_GetActiveTimeUs(void) {
    uint32_t elapsed_cycles = DWT->CYCCNT - active_start_cycles;
    /* SystemCoreClock = 100,000,000 Hz -> διαιρούμε με 100 για μs */
    return elapsed_cycles / (SystemCoreClock / 1000000UL);
}

bool PowerMgr_ReadSensors(float *temp_c, uint16_t *vdda_mv) {
    uint16_t raw_temp = 0;
    uint16_t raw_vref = 0;

    /* Ξεκινάμε τον ADC1 (Scan Mode: Rank 1 = Temp, Rank 2 = Vrefint) */
    if (HAL_ADC_Start(&hadc1) != HAL_OK) {
        return false;
    }

    /* 1η μετατροπή (Rank 1: Temperature Sensor) */
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return false;
    }
    raw_temp = (uint16_t)HAL_ADC_GetValue(&hadc1);

    /* 2η μετατροπή (Rank 2: Vrefint) */
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return false;
    }
    raw_vref = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);

    if (raw_vref == 0) {
        return false;
    }

    /* Διαβάζουμε τις εργοστασιακές τιμές βαθμονόμησης από τη ROM */
    uint16_t vrefint_cal = *VREFINT_CAL_ADDR;
    uint16_t ts_cal1     = *TS_CAL1_ADDR;
    uint16_t ts_cal2     = *TS_CAL2_ADDR;

    /* 1. Υπολογισμός πραγματικής τάσης τροφοδοσίας Vdda σε mV */
    uint32_t calc_vdda = (VREFINT_CAL_MV * (uint32_t)vrefint_cal) / (uint32_t)raw_vref;
    *vdda_mv = (uint16_t)calc_vdda;

    /* 2. Αναγωγή της μέτρησης θερμοκρασίας στα 3.3V (όπου έγινε το calibration) */
    float temp_normalized = (float)raw_temp * ((float)calc_vdda / (float)VREFINT_CAL_MV);

    /* 3. Γραμμική παρεμβολή (Linear Interpolation) βάσει Reference Manual RM0383 */
    float slope = (TS_CAL2_TEMP - TS_CAL1_TEMP) / (float)(ts_cal2 - ts_cal1);
    *temp_c = slope * (temp_normalized - (float)ts_cal1) + TS_CAL1_TEMP;

    return true;
}

void PowerMgr_PrepareForStop(void) {
    /* Σβήνουμε το πράσινο LED (LD2) πριν κοιμηθεί για εξοικονόμηση ενέργειας */
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

    /* Απενεργοποιούμε τυχόν παλιό Wakeup timer και ορίζουμε νέο για 10 δευτερόλεπτα */
    HAL_RTCEx_DeactivateWakeUpTimer(&hrtc);
    HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, RTC_WAKEUP_TICKS, RTC_WAKEUPCLOCK_RTCCLK_DIV16);
}

void PowerMgr_EnterStopMode(void) {
    /* Αναστέλλουμε το SysTick interrupt ώστε να μην ξυπνήσει τον επεξεργαστή σε 1ms */
    HAL_SuspendTick();

    /* Είσοδος σε STOP Mode με Low-Power Voltage Regulator (έξοδος με Interrupt) */
    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

    /* --- Η CPU παγώνει εδώ μέχρι να έρθει EXTI interrupt (RTC ή Κουμπί) --- */

    /* Επανενεργοποίηση του SysTick αμέσως μόλις ξυπνήσει */
    HAL_ResumeTick();
}

void PowerMgr_RestoreSystemClock(void) {
    /* Μετά το STOP mode ο F411 τρέχει στα 16 MHz (HSI). Επαναφέρουμε το PLL στα 100 MHz */
    SystemClock_Config();

    /* Ανάβουμε στιγμιαία το LED ως οπτική ένδειξη ότι ξύπνησε */
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
}

void PowerMgr_HandleError(void) {
    for (int i = 0; i < 6; i++) {
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
        HAL_Delay(100);
    }
}