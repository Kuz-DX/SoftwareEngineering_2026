#ifndef RVC_PORTS_H
#define RVC_PORTS_H

#include "rvc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A missing sample leaves the corresponding last value intact. */
typedef enum { NO_SAMPLE, SAMPLE_CLEAR, SAMPLE_DETECTED } Sample;
typedef struct {
    Sample front;
    Sample left;
    Sample right;
    Sample dust;
} SensorSamples;

/* The host and the unit fixture each supply these three boundary operations. */
SensorSamples ArrivedSensorSamples(void);
void MotorOutput(Direction direction);
void CleanerOutput(CleanMode mode);

#ifdef __cplusplus
}
#endif
#endif
