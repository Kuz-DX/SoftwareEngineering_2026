#ifndef RVC_HOST_H
#define RVC_HOST_H

#include "rvc_ports.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { FRAME_READY, INPUT_END, INPUT_ERROR } FrameStatus;
FrameStatus ReadSensorFrame(void);
bool SamplesAvailable(void);
bool WriteCommandTrace(void);
unsigned long long TickNumber(void);

#ifdef __cplusplus
}
#endif

#endif
