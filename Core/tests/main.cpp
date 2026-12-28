#include "Test.h"

namespace test {
namespace {
int g_failures = 0;
}

std::vector<Case>& Cases() {
    static std::vector<Case> cases;
    return cases;
}

void Fail(const char* file, int line, const std::string& what) {
    ++g_failures;
    std::cout << file << ":" << line << ": " << what << "\n";
}

}  // namespace test

int main(int argc, char** argv) {
    const std::string prefix = argc > 1 ? argv[1] : "";
    int ran = 0;
    int failed = 0;
    for (const auto& test_case : test::Cases()) {
        if (test_case.name.compare(0, prefix.size(), prefix) != 0) {
            continue;
        }
        const int before = test::g_failures;
        test_case.run();
        ++ran;
        if (test::g_failures != before) {
            ++failed;
            std::cout << "FAILED " << test_case.name << "\n";
        }
    }
    std::cout << ran << " tests, " << failed << " failed\n";
    // A prefix that matches nothing is a mistake, not a pass.
    return ran > 0 && failed == 0 ? 0 : 1;
}
