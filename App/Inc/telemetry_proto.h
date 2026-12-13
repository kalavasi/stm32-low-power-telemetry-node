#ifndef TELEMETRY_PROTO_H
#define TELEMETRY_PROTO_H

#include <stdint.h>

void Telemetry_SendPacket(uint32_t wakeup_id,
                          float    temp_c,
                          uint16_t vdda_mv,
                          uint32_t active_time_us);

#endif /* TELEMETRY_PROTO_H */