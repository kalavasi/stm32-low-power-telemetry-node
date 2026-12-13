#ifndef POWER_MGR_H
#define POWER_MGR_H

#include <stdint.h>
#include <stdbool.h>

void     PowerMgr_Init(void);
void     PowerMgr_StartActiveTimer(void);
uint32_t PowerMgr_GetActiveTimeUs(void);
bool     PowerMgr_ReadSensors(float *temp_c, uint16_t *vdda_mv);
void     PowerMgr_PrepareForStop(void);
void     PowerMgr_EnterStopMode(void);
void     PowerMgr_RestoreSystemClock(void);
void     PowerMgr_HandleError(void);

#endif /* POWER_MGR_H */