#include "instructor/core/version.hpp"

#include <gtest/gtest.h>

#include <algorithm>

TEST(Version, HasThreeNumbers) {
    const auto version = instructor::core::Version();
    EXPECT_EQ(std::count(version.begin(), version.end(), '.'), 2);
    EXPECT_TRUE(std::all_of(version.begin(), version.end(), [](char c) { return c == '.' || (c >= '0' && c <= '9'); }));
}
