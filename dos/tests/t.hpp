// Minimal test framework: TEST(name) { CHECK(expr); CHECK_EQ(a, b); }
#pragma once
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace t {
struct Case { const char* name; std::function<void()> fn; };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int f = 0; return f; }
struct Reg { Reg(const char* n, std::function<void()> f) { cases().push_back({n, std::move(f)}); } };
inline void fail(const char* file, int line, const std::string& msg) {
    failures()++;
    std::cout << "    FAIL " << file << ":" << line << ": " << msg << "\n";
}
template <class A, class B> std::string show(const A& a, const B& b) {
    std::ostringstream s;
    s << "expected [" << b << "] got [" << a << "]";
    return s.str();
}
}  // namespace t

#define T_CAT2(a, b) a##b
#define T_CAT(a, b) T_CAT2(a, b)
#define TEST(name)                                                   \
    static void name();                                              \
    static t::Reg T_CAT(reg_, name)(#name, name);                    \
    static void name()
#define CHECK(e) do { if (!(e)) t::fail(__FILE__, __LINE__, #e); } while (0)
#define CHECK_EQ(a, b) do { auto _a = (a); auto _b = (b); if (!(_a == _b)) t::fail(__FILE__, __LINE__, std::string(#a " == " #b ": ") + t::show(_a, _b)); } while (0)
#define CHECK_NEAR(a, b, eps) do { double _a = (a), _b = (b); if ((_a > _b ? _a - _b : _b - _a) > (eps)) t::fail(__FILE__, __LINE__, std::string(#a " ~= " #b ": ") + t::show(_a, _b)); } while (0)
