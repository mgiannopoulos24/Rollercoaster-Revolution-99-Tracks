#ifndef RR99_TEST_TESTHARNESS_H
#define RR99_TEST_TESTHARNESS_H

#include <cmath>
#include <string>
#include <vector>

namespace rr99test {

using TestFn = void (*)();

struct TestCase {
    const char* name;
    TestFn fn;
};

std::vector<TestCase>& registry();
bool addTest(const char* name, TestFn fn);
void fail(const char* file, int line, const std::string& message);
int runAll();

template <typename T>
std::string describe(const T& value) {
    return std::to_string(value);
}

inline std::string describe(bool value) {
    return value ? "true" : "false";
}

inline std::string describe(const std::string& value) {
    return value;
}

inline std::string describe(const char* value) {
    return value != nullptr ? value : "(null)";
}

} // namespace rr99test

#define RR99_TEST(testName)                                                                             \
    static void testName();                                                                             \
    static const bool rr99Registered_##testName = ::rr99test::addTest(#testName, testName);              \
    static void testName()

#define CHECK(cond)                                                                                     \
    do {                                                                                                \
        if (!(cond)) {                                                                                  \
            ::rr99test::fail(__FILE__, __LINE__, "CHECK failed: " #cond);                               \
        }                                                                                               \
    } while (false)

#define CHECK_MSG(cond, message)                                                                        \
    do {                                                                                                \
        if (!(cond)) {                                                                                  \
            ::rr99test::fail(__FILE__, __LINE__, std::string("CHECK failed: " #cond " | ") + (message)); \
        }                                                                                               \
    } while (false)

#define CHECK_EQ(actual, expected)                                                                      \
    do {                                                                                                \
        const auto rr99Actual = (actual);                                                               \
        const auto rr99Expected = (expected);                                                           \
        if (!(rr99Actual == rr99Expected)) {                                                            \
            ::rr99test::fail(                                                                           \
                __FILE__,                                                                               \
                __LINE__,                                                                               \
                std::string(#actual " == " #expected " | got ") + ::rr99test::describe(rr99Actual) +   \
                    ", expected " + ::rr99test::describe(rr99Expected));                                \
        }                                                                                               \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance)                                                         \
    do {                                                                                                \
        const double rr99Actual = static_cast<double>(actual);                                          \
        const double rr99Expected = static_cast<double>(expected);                                      \
        if (!(std::abs(rr99Actual - rr99Expected) <= static_cast<double>(tolerance))) {                 \
            ::rr99test::fail(                                                                           \
                __FILE__,                                                                               \
                __LINE__,                                                                               \
                std::string(#actual " ~= " #expected " | got ") + ::rr99test::describe(rr99Actual) +   \
                    ", expected " + ::rr99test::describe(rr99Expected) + " +/- " +                       \
                    ::rr99test::describe(static_cast<double>(tolerance)));                             \
        }                                                                                               \
    } while (false)

#endif // RR99_TEST_TESTHARNESS_H
