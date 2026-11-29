#include "host.h"
#include <stdio.h>

static SensorSamples pending;
static Direction direction = FORWARD;
static CleanMode mode = CLEAN_ON;

FrameStatus ReadSensorFrame(void)
{
    int ch = getchar();
    if (ch == EOF) {
        return ferror(stdin) ? INPUT_ERROR : INPUT_END;
    }

    Sample fields[4];
    for (unsigned i = 0; i < 4; ++i) {
        switch (ch) {
        case '-':
            fields[i] = NO_SAMPLE;
            break;
        case '0':
            fields[i] = SAMPLE_CLEAR;
            break;
        case '1':
            fields[i] = SAMPLE_DETECTED;
            break;
        default:
            return INPUT_ERROR;
        }
        ch = getchar();
    }
    if (ch == '\r') {
        ch = getchar();
        if (ch != '\n') {
            return INPUT_ERROR;
        }
    }
    if (ch != '\n' && ch != EOF) {
        return INPUT_ERROR;
    }
    if (ferror(stdin)) {
        return INPUT_ERROR;
    }
    pending = (SensorSamples){fields[0], fields[1], fields[2], fields[3]};
    return FRAME_READY;
}

bool SamplesAvailable(void)
{
    return pending.front != NO_SAMPLE || pending.left != NO_SAMPLE
        || pending.right != NO_SAMPLE || pending.dust != NO_SAMPLE;
}

SensorSamples ArrivedSensorSamples(void)
{
    return pending;
}

void MotorOutput(Direction value)
{
    direction = value;
}

void CleanerOutput(CleanMode value)
{
    mode = value;
}

bool WriteCommandTrace(void)
{
    static const char *const directions[] = {
        [FORWARD] = "forward", [BACKWARD] = "backward", [TURN_LEFT] = "turn_left",
        [TURN_RIGHT] = "turn_right", [STOP] = "stop"
    };
    static const char *const modes[] = {
        [CLEAN_OFF] = "clean_off", [CLEAN_ON] = "clean_on", [CLEAN_UP] = "clean_up"
    };
    return printf("%llu %s %s\n", TickNumber(), directions[direction], modes[mode]) >= 0
        && fflush(stdout) == 0;
}
