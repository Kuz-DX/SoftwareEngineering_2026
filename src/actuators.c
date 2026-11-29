#include "rvc_ports.h"

void IssueActuatorCommands(Direction direction, CleanMode mode)
{
    CommandDirection(direction);
    CommandCleanerMode(mode);
}

void CommandDirection(Direction direction)
{
    MotorOutput(direction);
}

void CommandCleanerMode(CleanMode mode)
{
    CleanerOutput(mode);
}
