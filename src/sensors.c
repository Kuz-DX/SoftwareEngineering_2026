#include "rvc_ports.h"

static SensorValues latest;

void CaptureSensorValues(void)
{
    SensorSamples samples = ArrivedSensorSamples();
    if (samples.front != NO_SAMPLE) {
        UpdateFrontSensor(samples.front == SAMPLE_DETECTED);
    }
    if (samples.left != NO_SAMPLE) {
        UpdateLeftSensor(samples.left == SAMPLE_DETECTED);
    }
    if (samples.right != NO_SAMPLE) {
        UpdateRightSensor(samples.right == SAMPLE_DETECTED);
    }
    if (samples.dust != NO_SAMPLE) {
        UpdateDustSensor(samples.dust == SAMPLE_DETECTED);
    }
}

void UpdateFrontSensor(bool value)
{
    latest.front = value;
}

void UpdateLeftSensor(bool value)
{
    latest.left = value;
}

void UpdateRightSensor(bool value)
{
    latest.right = value;
}

void UpdateDustSensor(bool value)
{
    latest.dust = value;
}

SensorValues ReadLatestSensorValues(void)
{
    return latest;
}
