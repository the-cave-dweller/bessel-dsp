// Reads the parameters that a Liveprog script declares and changes their
// values inside its code, with the rules of the mobile app.
#pragma once
#include <string>
#include <vector>

namespace script {

struct Param {
    std::string key;                    // variable name in the code
    bool hasDefault = false;
    double def = 0;
    double min = 0, max = 0, step = 0.1, value = 0;
    int digits = 2;                     // decimals written back
    std::string text;                   // label
    std::vector<std::string> options;   // not empty: a list, the value is the index
};

struct Info {
    std::vector<Param> params;
    std::string description;
    std::vector<std::string> tags;
};

Info parse(const std::string& code);
std::string setValue(const std::string& code, const Param& param, double value);

} // namespace script
