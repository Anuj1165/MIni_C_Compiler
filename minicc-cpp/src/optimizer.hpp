
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ir.hpp"

namespace minicc {

extern const std::vector<std::string> kPassOrder;    
std::string passTitle(const std::string& pass);

int constantFolding(FuncIR& f);
int propagate(FuncIR& f);
int strengthReduction(FuncIR& f);
int deadCodeElimination(FuncIR& f);

struct OptReport {
    std::map<std::string, int> rewrites;       
    int rounds = 0;
    std::vector<std::string> funcOrder;
    std::map<std::string, size_t> sizeBefore, sizeAfter;
};

OptReport optimizeProgram(ProgramIR& prog, const std::set<std::string>& enabled = {});

}  
