// Calculator logic, separate from the UI so it can be tested: an immediate-execution calculator
// (like a desk calculator: 2 + 3 * 4 = 20) with memory, percent, square root and reciprocal.
#pragma once
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace apps {

class CalcEngine {
public:
    // Feeds one key: digits, ".", "+", "-", "*", "/", "=", "C" (clear all), "CE" (clear entry),
    // "BS" (backspace), "+-", "%", "sqrt", "1/x", "MC", "MR", "M+", "M-".
    void key(const std::string& k) {
        if (error_ && k != "C" && k != "CE") return;
        if (k.size() == 1 && (std::isdigit((unsigned char)k[0]) || k == ".")) return digit(k[0]);
        if (k == "C") { double m = mem_; *this = CalcEngine{}; mem_ = m; return; }  // memory survives C
        if (k == "CE") { entry_ = "0"; error_ = false; fresh_ = false; return; }
        if (k == "BS") {
            if (fresh_) return;
            entry_.pop_back();
            if (entry_.empty() || entry_ == "-") entry_ = "0";
            return;
        }
        if (k == "+-") { set(-value()); fresh_ = false; return; }
        if (k == "%") { set(acc_ * value() / 100.0); return; }
        if (k == "sqrt") { value() < 0 ? fail() : set(std::sqrt(value())); return; }
        if (k == "1/x") { value() == 0 ? fail() : set(1.0 / value()); return; }
        if (k == "MC") { mem_ = 0; return; }
        if (k == "MR") { set(mem_); return; }
        if (k == "M+") { mem_ += value(); fresh_ = true; return; }
        if (k == "M-") { mem_ -= value(); fresh_ = true; return; }
        if (k == "=") { apply(); op_ = 0; fresh_ = true; return; }
        if (k.size() == 1 && std::string("+-*/").find(k[0]) != std::string::npos) {
            if (!(fresh_ && op_)) apply();  // pressing two operators in a row just changes the operator
            op_ = k[0];
            fresh_ = true;
        }
    }
    std::string display() const { return error_ ? "Cannot divide by zero" : entry_; }
    bool has_memory() const { return mem_ != 0; }
    char pending_op() const { return op_; }

private:
    std::string entry_ = "0";
    double acc_ = 0, mem_ = 0;
    char op_ = 0;
    bool fresh_ = true;  // next digit starts a new entry
    bool error_ = false;

    double value() const { return std::strtod(entry_.c_str(), nullptr); }
    void digit(char c) {
        if (fresh_) { entry_ = c == '.' ? "0." : std::string(1, c); fresh_ = false; return; }
        if (c == '.' && entry_.find('.') != std::string::npos) return;
        if (entry_.size() >= 16) return;
        if (entry_ == "0" && c != '.') entry_ = c;
        else entry_ += c;
    }
    void set(double v) {
        if (!std::isfinite(v)) return fail();
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.12g", v);
        entry_ = buf;
        if (entry_ == "-0") entry_ = "0";
        fresh_ = true;
    }
    void apply() {
        double v = value();
        switch (op_) {
            case '+': acc_ += v; break;
            case '-': acc_ -= v; break;
            case '*': acc_ *= v; break;
            case '/': if (v == 0) return fail(); acc_ /= v; break;
            default: acc_ = v;
        }
        set(acc_);
    }
    void fail() { error_ = true; op_ = 0; acc_ = 0; entry_ = "0"; }
};

}  // namespace apps
