#include "sumo/TuningFile.h"

#include <algorithm>
#include <utility>

namespace sumo {
namespace {

constexpr std::size_t kLargestFile = 256 * 1024;

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// Walks through JSON text. Each step returns false after setting the error, so callers
// stop at the first problem.
class JsonReader {
public:
    JsonReader(std::string_view text, std::string& error) : text_(text), error_(error) {}

    bool Fail(const std::string& what) {
        error_ = "Line " + std::to_string(line_) + ": " + what;
        return false;
    }

    // Goes through one object and calls member(name) with the reader at its value.
    template <typename Member>
    bool Object(Member&& member) {
        if (!Expect('{')) {
            return false;
        }
        if (Next() == '}') {
            return Expect('}');
        }
        for (;;) {
            std::string name;
            if (!String(name) || !Expect(':') || !member(name)) {
                return false;
            }
            if (Next() != ',') {
                return Expect('}');
            }
            Expect(',');
            if (Next() == '}') {
                return Fail("there's a comma after the last item");
            }
        }
    }

    bool String(std::string& value) {
        if (Next() != '"') {
            return Fail("expected text in quotes");
        }
        ++at_;
        value.clear();
        while (at_ < text_.size() && text_[at_] != '"') {
            char c = text_[at_++];
            if (c == '\n' || c == '\r') {
                return Fail("a quote is missing at the end of the text");
            }
            if (c == '\\') {
                c = at_ < text_.size() ? text_[at_++] : '\0';
                if (c != '"' && c != '\\' && c != '/') {
                    return Fail("only \\\", \\\\ and \\/ are allowed after a backslash");
                }
            }
            value.push_back(c);
        }
        if (at_ >= text_.size()) {
            return Fail("a quote is missing at the end of the text");
        }
        ++at_;
        return true;
    }

    bool Number(Fixed& value) {
        Next();
        const std::size_t start = at_;
        while (at_ < text_.size() && (IsDigit(text_[at_]) || std::string_view("+-.eE").find(text_[at_]) !=
                                                                  std::string_view::npos)) {
            ++at_;
        }
        const std::string_view number = text_.substr(start, at_ - start);
        if (number.empty()) {
            return Fail("expected a number");
        }
        if (!ParseDecimal(number, value)) {
            return Fail("can't read the number " + std::string(number));
        }
        return true;
    }

    bool End() { return Next() == '\0' ? true : Fail("there's something after the last }"); }

private:
    // Skips spaces and returns the character after them, or 0 at the end.
    char Next() {
        while (at_ < text_.size() &&
               (text_[at_] == ' ' || text_[at_] == '\t' || text_[at_] == '\r' || text_[at_] == '\n')) {
            line_ += text_[at_] == '\n' ? 1 : 0;
            ++at_;
        }
        return at_ < text_.size() ? text_[at_] : '\0';
    }

    bool Expect(char wanted) {
        if (Next() != wanted) {
            return Fail(std::string("expected ") + wanted);
        }
        ++at_;
        return true;
    }

    std::string_view text_;
    std::string& error_;
    std::size_t at_ = 0;
    int line_ = 1;
};

// Remembers which of an entry's five parts were there.
struct Parts {
    bool value = false;
    bool min = false;
    bool max = false;
    bool unit = false;
    bool note = false;
};

bool ReadPart(JsonReader& reader, const std::string& part, TuningEntry& entry, Parts& seen) {
    const auto once = [&reader, &part](bool& flag) {
        const bool first = !flag;
        flag = true;
        return first ? true : reader.Fail("\"" + part + "\" is there twice");
    };
    if (part == "value") {
        return once(seen.value) && reader.Number(entry.value);
    }
    if (part == "min") {
        return once(seen.min) && reader.Number(entry.min);
    }
    if (part == "max") {
        return once(seen.max) && reader.Number(entry.max);
    }
    if (part == "unit") {
        return once(seen.unit) && reader.String(entry.unit);
    }
    if (part == "note") {
        return once(seen.note) && reader.String(entry.note);
    }
    return reader.Fail("\"" + part + "\" isn't one of value, min, max, unit and note");
}

bool ReadEntry(JsonReader& reader, TuningEntry& entry) {
    Parts seen;
    if (!reader.Object([&](const std::string& part) { return ReadPart(reader, part, entry, seen); })) {
        return false;
    }
    if (!(seen.value && seen.min && seen.max && seen.unit && seen.note)) {
        return reader.Fail(entry.name + " needs value, min, max, unit and note");
    }
    if (entry.value < entry.min || entry.value > entry.max) {
        return reader.Fail(entry.name + " is " + FormatDecimal(entry.value) + ", but has to be from " +
                           FormatDecimal(entry.min) + " to " + FormatDecimal(entry.max));
    }
    return true;
}

}  // namespace

bool ParseDecimal(std::string_view text, Fixed& value) {
    const bool negative = !text.empty() && text[0] == '-';
    std::size_t at = negative ? 1 : 0;

    std::int64_t whole = 0;
    std::size_t digits = 0;
    for (; at < text.size() && IsDigit(text[at]); ++at, ++digits) {
        whole = whole * 10 + (text[at] - '0');
        if (whole > 32767) {
            return false;
        }
    }
    if (digits == 0) {
        return false;
    }

    std::int64_t top = 0;
    std::int64_t bottom = 1;
    if (at < text.size() && text[at] == '.') {
        ++at;
        digits = 0;
        for (; at < text.size() && IsDigit(text[at]); ++at, ++digits) {
            if (digits == 12) {
                return false;
            }
            top = top * 10 + (text[at] - '0');
            bottom *= 10;
        }
        if (digits == 0) {
            return false;
        }
    }
    if (at != text.size()) {
        return false;
    }

    // Rounds to nearest, halves up. The sign goes on after, so halves go away from zero.
    const std::int64_t part = (top * Fixed::kOneRaw * 2 + bottom) / (bottom * 2);
    const std::int64_t raw = whole * Fixed::kOneRaw + part;
    if (raw > Fixed::kMaxRaw) {
        return false;
    }
    value = Fixed::FromRaw(negative ? -raw : raw);
    return true;
}

std::string FormatDecimal(Fixed value) {
    // Steps are 0.000015 apart, so five digits always tell two values apart.
    constexpr std::int64_t kScale = 100000;
    const std::int64_t raw = value.Raw();
    const std::int64_t size = raw < 0 ? -raw : raw;
    const std::int64_t scaled = (size * kScale * 2 + Fixed::kOneRaw) / (Fixed::kOneRaw * 2);
    std::string text = std::to_string(scaled / kScale);
    std::string part = std::to_string(kScale + scaled % kScale).substr(1);
    while (!part.empty() && part.back() == '0') {
        part.pop_back();
    }
    if (!part.empty()) {
        text += "." + part;
    }
    return raw < 0 ? "-" + text : text;
}

bool ParseTuningFile(std::string_view text, std::vector<TuningEntry>& entries, std::string& error) {
    if (text.size() > kLargestFile) {
        error = "The file is too large";
        return false;
    }
    JsonReader reader(text, error);
    std::vector<TuningEntry> read;
    const bool ok = reader.Object([&](const std::string& group) {
        return reader.Object([&](const std::string& name) {
            for (const TuningEntry& other : read) {
                if (other.name == name) {
                    return reader.Fail(name + " is there twice");
                }
            }
            TuningEntry entry;
            entry.group = group;
            entry.name = name;
            if (!ReadEntry(reader, entry)) {
                return false;
            }
            read.push_back(std::move(entry));
            return true;
        });
    });
    if (!ok || !reader.End()) {
        return false;
    }
    entries = std::move(read);
    return true;
}

bool ParsePreset(std::string_view text, std::vector<PresetValue>& values, std::string& error) {
    if (text.size() > kLargestFile) {
        error = "The file is too large";
        return false;
    }
    JsonReader reader(text, error);
    std::vector<PresetValue> read;
    const bool ok = reader.Object([&](const std::string& name) {
        for (const PresetValue& other : read) {
            if (other.name == name) {
                return reader.Fail(name + " is there twice");
            }
        }
        Fixed value;
        if (!reader.Number(value)) {
            return false;
        }
        read.push_back({name, value});
        return true;
    });
    if (!ok || !reader.End()) {
        return false;
    }
    values = std::move(read);
    return true;
}

std::string FormatPreset(const std::vector<PresetValue>& values) {
    std::string text = "{";
    for (const PresetValue& one : values) {
        text += (text.size() == 1 ? "\n  \"" : ",\n  \"") + one.name + "\": " + FormatDecimal(one.value);
    }
    return text + "\n}\n";
}

bool SetValues(const std::vector<TuningEntry>& entries, const std::vector<NamedValue>& values,
               std::string& error) {
    std::string missing;
    for (const NamedValue& wanted : values) {
        const auto entry = std::find_if(entries.begin(), entries.end(),
                                        [&wanted](const TuningEntry& one) { return one.name == wanted.name; });
        if (entry == entries.end()) {
            missing += (missing.empty() ? "" : ", ") + std::string(wanted.name);
        } else {
            *wanted.value = entry->value;
        }
    }
    if (!missing.empty()) {
        error = "Missing: " + missing;
        return false;
    }
    for (const TuningEntry& entry : entries) {
        if (std::none_of(values.begin(), values.end(),
                         [&entry](const NamedValue& one) { return entry.name == one.name; })) {
            error = "The game has no value called " + entry.name;
            return false;
        }
    }
    return true;
}

}  // namespace sumo
