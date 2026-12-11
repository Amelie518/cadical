#include <vector>
#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <iostream>
#include <fstream>
#include <map>
#include <filesystem>
#include <unordered_set>


int main (int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Verwendung: " << argv[0] << "directory with log with autarky analysing on \n";
        return 1;
    }
    
    std::string folder (argv[1]);
	std::map<int, int> number_of_problems_to_autarkies;
    for (auto &entry: std::filesystem::directory_iterator(folder)) {
        if (!entry.is_regular_file())
			continue;
		std::string filename = entry.path().filename().string();
		//skip .err
		if (filename.size() >= 4 && filename.substr(filename.size() - 4) == ".err")
            continue;
		std::ifstream file(entry.path());
		if (!file) {
			std::cerr << "file konnte nicht geöffnet werden\n";
			continue;
		}
		std::string line;
		int max_autarky_number = 0;
		bool found_satisfiable = false; // only then its in the correct format
		while (std::getline(file, line)) {
			if (line == "s SATISFIABLE")
        		found_satisfiable = true;
			if (line.empty() || line[0] != 'c')
				continue;
			if (line.find("c Autarky number ") != 0)
				continue;
			std::istringstream stream(line);
			std::string first_word;
			std::string second_word;
			std::string third_word;
			std::string autarky_number;
			// read four first words
			stream >> first_word;
			stream >> second_word;
			stream >> third_word;
			stream >> autarky_number;
			// remove :
			autarky_number.pop_back();
			max_autarky_number = std::stoi(autarky_number);
		}
		if (found_satisfiable) 
			number_of_problems_to_autarkies[max_autarky_number]++; //autarky_number, number of files
    }
	std::ofstream output("distribution.csv");
	output << "Autarkies,Files\n";
	for (const auto &entry : number_of_problems_to_autarkies) {
		output << entry.first << "," << entry.second << "\n";
	}
	output.close();
    return 0;
}