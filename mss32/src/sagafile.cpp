/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/bartonsun/D2ModdingToolset)
 * Copyright (C) 2026 Max Vynogradov.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "sagafile.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>

namespace hooks {

namespace {

/** Header of MQRC record in .ff, .csg and other files of the game. */
struct RecordHeader
{
    char signature[4];
    std::uint32_t unknown;
    std::uint32_t id;
    std::uint32_t size;
    std::uint32_t allocatedSize;
    std::uint32_t used;
    std::uint32_t unknown2;
};

static_assert(sizeof(RecordHeader) == 28, "Size of RecordHeader structure must be exactly 28 bytes");

/** Contents of the Header.cpn record. */
struct SagaFileHeader
{
    std::uint32_t version; /**< 1 or 100. */
    char name[33];
    char description[256];
    char author[35];
    std::uint32_t raceId;
    std::uint32_t unknown;
    std::uint32_t unknown2;
};

static_assert(sizeof(SagaFileHeader) == 340,
              "Size of SagaFileHeader structure must be exactly 340 bytes");

template <std::size_t N>
std::string getString(const char (&text)[N])
{
    return {text, std::find(text, text + N, '\0')};
}

/** Calls the function for each record until it returns true. */
template <typename F>
void forEachRecord(std::ifstream& stream, F&& func)
{
    std::array<char, 28> fileHeader{};
    if (!stream.read(fileHeader.data(), fileHeader.size())
        || std::memcmp(fileHeader.data(), "MQDB", 4)) {
        return;
    }

    RecordHeader record;
    while (stream.read(reinterpret_cast<char*>(&record), sizeof(record))
           && !std::memcmp(record.signature, "MQRC", 4)) {
        const auto contents{stream.tellg()};
        if (func(record)) {
            return;
        }

        stream.clear();
        stream.seekg(contents + static_cast<std::streamoff>(record.allocatedSize));
    }
}

/** Order.cpn contains number of strings and the strings themselves, nothing else. */
std::vector<std::string> parseOrder(const std::vector<char>& data)
{
    std::uint32_t count{};
    if (data.size() <= sizeof(count)) {
        return {};
    }

    std::memcpy(&count, data.data(), sizeof(count));

    std::vector<std::string> result;
    for (auto it = data.begin() + sizeof(count); it != data.end();) {
        const auto end = std::find(it, data.end(), '\0');
        if (end == data.end() || end == it || result.size() == count) {
            return {};
        }

        result.emplace_back(it, end);
        it = end + 1;
    }

    return result.size() == count ? result : std::vector<std::string>{};
}

/** Returns offset of ScenarioFileHeader::name from the start of .sg file, 0 for other data. */
std::size_t getScenarioNameOffset(const std::vector<char>& data)
{
    constexpr std::size_t offsetInHeader{278};
    const auto startsWith = [&](const char* signature) {
        const auto length = std::strlen(signature);
        return data.size() > length && !std::memcmp(data.data(), signature, length);
    };

    if (startsWith("D2EESFISIG")) {
        return 43 + offsetInHeader;
    }

    // Scenarios made before Rise of the Elves
    return startsWith("MidFile") ? 42 + offsetInHeader : 0;
}

} // namespace

std::optional<SagaHeader> readSagaHeader(const std::filesystem::path& file)
{
    std::ifstream stream{file, std::ios::binary};

    std::optional<SagaHeader> result;
    forEachRecord(stream, [&](const RecordHeader& record) {
        // Names of the records are not used, size and version are enough
        SagaFileHeader header;
        if (record.size == sizeof(header)
            && stream.read(reinterpret_cast<char*>(&header), sizeof(header))
            && (header.version == 1 || header.version == 100)) {
            result = SagaHeader{getString(header.name), getString(header.author)};
        }

        return result.has_value();
    });

    return result;
}

SagaScenarios readSagaScenarios(const std::filesystem::path& file)
{
    constexpr std::size_t nameLength{256};
    constexpr std::size_t orderSizeMax{0x4000};

    std::ifstream stream{file, std::ios::binary};

    std::vector<std::string> files;
    std::vector<std::string> names;
    forEachRecord(stream, [&](const RecordHeader& record) {
        std::vector<char> data(std::min<std::size_t>(record.size, orderSizeMax));
        if (!stream.read(data.data(), data.size())) {
            return false;
        }

        // Scenarios are stored in the same order as their names in Order.cpn
        const auto nameOffset = getScenarioNameOffset(data);
        if (nameOffset && data.size() >= nameOffset + nameLength) {
            const auto begin = data.begin() + nameOffset;
            names.emplace_back(begin, std::find(begin, begin + nameLength, '\0'));
        } else if (files.empty() && record.size <= orderSizeMax) {
            files = parseOrder(data);
        }

        return false;
    });

    SagaScenarios result;
    for (std::size_t i = 0; i < files.size(); ++i) {
        result.push_back({files[i], names.size() == files.size() ? names[i] : ""});
    }

    return result;
}

std::optional<int> findSagaScenario(const SagaScenarios& scenarios,
                                    const std::vector<std::string>& nextFiles)
{
    if (scenarios.size() <= nextFiles.size()) {
        return {};
    }

    const auto index = scenarios.size() - nextFiles.size() - 1;
    if (!std::equal(nextFiles.begin(), nextFiles.end(), scenarios.begin() + index + 1,
                    [](const auto& name, const auto& scenario) { return name == scenario.file; })) {
        return {};
    }

    return static_cast<int>(index);
}

std::optional<SagaScenarios> findMissingScenarios(const SagaScenarios& original,
                                                  const std::string& currentName,
                                                  const std::vector<std::string>& nextFiles)
{
    const auto hasName = [&](const auto& scenario) { return scenario.name == currentName; };
    if (currentName.empty() || std::count_if(original.begin(), original.end(), hasName) != 1) {
        return {};
    }

    SagaScenarios result;
    const auto current = std::find_if(original.begin(), original.end(), hasName);
    std::copy_if(current + 1, original.end(), std::back_inserter(result),
                 [&](const auto& scenario) {
                     return std::find(nextFiles.begin(), nextFiles.end(), scenario.file)
                            == nextFiles.end();
                 });
    return result;
}

std::string getSafeFolderName(const std::string& name)
{
    // Path to the save must fit into 260 characters
    constexpr std::size_t maxLength{64};

    auto result{name.substr(0, maxLength)};
    for (auto& c : result) {
        // The game replaces %KEYWORDS% in texts
        if (static_cast<unsigned char>(c) < ' ' || std::strchr("<>:\"/\\|?*%", c)) {
            c = '_';
        }
    }

    // Windows removes trailing spaces and dots
    const auto last = result.find_last_not_of(" .");
    result.resize(last == std::string::npos ? 0 : last + 1);
    result.erase(0, result.find_first_not_of(' '));

    // [SAVE-09] avoid Windows reserved device names (CON, AUX, NUL, COM1..9, LPT1..9, PRN)
    static const char* const devices[]{"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3",
                                       "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1",
                                       "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8",
                                       "LPT9"};
    std::string base{result.substr(0, result.find('.'))};
    for (auto& ch : base) {
        if (ch >= 'a' && ch <= 'z')
            ch = static_cast<char>(ch - 32);
    }
    for (const auto* d : devices) {
        if (base == d) {
            result = "_" + result;
            break;
        }
    }

    return result.empty() ? "_" : result;
}

} // namespace hooks
