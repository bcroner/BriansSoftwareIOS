// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace calculator {

// Immediate-execution calculator, driven by key labels.
class Engine {
public:
    void press(const std::string& key) {
        if (key == "C") {
            *this = Engine{};
            return;
        }
        if (error_) return; // only C clears an error
        if (key.size() == 1 && ((key[0] >= '0' && key[0] <= '9') || key[0] == '.')) digit(key[0]);
        else if (key == "+" || key == "-" || key == "*" || key == "/") binary(key[0]);
        else if (key == "=") equals();
        else unary(key);
    }

    std::string display() const {
        if (error_) return "Error";
        if (typing_) return entry_;
        char buf[40];
        std::snprintf(buf, sizeof(buf), "%.12g", value_ == 0.0 ? 0.0 : value_); // no "-0"
        return buf;
    }
    char pending() const { return op_; }

private:
    double value_ = 0.0; // what is shown when not typing
    double left_ = 0.0;
    double repeat_ = 0.0;
    char op_ = 0, last_op_ = 0;
    std::string entry_;
    bool typing_ = false;
    bool fresh_ = false; // a right-hand operand has been entered since op_
    bool error_ = false;

    void settle(double v) {
        value_ = v;
        typing_ = false;
        error_ = !std::isfinite(v);
    }
    void digit(char c) {
        if (!typing_) {
            entry_ = c == '.' ? "0" : "";
            typing_ = true;
        }
        if (c == '.' && entry_.find('.') != std::string::npos) return;
        if (entry_ == "0" && c != '.') entry_.clear();
        if (entry_.size() < 16) entry_ += c;
        value_ = std::strtod(entry_.c_str(), nullptr);
        fresh_ = true;
    }
    static double apply(double a, char op, double b) {
        switch (op) {
            case '+': return a + b;
            case '-': return a - b;
            case '*': return a * b;
            case '/': return b == 0.0 ? std::nan("") : a / b;
            default: return b;
        }
    }
    void binary(char op) {
        if (op_ && fresh_) settle(apply(left_, op_, value_)); // 2 + 3 + shows 5
        left_ = value_;
        op_ = op; // pressing another operator just replaces it
        fresh_ = false;
        typing_ = false;
    }
    void equals() {
        if (op_) {
            last_op_ = op_;
            repeat_ = value_;
            settle(apply(left_, op_, value_));
            op_ = 0;
        } else if (last_op_) {
            settle(apply(value_, last_op_, repeat_)); // = = repeats
        }
        typing_ = fresh_ = false;
    }
    void unary(const std::string& k) {
        const double x = value_;
        if (k == "+/-") settle(-x);
        else if (k == "%") settle(x / 100.0);
        else if (k == "sin") settle(std::sin(x));
        else if (k == "cos") settle(std::cos(x));
        else if (k == "tan") settle(std::tan(x));
        else if (k == "sqrt") settle(x < 0.0 ? std::nan("") : std::sqrt(x));
        else if (k == "x^2") settle(x * x);
        else if (k == "ln") settle(x <= 0.0 ? std::nan("") : std::log(x));
        else if (k == "1/x") settle(x == 0.0 ? std::nan("") : 1.0 / x);
        else if (k == "pi") settle(3.14159265358979323846);
        else return;
        fresh_ = true;
    }
};

} // namespace calculator
