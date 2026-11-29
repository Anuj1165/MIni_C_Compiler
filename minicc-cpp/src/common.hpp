
#pragma once
#include <stdexcept>
#include <string>

namespace minicc {

struct CompileError : std::runtime_error {
    int line, col;
    explicit CompileError(const std::string& msg, int line_ = 0, int col_ = 0)
        : std::runtime_error(format(msg, line_, col_)), line(line_), col(col_) {}

private:
    static std::string format(const std::string& msg, int line, int col) {
        if (line <= 0) return msg;
        std::string loc = "line " + std::to_string(line);
        if (col > 0) loc += ", col " + std::to_string(col);
        return loc + ": " + msg;
    }
};

struct VMError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

}  
