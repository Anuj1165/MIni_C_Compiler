#pragma once
#include <string>
#include <vector>

namespace minicc {

enum class Tok { Num, Id, Kw, Op, Eof };

struct Token {
    Tok kind;
    std::string text;
    int line, col;
};

std::vector<Token> tokenize(const std::string& src);

}  
