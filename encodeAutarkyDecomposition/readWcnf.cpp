#include <vector>
#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>


int main (int argc, char *argv[]) {
    if (argc < 3) {
        std::cerr << "Verwendung: " << argv[0] << "k maxsatoutput \n";
        return 1;
    }
    
    int k = std::stoi(argv[1]);

    std::ifstream maxsat (argv[2]);
    if (!maxsat) {
        std::cerr << "maxsat konnte nicht geöffnet werden\n";
		return 1;
    }

    std::string line;
    int best_value = -1;
    bool optimum_found = false;
    std::unordered_set<int> assignment;
    while (std::getline(maxsat, line)) {
		std::istringstream input(line);
        std::string first;
        input >> first;
        if (first == "o") {
            input >> best_value;
        }
        if (first == "s" && line.find("OPTIMUM FOUND") != std::string::npos) {
            optimum_found = true;
        }
        //aperture
        if (line.find("LSU finished with optimal value:") != std::string::npos) {
            optimum_found = true;
        }
	}
    
    if (best_value == -1) {
        std::cout << "no value found\n";
        return 1;
    }
    if (optimum_found) {
        std::cout << "o " << k - best_value << "\n";
    }
    else {
        std::cout << "b " << k - best_value << "\n";
    }
    return 0;
}