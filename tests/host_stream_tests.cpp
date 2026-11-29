#include "host.h"
#include <gtest/gtest.h>
#include <cstdio>
#include <string_view>

namespace {
std::string_view input;
bool error_at_end;
}

// Feed bytes at the C stream boundary, after any host newline translation.
extern "C" int __wrap_getchar(void) {
    if (input.empty()) return EOF;
    const char ch = input.front();
    input.remove_prefix(1);
    return static_cast<unsigned char>(ch);
}

extern "C" int __real_ferror(FILE *stream);
extern "C" int __wrap_ferror(FILE *stream) {
    if (stream == stdin) return error_at_end && input.empty();
    return __real_ferror(stream);
}

TEST(HostStream, AcceptsRawCrLf) {
    input = "1-0-\r\n";
    error_at_end = false;
    ASSERT_EQ(ReadSensorFrame(), FRAME_READY);
    const auto samples = ArrivedSensorSamples();
    EXPECT_EQ(samples.front, SAMPLE_DETECTED);
    EXPECT_EQ(samples.left, NO_SAMPLE);
    EXPECT_EQ(samples.right, SAMPLE_CLEAR);
    EXPECT_EQ(samples.dust, NO_SAMPLE);
}

TEST(HostStream, ReadFailureAfterFourthFieldPreservesLastCompleteFrame) {
    input = "0000\n";
    error_at_end = false;
    ASSERT_EQ(ReadSensorFrame(), FRAME_READY);
    input = "1111";
    error_at_end = true;
    EXPECT_EQ(ReadSensorFrame(), INPUT_ERROR);
    const auto samples = ArrivedSensorSamples();
    EXPECT_EQ(samples.front, SAMPLE_CLEAR);
    EXPECT_EQ(samples.left, SAMPLE_CLEAR);
    EXPECT_EQ(samples.right, SAMPLE_CLEAR);
    EXPECT_EQ(samples.dust, SAMPLE_CLEAR);
}
