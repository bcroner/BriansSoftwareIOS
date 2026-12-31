// SPDX-License-Identifier: AGPL-3.0-or-later
#include "check.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

namespace {
int g_failures = 0;
}

std::vector<TestCase>& test_registry() {
    static std::vector<TestCase> r;
    return r;
}

void report_failure(const char* file, int line, const std::string& what) {
    ++g_failures;
    std::printf("  %s:%d: %s\n", file, line, what.c_str());
}

TempDir::TempDir() {
    std::string t = (std::filesystem::temp_directory_path() / "bsios_test_XXXXXX").string();
    if (!mkdtemp(t.data())) std::abort();
    path = std::filesystem::canonical(t);
}
TempDir::~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
}

// bsios_tests [substring of test names]
int main(int argc, char** argv) {
    int ran = 0, failed = 0;
    for (const auto& t : test_registry()) {
        if (argc > 1 && !std::strstr(t.name, argv[1])) continue;
        int before = g_failures;
        t.body();
        ++ran;
        bool ok = g_failures == before;
        failed += !ok;
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", t.name);
    }
    std::printf("%d tests, %d failed\n", ran, failed);
    return failed || ran == 0 ? 1 : 0;
}
