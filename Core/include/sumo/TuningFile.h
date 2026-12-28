// Reads the files in Tuning/. They are plain JSON, in groups:
//
//   { "Moving": { "walk_speed": { "value": 4.2, "min": 1, "max": 12,
//                                 "unit": "m/s", "note": "Top speed" } } }
//
// Decimals go straight to fixed point, never through a float, so every machine reads the
// same number.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "sumo/Fixed.h"
#include "sumo/Sim.h"

namespace sumo {

struct TuningEntry {
    std::string group;
    std::string name;
    std::string unit;
    std::string note;
    Fixed value;
    Fixed min;
    Fixed max;
};

// Reads a number like -12.375, rounded to the nearest step. No exponents, at most 12
// digits after the point, and nothing outside what Fixed can hold.
SUMO_API bool ParseDecimal(std::string_view text, Fixed& value);

// The shortest text that ParseDecimal reads back as the same value.
SUMO_API std::string FormatDecimal(Fixed value);

// Both return false and set error, in words for whoever edited the file, when something
// is wrong. The output is then unchanged.
SUMO_API bool ParseTuningFile(std::string_view text, std::vector<TuningEntry>& entries, std::string& error);

// A preset is a flat list of values that differ from the files:
//
//   { "bounce": 0.8, "zoom": 0.3 }
struct PresetValue {
    std::string name;
    Fixed value;
};
SUMO_API bool ParsePreset(std::string_view text, std::vector<PresetValue>& values, std::string& error);
SUMO_API std::string FormatPreset(const std::vector<PresetValue>& values);

struct NamedValue {
    const char* name;
    Fixed* value;
};
// Sets every value. Needs an entry for each exactly once, and no others.
SUMO_API bool SetValues(const std::vector<TuningEntry>& entries, const std::vector<NamedValue>& values,
                        std::string& error);

// The same for a whole set, such as SimTuning or ShowTuning.
template <typename Tuning>
bool ApplyTuning(const std::vector<TuningEntry>& entries, Tuning& tuning, std::string& error) {
    Tuning read;
    std::vector<NamedValue> values;
    VisitTuning(read, [&values](const char* name, Fixed& value) { values.push_back({name, &value}); });
    if (!SetValues(entries, values, error)) {
        return false;
    }
    tuning = read;
    return true;
}

}  // namespace sumo
