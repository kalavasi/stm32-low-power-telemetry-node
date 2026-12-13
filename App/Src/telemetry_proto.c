#include "telemetry_proto.h"
#include "main.h"

extern UART_HandleTypeDef huart2;

/* Δομή πακέτου 16 bytes (packed ώστε ο compiler να μην βάλει κενά padding bytes) */
typedef struct __attribute__((packed)) {
    uint16_t sof;            /* Start of Frame: 0xAA55 */
    uint32_t wakeup_id;      /* Μετρητής ξυπνημάτων */
    int16_t  temp_c_x100;    /* Θερμοκρασία * 100 (π.χ. 25.43°C -> 2543) */
    uint16_t vdda_mv;        /* Τάση τροφοδοσίας σε mV (π.χ. 3305) */
    uint32_t active_time_us; /* Πόσα μικροδευτερόλεπτα έμεινε ξύπνιος */
    uint16_t crc16;          /* Checksum επαλήθευσης */
} TelemetryFrame_t;

/* Υπολογισμός CRC-16 (Modbus/IBM) */
static uint16_t CalcCRC16(const uint8_t *data, uint16_t len) {
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

void Telemetry_SendPacket(uint32_t wakeup_id,
                          float    temp_c,
                          uint16_t vdda_mv,
                          uint32_t active_time_us) {
    TelemetryFrame_t frame;
    frame.sof            = 0xAA55;
    frame.wakeup_id      = wakeup_id;
    frame.temp_c_x100    = (int16_t)(temp_c * 100.0f);
    frame.vdda_mv        = vdda_mv;
    frame.active_time_us = active_time_us;

    /* Υπολογίζουμε CRC για όλα τα bytes εκτός από τα 2 τελευταία (του ίδιου του CRC) */
    frame.crc16 = CalcCRC16((const uint8_t *)&frame, sizeof(TelemetryFrame_t) - 2);

    /* Αποστολή μέσω UART2 (ST-Link Virtual COM Port) */
    HAL_UART_Transmit(&huart2, (uint8_t *)&frame, sizeof(TelemetryFrame_t), 20);
}