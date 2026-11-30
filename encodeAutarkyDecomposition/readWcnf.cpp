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
        std::cerr << "Verwendung: " << argv[0] << ".wcnf maxsatoutput \n";
        return 1;
    }
    
    std::ifstream wcnf (argv[1]);
    if (!wcnf) {
        std::cerr << "wcnf konnte nicht geöffnet werden\n";
		return 1;
    }
    std::ifstream maxsat (argv[2]);
    if (!maxsat) {
        std::cerr << "maxsat konnte nicht geöffnet werden\n";
		return 1;
    }

    std::vector<int> soft_literals;
    std::string line;
    while (std::getline(wcnf, line)) {
        if (line.empty() || line[0] != '1')
			continue;
        std::istringstream stream(line);
        int lit;
        stream.ignore(2); //skip weight("1") and " "
        while (stream >> lit && lit != 0) {
            soft_literals.push_back(lit);
        }
    }
    //for (int lit : soft_literals) {
    //    std::cout << lit << " ";
    //}
    //std::cout << "\n";
    std::string line_maxsat;
    std::unordered_set<int> assignment;
    while (std::getline(maxsat, line_maxsat)) {
		if (line_maxsat.empty() || line_maxsat[0] != 'v')
			continue;
		std::string rest = line_maxsat.substr(1);
		int lit;
		std::istringstream input(rest);
		while (input >> lit && lit != 0) {
			assignment.insert(lit);
		}
	}
    bool all_positive = true;
    for (int lit: soft_literals) {
        if (assignment.find(lit) == assignment.end()) {
            all_positive = false;
            break;
        }
    }
    if (all_positive) {
        std::cout << "true\n";
    } else {
        std::cout << "false\n";
    }
    return 0;
}