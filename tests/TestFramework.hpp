#pragma once

#include <cstdio>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace dgc::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& Registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        Registry().push_back({name, std::move(fn)});
    }
};

struct FailureException : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline int& CurrentFailureCount() {
    static int count = 0;
    return count;
}

inline void RecordFailure(const char* file, int line, const std::string& expr) {
    ++CurrentFailureCount();
    std::fprintf(stderr, "  [FAIL] %s:%d: %s\n", file, line, expr.c_str());
}

inline int RunAll() {
    int passed = 0;
    int failed = 0;
    for (const auto& tc : Registry()) {
        CurrentFailureCount() = 0;
        std::printf("[RUN ] %s\n", tc.name.c_str());
        try {
            tc.fn();
        } catch (const FailureException&) {
            // Recorded already
        } catch (const std::exception& ex) {
            RecordFailure(__FILE__, __LINE__, std::string("Uncaught std::exception: ") + ex.what());
        } catch (...) {
            RecordFailure(__FILE__, __LINE__, "Uncaught unknown exception");
        }
        if (CurrentFailureCount() == 0) {
            std::printf("[PASS] %s\n", tc.name.c_str());
            ++passed;
        } else {
            std::printf("[FAIL] %s (%d assertion(s) failed)\n", tc.name.c_str(), CurrentFailureCount());
            ++failed;
        }
    }
    std::printf("\nSummary: %d passed, %d failed (total %zu)\n", passed, failed, Registry().size());
    return failed == 0 ? 0 : 1;
}

}  // namespace dgc::test

#define DGC_TEST_CONCAT_IMPL(a, b) a##b
#define DGC_TEST_CONCAT(a, b) DGC_TEST_CONCAT_IMPL(a, b)

#define TEST_CASE(name)                                                              \
    static void DGC_TEST_CONCAT(dgc_test_fn_, __LINE__)();                           \
    static ::dgc::test::Registrar DGC_TEST_CONCAT(dgc_test_reg_, __LINE__)(          \
        name, &DGC_TEST_CONCAT(dgc_test_fn_, __LINE__));                             \
    static void DGC_TEST_CONCAT(dgc_test_fn_, __LINE__)()

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            ::dgc::test::RecordFailure(__FILE__, __LINE__, "CHECK(" #cond ")");      \
        }                                                                            \
    } while (false)

#define REQUIRE(cond)                                                                \
    do {                                                                             \
        if (!(cond)) {                                                               \
            ::dgc::test::RecordFailure(__FILE__, __LINE__, "REQUIRE(" #cond ")");    \
            throw ::dgc::test::FailureException("REQUIRE failed");                   \
        }                                                                            \
    } while (false)

#define CHECK_EQ(lhs, rhs)                                                           \
    do {                                                                             \
        if (!((lhs) == (rhs))) {                                                     \
            ::dgc::test::RecordFailure(__FILE__, __LINE__,                           \
                                       "CHECK_EQ(" #lhs ", " #rhs ")");              \
        }                                                                            \
    } while (false)

#define REQUIRE_EQ(lhs, rhs)                                                         \
    do {                                                                             \
        if (!((lhs) == (rhs))) {                                                     \
            ::dgc::test::RecordFailure(__FILE__, __LINE__,                           \
                                       "REQUIRE_EQ(" #lhs ", " #rhs ")");            \
            throw ::dgc::test::FailureException("REQUIRE_EQ failed");                \
        }                                                                            \
    } while (false)
