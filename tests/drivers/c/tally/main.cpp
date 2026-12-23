// Sample C++ program for the workflow tests (#55): calls the C library; exits 5 when an argument is not a number.
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "tally.h"

int main(int argc, char** argv) {
    try {
        std::vector<int> values;
        for (int index = 1; index < argc; ++index) {
            values.push_back(std::stoi(argv[index]));
        }
        std::cout << "C++ total " << tally_total(values.data(), static_cast<int>(values.size())) << '\n';
        return 0;
    } catch (const std::exception&) {
        std::cerr << "not a number\n";
        return 5;
    }
}
