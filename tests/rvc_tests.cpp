#include "rvc_ports.h"
#include <gtest/gtest.h>
#include <vector>

namespace {
SensorSamples arrivals{};
std::vector<Direction> movement;
std::vector<CleanMode> cleaning;
std::string delivery_order;
}

extern "C" SensorSamples ArrivedSensorSamples(void) { return arrivals; }
extern "C" void MotorOutput(Direction d) {
    delivery_order += 'M';
    movement.push_back(d);
}
extern "C" void CleanerOutput(CleanMode m) {
    delivery_order += 'C';
    cleaning.push_back(m);
}

TEST(Sensors, OnlyNewSamplesReplaceLatestValues) {
    arrivals = {SAMPLE_DETECTED, SAMPLE_CLEAR, SAMPLE_DETECTED, SAMPLE_CLEAR};
    CaptureSensorValues();
    arrivals = {NO_SAMPLE, SAMPLE_DETECTED, NO_SAMPLE, SAMPLE_DETECTED};
    CaptureSensorValues();
    auto s = ReadLatestSensorValues();
    EXPECT_TRUE(s.front && s.left && s.right && s.dust);
    arrivals = {SAMPLE_CLEAR, NO_SAMPLE, SAMPLE_CLEAR, NO_SAMPLE};
    CaptureSensorValues();
    s = ReadLatestSensorValues();
    EXPECT_FALSE(s.front);
    EXPECT_TRUE(s.left);
    EXPECT_FALSE(s.right);
    EXPECT_TRUE(s.dust);
}

TEST(Actuators, DeliverBothCommandsOnceInOrder) {
    movement.clear();
    cleaning.clear();
    delivery_order.clear();
    IssueActuatorCommands(TURN_RIGHT, CLEAN_OFF);
    EXPECT_EQ(delivery_order, "MC");
    EXPECT_EQ(movement, std::vector<Direction>{TURN_RIGHT});
    EXPECT_EQ(cleaning, std::vector<CleanMode>{CLEAN_OFF});
}

namespace {
constexpr SensorValues clear{};
constexpr SensorValues blocked{true, true, true, false};
constexpr SensorValues dust_only{false, false, false, true};

void tick(SensorValues s) {
    UpdateFrontSensor(s.front);
    UpdateLeftSensor(s.left);
    UpdateRightSensor(s.right);
    UpdateDustSensor(s.dust);
    movement.clear();
    cleaning.clear();
    delivery_order.clear();
    Controller();
}

void expect_tick(SensorValues s, Direction direction, CleanMode mode) {
    tick(s);
    EXPECT_EQ(delivery_order, "MC");
    EXPECT_EQ(movement, std::vector<Direction>{direction});
    EXPECT_EQ(cleaning, std::vector<CleanMode>{mode});
}

class Cleaning : public ::testing::Test {
protected:
    void SetUp() override {
        // Six clear ticks bring every reachable state back to ordinary Forward.
        for (int i = 0; i < 6; ++i) tick(clear);
    }
};

TEST_F(Cleaning, SideObstaclesAloneAllowForwardCleaning) {
    expect_tick({false, true, true, false}, FORWARD, CLEAN_ON);
}

TEST_F(Cleaning, SensorArrivalsBetweenTicksUseLatestValuesWithoutIssuingCommands) {
    movement.clear();
    cleaning.clear();
    arrivals = {SAMPLE_DETECTED, NO_SAMPLE, NO_SAMPLE, NO_SAMPLE};
    CaptureSensorValues();
    arrivals = {NO_SAMPLE, SAMPLE_DETECTED, SAMPLE_DETECTED, SAMPLE_DETECTED};
    CaptureSensorValues();
    arrivals = {SAMPLE_CLEAR, NO_SAMPLE, NO_SAMPLE, NO_SAMPLE};
    CaptureSensorValues();
    EXPECT_TRUE(movement.empty());
    EXPECT_TRUE(cleaning.empty());
    Controller();
    EXPECT_EQ(movement, std::vector<Direction>{FORWARD});
    EXPECT_EQ(cleaning, std::vector<CleanMode>{CLEAN_UP});
}

class TurnTiming : public Cleaning,
                  public ::testing::WithParamInterface<std::tuple<bool, int>> {};

TEST_P(TurnTiming, ThreeTurnCommandsThenForwardWithRememberedDust) {
    const auto [left_blocked, dusty_tick] = GetParam();
    const auto turn = left_blocked ? TURN_RIGHT : TURN_LEFT;
    for (int n = 0; n < 3; ++n) {
        SCOPED_TRACE(n);
        // Obstacle changes after entry must not redirect the turn.
        expect_tick({true, n == 0 ? left_blocked : !left_blocked, false, n == dusty_tick},
                    turn, CLEAN_OFF);
    }
    expect_tick({true, true, true, dusty_tick == 3}, FORWARD,
                dusty_tick < 0 ? CLEAN_ON : CLEAN_UP);
}

INSTANTIATE_TEST_SUITE_P(BothDirections, TurnTiming,
    ::testing::Combine(::testing::Bool(), ::testing::Values(-1, 0, 1, 2, 3)));

TEST_F(Cleaning, BackwardUsesSideClearanceBeforeDust) {
    expect_tick(blocked, BACKWARD, CLEAN_OFF);
    expect_tick({false, true, true, false}, BACKWARD, CLEAN_OFF);
    expect_tick({false, false, false, true}, TURN_LEFT, CLEAN_OFF);
    expect_tick(clear, TURN_LEFT, CLEAN_OFF);
    expect_tick(clear, TURN_LEFT, CLEAN_OFF);
    expect_tick(clear, FORWARD, CLEAN_UP);
}

TEST_F(Cleaning, BackwardTakesOnlyClearRightSide) {
    expect_tick(blocked, BACKWARD, CLEAN_OFF);
    expect_tick({true, true, false, false}, TURN_RIGHT, CLEAN_OFF);
}

TEST_F(Cleaning, BackwardDustPauseHasThreeTicksEvenIfDustPersists) {
    const SensorValues dusty_blocked{true, true, true, true};
    expect_tick(dusty_blocked, BACKWARD, CLEAN_OFF);
    for (int n = 0; n < 3; ++n) expect_tick(dusty_blocked, STOP, CLEAN_UP);
    expect_tick(dusty_blocked, BACKWARD, CLEAN_OFF);
    expect_tick(dusty_blocked, STOP, CLEAN_UP);
    // Dust disappears and the sides clear. Resume backward before turning.
    expect_tick(clear, BACKWARD, CLEAN_OFF);
    expect_tick(clear, TURN_LEFT, CLEAN_OFF);
}

TEST_F(Cleaning, StopDuringBoostPersistsUntilDustClears) {
    expect_tick(dust_only, FORWARD, CLEAN_UP);
    expect_tick({true, true, true, true}, STOP, CLEAN_UP);
    for (int n = 0; n < 6; ++n) expect_tick(dust_only, STOP, CLEAN_UP);
    expect_tick(clear, FORWARD, CLEAN_ON);
}

TEST_F(Cleaning, FrontObstacleOnActivationBoundaryStopsImmediately) {
    for (int n = 0; n < 3; ++n) expect_tick(dust_only, FORWARD, CLEAN_UP);
    expect_tick({true, true, true, true}, STOP, CLEAN_UP);
    expect_tick(blocked, BACKWARD, CLEAN_OFF);
}

TEST_F(Cleaning, PersistentDustRenewsForwardBoost) {
    for (int n = 0; n < 7; ++n) expect_tick(dust_only, FORWARD, CLEAN_UP);
    expect_tick(clear, FORWARD, CLEAN_ON);
}

class CleanupExit : public Cleaning,
                    public ::testing::WithParamInterface<std::tuple<bool, Direction>> {};

TEST_P(CleanupExit, DustDisappearsAndLatestObstaclesSelectMotion) {
    const auto [was_stopped, direction] = GetParam();
    expect_tick(dust_only, FORWARD, CLEAN_UP);
    if (was_stopped) expect_tick({true, false, false, true}, STOP, CLEAN_UP);
    SensorValues obstacles{direction != FORWARD,
                           direction == TURN_RIGHT || direction == BACKWARD,
                           direction == BACKWARD, false};
    expect_tick(obstacles, direction, direction == FORWARD ? CLEAN_ON : CLEAN_OFF);
}

INSTANTIATE_TEST_SUITE_P(WhileMovingOrStopped, CleanupExit,
    ::testing::Combine(::testing::Bool(), ::testing::Values(FORWARD, TURN_LEFT, TURN_RIGHT, BACKWARD)));
}

