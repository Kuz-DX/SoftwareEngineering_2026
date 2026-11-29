#ifndef RVC_H
#define RVC_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool front;
    bool left;
    bool right;
    bool dust;
} SensorValues;

typedef enum { FORWARD, BACKWARD, TURN_LEFT, TURN_RIGHT, STOP } Direction;
typedef enum { CLEAN_OFF, CLEAN_ON, CLEAN_UP } CleanMode;

void CaptureSensorValues(void);
void UpdateFrontSensor(bool value);
void UpdateLeftSensor(bool value);
void UpdateRightSensor(bool value);
void UpdateDustSensor(bool value);
SensorValues ReadLatestSensorValues(void);
void Controller(void);
void IssueActuatorCommands(Direction direction, CleanMode mode);
void CommandDirection(Direction direction);
void CommandCleanerMode(CleanMode mode);
void GenerateTick(void);

#ifdef __cplusplus
}
#endif
#endif
