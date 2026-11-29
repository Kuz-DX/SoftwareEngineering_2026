#include "host.h"

static unsigned long long tick_number;

void GenerateTick(void)
{
    ++tick_number;
}

unsigned long long TickNumber(void)
{
    return tick_number;
}
