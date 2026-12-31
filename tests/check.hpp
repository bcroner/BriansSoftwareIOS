// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

struct TestCase {
    const char* name;
    std::function<void()> body;
};
std::vector<TestCase>& test_registry();
void report_failure(const char* file, int line, const std::string& what);

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { test_registry().push_back({name, std::move(body)}); }
};

// Removed when it goes out of scope.
struct TempDir {
    std::filesystem::path path;
    TempDir();
    ~TempDir();
};

#define TEST(name)                                  \
    static void test_##name();                      \
    static Registrar registrar_##name(#name, test_##name); \
    static void test_##name()

#define CHECK(cond) \
    do { if (!(cond)) report_failure(__FILE__, __LINE__, #cond); } while (0)

template <class A, class B>
void check_eq(const A& a, const B& b, const char* expr, const char* file, int line) {
    if (a == b) return;
    std::string what = expr;
    if constexpr (requires { std::string(a); std::string(b); }) what += "\n    got:  " + std::string(a) + "\n    want: " + std::string(b);
    else if constexpr (requires { std::to_string(a); std::to_string(b); }) what += "\n    got:  " + std::to_string(a) + "\n    want: " + std::to_string(b);
    report_failure(file, line, what);
}
#define CHECK_EQ(a, b) check_eq((a), (b), #a " == " #b, __FILE__, __LINE__)
