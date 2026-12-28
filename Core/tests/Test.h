// A test runner small enough to read in a minute.
//
//   TEST(Fixed, AddsUp) { CHECK_EQ(1 + 1, 2); }
//
// Run all tests, or pass a prefix: sumo_core_tests Fixed.
#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "sumo/Fixed.h"

namespace test {

struct Case {
    std::string name;
    void (*run)();
};

std::vector<Case>& Cases();
void Fail(const char* file, int line, const std::string& what);

struct Register {
    Register(const char* suite, const char* name, void (*run)()) {
        Cases().push_back({std::string(suite) + "." + name, run});
    }
};

template <typename T>
std::string Show(const T& value) {
    return std::to_string(value);
}
inline std::string Show(bool value) { return value ? "true" : "false"; }
inline std::string Show(sumo::Fixed value) { return "raw " + std::to_string(value.Raw()); }

}  // namespace test

#define TEST(suite, name)                                                                    \
    static void Test_##suite##_##name();                                                     \
    static const test::Register register_##suite##_##name(#suite, #name, Test_##suite##_##name); \
    static void Test_##suite##_##name()

#define CHECK(condition)                                   \
    do {                                                   \
        if (!(condition)) {                                \
            test::Fail(__FILE__, __LINE__, #condition);    \
        }                                                  \
    } while (false)

#define CHECK_EQ(left, right)                                                          \
    do {                                                                               \
        const auto left_value = (left);                                                \
        const auto right_value = (right);                                              \
        if (!(left_value == right_value)) {                                            \
            test::Fail(__FILE__, __LINE__,                                             \
                       std::string(#left " is ") + test::Show(left_value) +            \
                           ", expected " + test::Show(right_value));                   \
        }                                                                              \
    } while (false)
