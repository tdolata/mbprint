#ifndef _CHECK_HPP_
#define _CHECK_HPP_

// Minimal dependency-free test harness.

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct TestCase {
    const char *name;
    std::function<void()> fn;
};

inline std::vector<TestCase> &Tests() {
    static std::vector<TestCase> t;
    return t;
}

inline int &Failures() {
    static int f = 0;
    return f;
}

struct TestRegistrar {
    TestRegistrar(const char *name, std::function<void()> fn) { Tests().push_back({name, fn}); }
};

#define TEST(name)                                              \
    static void test_##name();                                  \
    static TestRegistrar registrar_##name(#name, test_##name);  \
    static void test_##name()

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed\n"; \
            Failures()++;                                                             \
        }                                                                             \
    } while (0)

#define CHECK_EQ(a, b)                                                                 \
    do {                                                                               \
        auto va_ = (a);                                                                \
        auto vb_ = (b);                                                                \
        if (!(va_ == vb_)) {                                                           \
            std::ostringstream os_;                                                    \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK_EQ(" #a ", " #b ") failed: " \
                << va_ << " != " << vb_ << "\n";                                       \
            std::cerr << os_.str();                                                    \
            Failures()++;                                                              \
        }                                                                              \
    } while (0)

#define CHECK_THROWS(expr)                                                            \
    do {                                                                              \
        bool thrown_ = false;                                                         \
        try { (void)(expr); } catch (const std::exception &) { thrown_ = true; }     \
        if (!thrown_) {                                                               \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK_THROWS(" #expr ") failed\n"; \
            Failures()++;                                                             \
        }                                                                             \
    } while (0)

inline int RunTests() {
    for (auto &t : Tests()) {
        int before = Failures();
        try {
            t.fn();
        } catch (const std::exception &e) {
            std::cerr << t.name << ": unexpected exception: " << e.what() << "\n";
            Failures()++;
        }
        std::cout << (Failures() == before ? "[  OK  ] " : "[ FAIL ] ") << t.name << "\n";
    }
    std::cout << Tests().size() << " tests, " << Failures() << " failed checks\n";
    return Failures() == 0 ? 0 : 1;
}

#endif
