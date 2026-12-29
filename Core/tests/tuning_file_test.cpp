#include <filesystem>
#include <fstream>
#include <sstream>

#include "DecimalCases.h"
#include "Test.h"
#include "sumo/ShowTuning.h"
#include "sumo/TuningFile.h"

using namespace sumo;

namespace test {
static std::string Show(const std::string& value) { return "\"" + value + "\""; }
}  // namespace test

namespace {

std::string FileText(const std::string& name) {
    std::ifstream file(SUMO_TUNING_DIR "/" + name, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

std::string With(std::string text, const std::string& old, const std::string& now) {
    const std::size_t at = text.find(old);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? text : text.replace(at, old.size(), now);
}

// Reads a file the way the game does, and returns what it says is wrong.
std::string ErrorOf(const std::string& text) {
    std::vector<TuningEntry> entries;
    SimTuning tuning;
    std::string error;
    if (ParseTuningFile(text, entries, error)) {
        ApplyTuning(entries, tuning, error);
    }
    return error;
}

const std::string kSmall =
    "{ \"Moving\": {\n"
    "  \"walk_speed\": { \"value\": 5, \"min\": 1, \"max\": 9.5, \"unit\": \"m/s\", \"note\": \"A \\\"note\\\"\" }\n"
    "} }\n";

}  // namespace

TEST(TuningFile, ReadsDecimalsToTheNearestStep) {
    int count = 0;
    for (const DecimalCase& one : kDecimalCases) {
        Fixed value;
        CHECK(ParseDecimal(one.text, value));
        CHECK_EQ(value.Raw(), one.raw);
        ++count;
    }
    CHECK_EQ(count, 1000);
}

TEST(TuningFile, RefusesWhatIsNotAPlainDecimal) {
    for (const char* text : {"", "-", ".5", "5.", "+5", "1e3", "1.2.3", "--1", "0x10", " 1", "1 ", "32768",
                             "-32768", "32767.999999", "99999999999999999999", "0.1234567890123"}) {
        Fixed value = Fixed::FromInt(7);
        CHECK(!ParseDecimal(text, value));
        CHECK_EQ(value, Fixed::FromInt(7));
    }
}

TEST(TuningFile, WritesTextThatReadsBackTheSame) {
    const auto comes_back = [](Fixed value) {
        Fixed again;
        CHECK(ParseDecimal(FormatDecimal(value), again));
        CHECK_EQ(again, value);
    };
    for (std::int32_t raw = -Fixed::kOneRaw; raw <= Fixed::kOneRaw; ++raw) {
        comes_back(Fixed::FromRaw(raw));
    }
    for (std::int64_t raw = -Fixed::kMaxRaw; raw <= Fixed::kMaxRaw; raw += 104729) {
        comes_back(Fixed::FromRaw(raw));
    }
    comes_back(Fixed::Max());
    comes_back(Fixed::Min());
    CHECK_EQ(FormatDecimal(Fixed::FromRatio(42, 10)), std::string("4.2"));
    CHECK_EQ(FormatDecimal(Fixed::FromRatio(-1, 2)), std::string("-0.5"));
    CHECK_EQ(FormatDecimal(Fixed::FromInt(10)), std::string("10"));
}

template <typename Tuning>
static void CheckFile(const std::string& name) {
    std::vector<TuningEntry> entries;
    std::string error;
    CHECK(ParseTuningFile(FileText(name), entries, error));
    Tuning tuning;
    CHECK(ApplyTuning(entries, tuning, error));
    CHECK_EQ(error, std::string());
    for (const TuningEntry& entry : entries) {
        CHECK(entry.min < entry.max);
        CHECK(!entry.note.empty());
    }
}

TEST(TuningFile, TheFilesHaveEveryValue) {
    CheckFile<SimTuning>("default.json");
    CheckFile<ShowTuning>("show.json");
}

TEST(TuningFile, EveryoneGetsAtLeastTheRoomThatTwoHave) {
    std::vector<TuningEntry> entries;
    std::string error;
    SimTuning tuning;
    CHECK(ParseTuningFile(FileText("default.json"), entries, error));
    CHECK(ApplyTuning(entries, tuning, error));
    const auto floor = [&tuning](std::uint32_t players) {
        const Fixed radius = RingRadius(players, tuning);
        return radius * radius / Fixed::FromInt(static_cast<std::int32_t>(players));
    };
    CHECK(floor(3) >= floor(2));
    CHECK(floor(4) >= floor(2));
}

// The game looks values up by name alone, whichever file they are in.
TEST(TuningFile, NoNameIsInBothFiles) {
    std::vector<TuningEntry> rules;
    std::vector<TuningEntry> show;
    std::string error;
    CHECK(ParseTuningFile(FileText("default.json"), rules, error));
    CHECK(ParseTuningFile(FileText("show.json"), show, error));
    for (const TuningEntry& one : rules) {
        for (const TuningEntry& other : show) {
            CHECK(one.name != other.name);
        }
    }
}

TEST(TuningFile, EveryPresetFitsTheFiles) {
    std::vector<TuningEntry> all;
    std::string error;
    for (const char* name : {"default.json", "show.json"}) {
        std::vector<TuningEntry> entries;
        CHECK(ParseTuningFile(FileText(name), entries, error));
        all.insert(all.end(), entries.begin(), entries.end());
    }
    int presets = 0;
    for (const auto& file : std::filesystem::directory_iterator(std::string(SUMO_TUNING_DIR) + "/presets")) {
        ++presets;
        std::vector<PresetValue> preset;
        CHECK(ParsePreset(FileText("presets/" + file.path().filename().string()), preset, error));
        CHECK(!preset.empty());
        for (const PresetValue& one : preset) {
            bool fits = false;
            for (const TuningEntry& entry : all) {
                fits = fits || (entry.name == one.name && one.value >= entry.min && one.value <= entry.max);
            }
            CHECK(fits);
        }
    }
    CHECK(presets >= 4);
}

TEST(TuningFile, APresetReadsBackAsItWasSaved) {
    const std::vector<PresetValue> saved = {{"bounce", Fixed::FromRatio(8, 10)}, {"zoom", Fixed()}};
    const std::string text = FormatPreset(saved);
    CHECK_EQ(text, std::string("{\n  \"bounce\": 0.8,\n  \"zoom\": 0\n}\n"));
    for (const std::vector<PresetValue>& one : {saved, std::vector<PresetValue>()}) {
        std::vector<PresetValue> read(3);
        std::string error;
        CHECK(ParsePreset(FormatPreset(one), read, error));
        CHECK_EQ(read.size(), one.size());
        for (std::size_t i = 0; i < read.size(); ++i) {
            CHECK_EQ(read[i].name, one[i].name);
            CHECK_EQ(read[i].value, one[i].value);
        }
    }
    std::vector<PresetValue> read;
    std::string error;
    CHECK(!ParsePreset("{ \"bounce\": 1,\n \"bounce\": 2 }", read, error));
    CHECK_EQ(error, std::string("Line 2: bounce is there twice"));
}

TEST(TuningFile, KeepsEveryPartOfAnEntry) {
    std::vector<TuningEntry> entries;
    std::string error;
    CHECK(ParseTuningFile(kSmall, entries, error));
    CHECK_EQ(entries.size(), std::size_t{1});
    CHECK_EQ(entries[0].group, std::string("Moving"));
    CHECK_EQ(entries[0].name, std::string("walk_speed"));
    CHECK_EQ(entries[0].unit, std::string("m/s"));
    CHECK_EQ(entries[0].note, std::string("A \"note\""));
    CHECK_EQ(entries[0].value, Fixed::FromInt(5));
    CHECK_EQ(entries[0].min, Fixed::FromInt(1));
    CHECK_EQ(entries[0].max, Fixed::FromRatio(95, 10));
}

TEST(TuningFile, SaysWhatIsWrongAndWhere) {
    const auto changed = [](const std::string& old, const std::string& now) {
        return ErrorOf(With(kSmall, old, now));
    };
    CHECK_EQ(changed("\"value\": 5", "\"value\": fast"), std::string("Line 2: expected a number"));
    CHECK_EQ(changed("\"value\": 5", "\"value\": 5x"), std::string("Line 2: expected }"));
    CHECK_EQ(changed("\"value\": 5", "\"value\": 5e1"), std::string("Line 2: can't read the number 5e1"));
    CHECK_EQ(changed("\"value\": 5", "\"value\": 12"),
             std::string("Line 2: walk_speed is 12, but has to be from 1 to 9.5"));
    CHECK_EQ(changed("\"min\": 1, ", ""), std::string("Line 2: walk_speed needs value, min, max, unit and note"));
    CHECK_EQ(changed("\"min\": 1", "\"max\": 1"), std::string("Line 2: \"max\" is there twice"));
    CHECK_EQ(changed("\"min\"", "\"least\""),
             std::string("Line 2: \"least\" isn't one of value, min, max, unit and note"));
    CHECK_EQ(changed("\"m/s\"", "\"m/s"), std::string("Line 2: expected }"));
    CHECK_EQ(changed("m/s\", ", "m/s\", , "), std::string("Line 2: expected text in quotes"));
    CHECK_EQ(changed("} }\n", "}"), std::string("Line 3: expected }"));
    CHECK_EQ(changed("} }\n", "} } }"), std::string("Line 3: there's something after the last }"));
    CHECK_EQ(changed("} }\n", ", } }"), std::string("Line 3: there's a comma after the last item"));
    CHECK_EQ(changed("} }\n", "}, \"Ring\": 4 }"), std::string("Line 3: expected {"));
    CHECK_EQ(ErrorOf(""), std::string("Line 1: expected {"));
}

TEST(TuningFile, NeedsEveryValueOnceAndNoOthers) {
    CHECK_EQ(ErrorOf(kSmall).substr(0, 26), std::string("Missing: grip, charge_walk"));
    const std::string all = FileText("default.json");
    CHECK_EQ(ErrorOf(With(all, "\"grip\"", "\"girp\"")), std::string("Missing: grip"));
    CHECK_EQ(ErrorOf(With(all, "\"grip\"", "\"walk_speed\"")), std::string("Line 4: walk_speed is there twice"));
    CHECK_EQ(ErrorOf(With(all, "\"Ring\": {",
                          "\"Ring\": { \"wind\": { \"value\": 1, \"min\": 0, \"max\": 2, \"unit\": \"\", "
                          "\"note\": \"\" },")),
             std::string("The game has no value called wind"));
}

TEST(TuningFile, ABadFileChangesNothing) {
    std::vector<TuningEntry> entries(3);
    std::string error;
    CHECK(!ParseTuningFile("{ \"Moving\": {", entries, error));
    CHECK_EQ(entries.size(), std::size_t{3});
    CHECK(ParseTuningFile(kSmall, entries, error));
    SimTuning tuning;
    CHECK(!ApplyTuning(entries, tuning, error));
    CHECK_EQ(tuning.walk_speed, SimTuning().walk_speed);
}
