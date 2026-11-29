#include "host.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    /* Tick zero exposes the power-on output, before any sensor decision. */
    if (!WriteCommandTrace()) {
        return EXIT_FAILURE;
    }
    FrameStatus status;
    while ((status = ReadSensorFrame()) == FRAME_READY) {
        GenerateTick();
        if (SamplesAvailable()) {
            CaptureSensorValues();
        }
        Controller();
        if (!WriteCommandTrace()) {
            return EXIT_FAILURE;
        }
    }
    if (status == INPUT_ERROR) {
        fputs("Expected four sensor samples (0, 1 or -) per line.\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
