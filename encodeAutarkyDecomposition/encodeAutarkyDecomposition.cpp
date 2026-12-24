#include <vector>
#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <iostream>
#include <fstream>
#include <unordered_map>
const long long MAX_FILE_SIZE = 4LL * 1024 * 1024 * 1024; //stops at around 5gb

void write_hard_clause(std::ofstream &out, const std::vector<int> &clause, long long & written_clauses) {
    if (written_clauses % 100000 == 0) {
        out.flush();
        auto size = out.tellp();

        if (size >= MAX_FILE_SIZE) {
            throw std::runtime_error("Maximum file size reached!");
        }
    }
    out << "h";
    for (int lit: clause) {
        out << " " << lit;
    }
    out << " 0\n";
    written_clauses++;
}

void encode_hard_clauses (const std::vector<std::vector<int>> &clauses,
    const std::vector<int> &autarky, int num_buckets, std:: ofstream &out, int & num_var, long long &written_clauses) {
	std::vector<std::vector<int>> encoded_clauses;
    //literal to bucket sat variables
    std::vector<std::vector<int>> x(autarky.size(), std::vector<int>(num_buckets));
    for(size_t i =0;  i< autarky.size(); i++) {
        for (int j = 0; j< num_buckets; j++) {
            x[i][j] = num_var++;
        }
    }
    // nonempty buckets
    std::vector<int> b(num_buckets);
    for (int j = 0; j < num_buckets; j++) {
        b[j]= num_var++;
    }
    // lit at least in one bucket
    for (size_t i = 0; i < autarky.size(); i++) {
        std::vector<int> clause;
        for (int j = 0; j < num_buckets; j++) {
            clause.push_back(x[i][j]);
        }
        write_hard_clause(out, clause, written_clauses);
    }
    // lit in only one (at most one) bucket, sequential order
    for (size_t i = 0; i < autarky.size(); i++) {
        // s[j]: at least one of x[i][0] .. x[i][j] is true
        if (num_buckets > 1) {
            std::vector<int> s(num_buckets -1);
            for (int j = 0; j < num_buckets -1 ; j++) {
                s[j] = num_var++;
            } 
            write_hard_clause(out, {-x[i][0], s[0]}, written_clauses);
            for (int j = 1; j < num_buckets - 1; j++) {
                // x[i][j] -> s[j]
                write_hard_clause(out, {-x[i][j], s[j]}, written_clauses);
                // s[j-1] -> s[j]
                write_hard_clause(out, {-s[j - 1], s[j]}, written_clauses);
                // x[i][j] and s[j-1] cannot both be true
                write_hard_clause(out, {-x[i][j], -s[j - 1]}, written_clauses);
            }
            write_hard_clause(out, {-x[i][num_buckets - 1], -s[num_buckets - 2]}, written_clauses);
        }
    }
    
    for (int j =0; j < num_buckets; j++) {
        // x[i][j] -> b[j]
        for (size_t i = 0; i < autarky.size(); i++) {
            write_hard_clause(out, {-x[i][j], b[j]},written_clauses);
        }
    }
    // b[j] -> at least one x[i][j]
    for (int j = 0; j < num_buckets; j++) {
        std::vector<int> clause;
        clause.push_back(-b[j]);
        for (size_t i = 0; i < autarky.size(); i++) {
            clause.push_back(x[i][j]);
        }
        write_hard_clause(out, clause, written_clauses);
    }
    // nonempty buckets at beginning
    for (int j = 0; j < num_buckets -1; j++) {
        write_hard_clause(out, {-b[j+1], b[j]}, written_clauses);
    }

    // map autarky lits to indices
    std::unordered_map<int, int> autarky_index;
    for (size_t i=0; i < autarky.size(); i++) {
        autarky_index[autarky[i]] = i;
    }

    //every prefix must be an autarky
    for (const auto &c: clauses) {
        std::vector<int> satisfied;
        std::vector<int> falsified;
        //find autarky literals tha satisfy or falsify the clause
        for (auto l: c) {
            auto it = autarky_index.find(l);
            if (it != autarky_index.end()) {
                satisfied.push_back(it->second);
            }
            auto it_neg = autarky_index.find(-l);
            if (it_neg != autarky_index.end()) {
                falsified.push_back(it_neg->second);
            }
        }
        for (auto f:falsified) {
            for (int j = 0; j < num_buckets; j++) {
                std::vector<int> clause;
                clause.push_back(-x[f][j]);
                for (auto s:satisfied) {
                    for (int m = 0; m<= j; m++) {
                        clause.push_back(x[s][m]);
                    }
                }
            write_hard_clause(out, clause, written_clauses);
            }
        }
    }
}

struct InputData {
    std::vector<int> assignment;
    std::vector<int> cadical_autarkie;
    std::vector<std::vector<int>> clauses;
};

InputData read_input(const std::string& filename) {
    InputData data;

    // Prüfen, ob die Datei tatsächlich XZ-komprimiert ist.
    std::ifstream check(filename, std::ios::binary);
    if (!check)
        throw std::runtime_error("Datei konnte nicht geöffnet werden");

    unsigned char magic[6] = {};
    check.read(reinterpret_cast<char*>(magic), 6);

    bool compressed =
        check.gcount() == 6 &&
        magic[0] == 0xFD &&
        magic[1] == 0x37 &&
        magic[2] == 0x7A &&
        magic[3] == 0x58 &&
        magic[4] == 0x5A &&
        magic[5] == 0x00;

    check.close();

    FILE* pipe = nullptr;
    std::ifstream file;

    if (compressed) {
        std::string command = "xz -dc -- '" + filename + "'";
        pipe = popen(command.c_str(), "r");

        if (!pipe)
            throw std::runtime_error("Datei konnte nicht entpackt werden");
    } else {
        file.open(filename);

        if (!file)
            throw std::runtime_error("Datei konnte nicht geöffnet werden");
    }

    enum class State {
        Normal,
        ReadAssignment,
        ReadCadicalAutarkie
    };

    State state = State::Normal;
    std::vector<int> current_clause;

    // Verarbeitung einer einzelnen Zeile
    auto process_line = [&](const std::string& line) {
        std::istringstream iss(line);
        std::string first;

        if (!(iss >> first))
            return;

        if (first == "c") {
            std::string comment;
            std::getline(iss, comment);

            if (comment.find("starting point") != std::string::npos) {
                state = State::ReadAssignment;
                return;
            }

            if (comment.find("final autarky") != std::string::npos) {
                state = State::ReadCadicalAutarkie;
                return;
            }

            if (comment.find("end autarky") != std::string::npos) {
                state = State::Normal;
                return;
            }

            // Die Kommentarzeile nach dem Marker enthält die Literale.
            if (state == State::ReadAssignment ||
                state == State::ReadCadicalAutarkie) {

                std::istringstream literals(comment);
                int lit;

                while (literals >> lit) {
                    if (lit == 0)
                        continue;

                    if (state == State::ReadAssignment)
                        data.assignment.push_back(lit);
                    else
                        data.cadical_autarkie.push_back(lit);
                }

                state = State::Normal;
            }

            return;
        }

        // DIMACS-Kopfzeile überspringen
        if (first == "p")
            return;

        // Klauseln einlesen
        if (state == State::Normal) {
            std::istringstream literals(line);
            int lit;

            while (literals >> lit) {
                if (lit == 0) {
                    data.clauses.push_back(current_clause);
                    current_clause.clear();
                } else {
                    current_clause.push_back(lit);
                }
            }
        }
    };

    if (compressed) {
        char buffer[65536];
        std::string line;

        while (fgets(buffer, sizeof(buffer), pipe)) {
            line += buffer;

            // Lange Zeilen erst verarbeiten, wenn sie vollständig sind.
            if (!line.empty() && line.back() == '\n') {
                process_line(line);
                line.clear();
            }
        }

        if (!line.empty())
            process_line(line);

        int status = pclose(pipe);

        if (status != 0)
            throw std::runtime_error("Fehler beim Lesen der XZ-Datei");
    } else {
        std::string line;

        while (std::getline(file, line))
            process_line(line);
    }

    if (!current_clause.empty())
        data.clauses.push_back(current_clause);

    return data;
}

void encode_soft_clauses (const std::vector<int> &autarky, int num_buckets, std::ofstream &out, long long &written_clauses) {
    std::vector<std::vector<int>> soft_clauses;
    int first_bucket_var = autarky.size() * num_buckets + 1;
    for (int j = 0; j < num_buckets; j++){
        if (written_clauses % 100000 == 0) {
            out.flush();
            auto size = out.tellp();
            if (size >= MAX_FILE_SIZE) {
                throw std::runtime_error("Maximum file size reached!");
            }
        }
        out << "1 " << first_bucket_var +j << " 0\n";
        written_clauses++;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Verwendung: " << argv[0] << " <datei.cnf.xz> <'filename'> <number of buckets>\n";
        return 1;
    }
    InputData input = read_input(argv[1]); 
    std::string filename = argv[2];
    int num_buckets = std::stoi(argv[3]);
    int num_var = 1;
    long long written_clauses = 0;
    std::ofstream out(filename + ".wcnf");
    if (!out) {
        std::cerr << "Fehler beim Öffnen der Ausgabedatei\n";
        return 1;
    }
    try {
        encode_hard_clauses(input.clauses, input.cadical_autarkie, num_buckets, out, num_var, written_clauses);
        encode_soft_clauses(input.cadical_autarkie, num_buckets, out, written_clauses);
    } catch (const std::runtime_error &e) {
        std::cerr << e.what() << "\n";
        out.close();
        return 1;
    }
    if (!out) {
        std::cerr << "Fehler beim Öffnen der Ausgabedatei\n";
        return 1;
    }
    return 0;
}