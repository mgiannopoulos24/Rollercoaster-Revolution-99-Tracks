#include "TestHarness.h"

#include <cstdio>

namespace rr99test {

namespace {
int g_failures = 0;
} // namespace

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

bool addTest(const char* name, TestFn fn) {
    registry().push_back(TestCase{ name, fn });
    return true;
}

void fail(const char* file, int line, const std::string& message) {
    std::printf("      %s:%d: %s\n", file, line, message.c_str());
    ++g_failures;
}

int runAll() {
    auto& tests = registry();
    int failedTests = 0;
    int skippedTests = 0;

    std::printf("Running %zu tests\n", tests.size());

    for (const auto& test : tests) {
        // A test whose name starts with DISABLED_ documents a known gap without
        // failing the suite. Rename it once the underlying issue is fixed.
        const std::string name = test.name != nullptr ? test.name : "";
        if (name.rfind("DISABLED_", 0) == 0) {
            std::printf("  [ SKIP ] %s\n", test.name);
            ++skippedTests;
            continue;
        }

        const int before = g_failures;
        std::printf("  [ RUN  ] %s\n", test.name);
        test.fn();

        if (g_failures == before) {
            std::printf("  [  OK  ] %s\n", test.name);
        } else {
            std::printf("  [ FAIL ] %s\n", test.name);
            ++failedTests;
        }
    }

    if (failedTests == 0) {
        std::printf("All %zu tests passed", tests.size());
        if (skippedTests > 0) {
            std::printf(" (%d skipped)", skippedTests);
        }
        std::printf("\n");
        return 0;
    }

    std::printf("%d of %zu tests failed (%d checks)\n", failedTests, tests.size(), g_failures);
    return 1;
}

} // namespace rr99test

int main() {
    return rr99test::runAll();
}
