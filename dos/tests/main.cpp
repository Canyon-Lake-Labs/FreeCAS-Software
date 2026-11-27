#include <cstring>

#include "t.hpp"

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    for (auto& c : t::cases()) {
        if (filter && !std::strstr(c.name, filter)) continue;
        int before = t::failures();
        try { c.fn(); } catch (std::exception& e) { t::fail(c.name, 0, std::string("exception: ") + e.what()); }
        std::cout << (t::failures() == before ? "  ok   " : "  FAIL ") << c.name << "\n";
        run++;
    }
    std::cout << run << " tests, " << t::failures() << " failed checks\n";
    return t::failures() ? 1 : 0;
}
