// Tiny self-written test runner: TEST(name) { CHECK(...); CHECK_EQ(a, b); }
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <cstdio>

namespace test {

using Fn = void (*)();

struct Case {
    const char* name;
    Fn fn;
    Case* next;
};

Case*& Head();
void Fail(const char* file, int line, const char* expr);
void Register(Case* c);

struct Registrar {
    Case c;
    Registrar(const char* name, Fn fn) : c{name, fn, nullptr} { Register(&c); }
};

}  // namespace test

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)

#define TEST(name)                                                                            \
    static void TEST_CONCAT(test_fn_, name)();                                                \
    static test::Registrar TEST_CONCAT(test_reg_, name)(#name, &TEST_CONCAT(test_fn_, name)); \
    static void TEST_CONCAT(test_fn_, name)()

#define CHECK(expr)                                         \
    do {                                                    \
        if (!(expr)) test::Fail(__FILE__, __LINE__, #expr); \
    } while (0)

#define CHECK_EQ(a, b)                                                   \
    do {                                                                 \
        if (!((a) == (b))) test::Fail(__FILE__, __LINE__, #a " == " #b); \
    } while (0)
