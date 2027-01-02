#include "instructor/core/version.hpp"

#include <gtest/gtest.h>

#include <regex>
#include <string>

// docs/versions.md. All Spark apps count like this.
TEST(Version, IsYearMonthAndBuild) {
    const std::string version(instructor::core::Version());
    EXPECT_TRUE(std::regex_match(version, std::regex(R"(20\d\d\.([1-9]|1[0-2])\.[1-9]\d*)"))) << version;
}
