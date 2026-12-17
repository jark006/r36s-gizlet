#pragma once

#include <cstdio>
#include <cstdlib>
#include <vector>

struct TestCase {
    const char *name;
    void (*function)();
};

inline std::vector<TestCase> &test_cases()
{
    static std::vector<TestCase> cases;
    return cases;
}

struct TestRegister {
    TestRegister(const char *name, void (*function)())
    {
        test_cases().push_back(TestCase{name, function});
    }
};

#define TEST(name)                                                                  \
    static void test_##name();                                                      \
    static TestRegister register_##name(#name, test_##name);                        \
    static void test_##name()

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                         #condition);                                               \
            std::exit(1);                                                           \
        }                                                                           \
    } while (false)

#define CHECK_EQ(actual, expected)                                                  \
    do {                                                                            \
        const auto actual_value = (actual);                                         \
        const auto expected_value = (expected);                                     \
        if (!(actual_value == expected_value)) {                                    \
            std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s\n", __FILE__, __LINE__, \
                         #actual);                                                  \
            std::exit(1);                                                           \
        }                                                                           \
    } while (false)

inline int run_tests()
{
    for (const auto &test : test_cases()) {
        std::printf("[ RUN  ] %s\n", test.name);
        test.function();
        std::printf("[  OK  ] %s\n", test.name);
    }
    std::printf("%zu tests passed\n", test_cases().size());
    return 0;
}
