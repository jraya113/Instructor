// Looks into project files and changes them, as other programs do.
#pragma once

#include "spark3d/package/package.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <vector>

namespace instructor::test {

inline nlohmann::json ProjectIn(const std::filesystem::path& file) {
    const auto reader = spark3d::package::Reader::OpenFile(file);
    const auto text = reader ? reader->Read("project.json") : std::nullopt;
    EXPECT_TRUE(text) << file;
    return text ? nlohmann::json::parse(*text) : nlohmann::json();
}

/// Writes the file again with another project.json, as a vault does with the path to the model.
inline void Rewrite(const std::filesystem::path& file, const nlohmann::json& project) {
    std::vector<spark3d::package::Entry> entries;
    {
        const auto reader = spark3d::package::Reader::OpenFile(file);
        ASSERT_TRUE(reader);
        for (const auto& name : reader->Names()) {
            entries.push_back({name, name == "project.json" ? project.dump() : reader->Read(name).value_or(""), 0});
        }
    }
    const auto bytes = spark3d::package::Write(entries);
    ASSERT_TRUE(bytes);
    std::ofstream(file, std::ios::binary) << *bytes;
}

} // namespace instructor::test
