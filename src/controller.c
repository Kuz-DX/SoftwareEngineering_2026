#include "rvc.h"

typedef enum {
    MOVING_FORWARD, BOOST_FORWARD, BOOST_STOPPED, TURNING_LEFT,
    TURNING_RIGHT, REVERSING, BOOST_REVERSE_PAUSE
} State;

enum { TURN_TICKS = 3, BOOST_TICKS = 3 };

static State state = MOVING_FORWARD;
static unsigned turn_count;
static unsigned cleanup_count;
static bool dust_during_turn;

static State avoid_obstacle(SensorValues s)
{
    if (s.left && s.right) {
        return REVERSING;
    }
    turn_count = 1;
    dust_during_turn = s.dust;
    return s.left ? TURNING_RIGHT : TURNING_LEFT;
}

static State start_boost(State next)
{
    cleanup_count = 1;
    return next;
}

static State forward_step(SensorValues s)
{
    if (s.front) {
        return avoid_obstacle(s);
    }
    if (s.dust) {
        return start_boost(BOOST_FORWARD);
    }
    return MOVING_FORWARD;
}

static State turn_step(SensorValues s)
{
    dust_during_turn = dust_during_turn || s.dust;
    if (turn_count < TURN_TICKS) {
        ++turn_count;
        return state;
    }
    if (dust_during_turn) {
        dust_during_turn = false;
        return start_boost(BOOST_FORWARD);
    }
    return MOVING_FORWARD;
}

static State boost_step(SensorValues s)
{
    if (!s.dust) {
        return forward_step(s);
    }
    /* A stop preserves the current activation. Only expiration renews it. */
    cleanup_count = cleanup_count == BOOST_TICKS ? 1 : cleanup_count + 1;
    if (s.front) {
        return BOOST_STOPPED;
    }
    return state;
}

static State reverse_step(SensorValues s)
{
    if (!s.left || !s.right) {
        return avoid_obstacle(s);
    }
    if (s.dust) {
        return start_boost(BOOST_REVERSE_PAUSE);
    }
    return REVERSING;
}

static State reverse_pause_step(SensorValues s)
{
    if (cleanup_count < BOOST_TICKS && s.dust) {
        ++cleanup_count;
        return BOOST_REVERSE_PAUSE;
    }
    return REVERSING;
}

static State next_state(SensorValues s)
{
    switch (state) {
    case TURNING_LEFT:
    case TURNING_RIGHT:
        return turn_step(s);
    case BOOST_FORWARD:
    case BOOST_STOPPED:
        return boost_step(s);
    case REVERSING:
        return reverse_step(s);
    case BOOST_REVERSE_PAUSE:
        return reverse_pause_step(s);
    case MOVING_FORWARD:
        return forward_step(s);
    }
    /* All states originate in this translation unit. */
    return MOVING_FORWARD;
}

void Controller(void)
{
    static const struct {
        Direction direction;
        CleanMode clean;
    } command[] = {
        [MOVING_FORWARD]      = {FORWARD, CLEAN_ON},
        [BOOST_FORWARD]       = {FORWARD, CLEAN_UP},
        [BOOST_STOPPED]       = {STOP, CLEAN_UP},
        [TURNING_LEFT]        = {TURN_LEFT, CLEAN_OFF},
        [TURNING_RIGHT]       = {TURN_RIGHT, CLEAN_OFF},
        [REVERSING]           = {BACKWARD, CLEAN_OFF},
        [BOOST_REVERSE_PAUSE] = {STOP, CLEAN_UP}
    };
    SensorValues latest = ReadLatestSensorValues();
    state = next_state(latest);
    IssueActuatorCommands(command[state].direction, command[state].clean);
}
