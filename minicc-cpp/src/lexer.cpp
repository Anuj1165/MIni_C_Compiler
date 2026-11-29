#include "lexer.hpp"

#include <cctype>
#include <cstring>
#include <set>

#include "common.hpp"

namespace minicc {

static const std::set<std::string> kKeywords = {
    "int", "void", "if", "else", "while", "for", "return", "break", "continue", "print"};

std::vector<Token> tokenize(const std::string& s) {
    std::vector<Token> out;
    size_t i = 0;
    int line = 1, col = 1;
    const size_t n = s.size();

    auto adv = [&](size_t k) {
        for (size_t j = 0; j < k; ++j, ++i) {
            if (s[i] == '\n') { ++line; col = 1; } else { ++col; }
        }
    };

    while (i < n) {
        const char c = s[i];
        if (std::isspace(static_cast<unsigned char>(c))) { adv(1); continue; }
        if (c == '/' && i + 1 < n && s[i + 1] == '/') {            
            while (i < n && s[i] != '\n') adv(1);
            continue;
        }
        if (c == '/' && i + 1 < n && s[i + 1] == '*') {           
            const int sl = line, sc = col;
            adv(2);
            bool closed = false;
            while (i < n) {
                if (s[i] == '*' && i + 1 < n && s[i + 1] == '/') { adv(2); closed = true; break; }
                adv(1);
            }
            if (!closed) throw CompileError("unterminated block comment", sl, sc);
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t j = i;
            long long v = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(s[j]))) {
                v = v * 10 + (s[j] - '0');
                if (v > 2147483648LL) throw CompileError("integer literal too large", line, col);
                ++j;
            }
            out.push_back({Tok::Num, s.substr(i, j - i), line, col});
            adv(j - i);
            continue;
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            size_t j = i;
            while (j < n && (std::isalnum(static_cast<unsigned char>(s[j])) || s[j] == '_')) ++j;
            std::string word = s.substr(i, j - i);
            out.push_back({kKeywords.count(word) ? Tok::Kw : Tok::Id, word, line, col});
            adv(j - i);
            continue;
        }
        static const char* two[] = {"==", "!=", "<=", ">=", "&&", "||"};
        bool matched = false;
        for (const char* t : two) {
            if (s.compare(i, 2, t) == 0) {
                out.push_back({Tok::Op, t, line, col});
                adv(2);
                matched = true;
                break;
            }
        }
        if (matched) continue;
        if (std::strchr("+-*/%<>=!(){};,", c)) {
            out.push_back({Tok::Op, std::string(1, c), line, col});
            adv(1);
            continue;
        }
        throw CompileError(std::string("unexpected character '") + c + "'", line, col);
    }
    out.push_back({Tok::Eof, "", line, col});
    return out;
}

}  
