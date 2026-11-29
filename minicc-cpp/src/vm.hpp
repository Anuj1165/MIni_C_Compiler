#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "ir.hpp"

namespace minicc {

class VM {
public:
    explicit VM(const ProgramIR& prog, long long maxSteps = 50'000'000, int maxDepth = 5000,
                bool echo = false);
    int32_t run(const std::string& entry = "main");  

    std::vector<int32_t> output;  
    long long steps = 0;          

private:
    struct RInstr {               
        Op op = Op::Ret;
        int dest = -1;
        bool aConst = true, bConst = true;
        int32_t a = 0, b = 0;  
        int target = -1;         
        int nargs = 0;
    };
    struct RFunc {
        std::string name;
        int nparams = 0, nslots = 0;
        std::vector<RInstr> code;
    };
    std::vector<RFunc> funcs_;
    std::unordered_map<std::string, int> index_;
    long long maxSteps_;
    int maxDepth_;
    bool echo_;
};

} 
