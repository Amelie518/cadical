#include <vector>
#include <sstream>
#include <string>
#include <iostream>
#include <fstream>
#include <unordered_set>
#include <algorithm>
#include <queue>
#include <stack>
#include <stdexcept>
#include <unordered_map>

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

int get_max_var(const InputData& input) {
    int max_var = 0;

    for (int lit : input.cadical_autarkie) {
        max_var = std::max(max_var, std::abs(lit));
    }

    for (const auto& clause : input.clauses) {
        for (int lit : clause) {
            max_var = std::max(max_var, std::abs(lit));
        }
    }

    return max_var;
}


std::vector<int> create_autarky_values(const InputData& input) {
    int max_var = get_max_var(input);

    std::vector<int> autarky_val(max_var + 1, 0);

    for (int lit : input.cadical_autarkie) {
        int var = std::abs(lit);

        if (autarky_val[var] != 0) {
            throw std::runtime_error(
                "Variable kommt mehrfach in der Autarkie vor"
            );
        }

        if (lit > 0) {
            autarky_val[var] = 1;
        } else {
            autarky_val[var] = -1;
        }
    }

    return autarky_val;
}

int literal_status(int lit, const std::vector<int>& autarky_val) {
    int value = autarky_val[std::abs(lit)];
    if (lit < 0) {
        value = -value;
    }
    return value;
}

class UnionFind {
private:
    std::vector<int> parent;
    std::vector<int> rank;

public:
    UnionFind(int max_var) {
        parent.resize(max_var + 1);
        rank.resize(max_var + 1, 0);

        for (int i = 0; i <= max_var; i++) {
            parent[i] = i;
        }
    }

    int find(int x) {
        if (parent[x] != x) {
            parent[x] = find(parent[x]);
        }

        return parent[x];
    }

    void unite(int a, int b) {
        a = find(a);
        b = find(b);

        if (a == b) {
            return;
        }

        if (rank[a] < rank[b]) {
            parent[a] = b;
        } else if (rank[a] > rank[b]) {
            parent[b] = a;
        } else {
            parent[b] = a;
            rank[a]++;
        }
    }
};

int algo1(const InputData& input) {
    int max_var = get_max_var(input);

    UnionFind uf(max_var);

    std::vector<int> autarky_val =
        create_autarky_values(input);

    // Alle Autarkievariablen verbinden,
    // die gemeinsam in einer Klausel vorkommen.
    for (const auto& clause : input.clauses) {
        int first_var = 0;

        for (int lit : clause) {
            if (literal_status(lit, autarky_val) != 0) {
                int var = std::abs(lit);

                if (first_var == 0) {
                    first_var = var;
                } else {
                    uf.unite(first_var, var);
                }
            }
        }
    }

    // Autarkieliterale anhand ihrer Wurzel gruppieren.
    std::unordered_map<int, std::vector<int>> partitions;

    for (int lit : input.cadical_autarkie) {
        int root = uf.find(std::abs(lit));
        partitions[root].push_back(lit);
    }

    // Ergebnis in einen Vektor umwandeln.
    std::vector<std::vector<int>> result;

    for (const auto& p : partitions) {
        result.push_back(p.second);
    }

    return partitions.size();
}

int algo2(const InputData& input) {
    int max_var = get_max_var(input);

    UnionFind uf(max_var);

    std::vector<int> autarky_val =
        create_autarky_values(input);

    // Zuerst Union-Find wie bei Algo 1 aufbauen.
    for (const auto& clause : input.clauses) {
        int first_var = 0;

        for (int lit : clause) {
            if (literal_status(lit, autarky_val) != 0) {
                int var = std::abs(lit);

                if (first_var == 0) {
                    first_var = var;
                } else {
                    uf.unite(first_var, var);
                }
            }
        }
    }

    // Ausgewählte Witness-Literale speichern.
    std::unordered_set<int> marked;
    std::vector<int> analyzed;

    for (const auto& clause : input.clauses) {
        int chosen = 0;
        bool covered = false;

        for (int lit : clause) {

            // Klausel enthält bereits ein ausgewähltes Witness.
            if (marked.count(lit)) {
                covered = true;
                break;
            }

            // Erstes erfüllendes Autarkie-Literal auswählen.
            if (literal_status(lit, autarky_val) > 0
                && chosen == 0) {
                chosen = lit;
            }
        }

        if (!covered && chosen != 0) {
            analyzed.push_back(chosen);
            marked.insert(chosen);
        }
    }

    // Ausgewählte Literale anhand der Union-Find-Wurzeln gruppieren.
    std::unordered_map<int, std::vector<int>> selected_partitions;

    for (int lit : analyzed) {
        int root = uf.find(std::abs(lit));
        selected_partitions[root].push_back(lit);
    }

    std::vector<std::vector<int>> result;

    for (const auto& p : selected_partitions) {
        result.push_back(p.second);
    }

    return selected_partitions.size();
}

class Tarjan {
private:
    const std::vector<std::vector<int>>& graph;

    std::vector<int> index;
    std::vector<int> lowlink;
    std::vector<bool> on_stack;
    std::stack<int> st;

    int current_index = 0;

public:
    std::vector<std::vector<int>> components;

    Tarjan(
        const std::vector<std::vector<int>>& graph,
        int max_var
    ) : graph(graph) {
        index.resize(max_var + 1, -1);
        lowlink.resize(max_var + 1, -1);
        on_stack.resize(max_var + 1, false);
    }

    void dfs(int v) {
        index[v] = current_index;
        lowlink[v] = current_index;
        current_index++;

        st.push(v);
        on_stack[v] = true;

        for (int w : graph[v]) {
            if (index[w] == -1) {
                dfs(w);
                lowlink[v] = std::min(lowlink[v], lowlink[w]);
            } else if (on_stack[w]) {
                lowlink[v] = std::min(lowlink[v], index[w]);
            }
        }

        // Neue SCC gefunden.
        if (lowlink[v] == index[v]) {
            std::vector<int> component;

            while (true) {
                int w = st.top();
                st.pop();

                on_stack[w] = false;
                component.push_back(w);

                if (w == v) {
                    break;
                }
            }

            components.push_back(component);
        }
    }

    void run(const std::vector<int>& active) {
        for (int v : active) {
            if (index[v] == -1) {
                dfs(v);
            }
        }
    }
};

int algo3(const InputData& input) {
    int max_var = get_max_var(input);

    std::vector<int> autarky_val =
        create_autarky_values(input);

    // Alle Variablen der Autarkie.
    std::vector<int> active;

    for (int lit : input.cadical_autarkie) {
        active.push_back(std::abs(lit));
    }

    // Graph aufbauen.
    std::vector<std::vector<int>> graph(max_var + 1);

    for (const auto& clause : input.clauses) {
        int sat_var = 0;
        std::vector<int> falsified_vars;

        for (int lit : clause) {
            int status = literal_status(lit, autarky_val);
            int var = std::abs(lit);

            if (status > 0) {
                // Erstes erfüllendes Literal auswählen.
                if (sat_var == 0) {
                    sat_var = var;
                }
            } else if (status < 0) {
                // Falsifizierende Autarkievariable speichern.
                falsified_vars.push_back(var);
            }
        }

        // Abhängigkeiten als Kanten eintragen.
        if (sat_var != 0 && !falsified_vars.empty()) {
            for (int false_var : falsified_vars) {
                graph[sat_var].push_back(false_var);
            }
        }
    }

    // Doppelte Kanten entfernen.
    for (auto& edges : graph) {
        std::sort(edges.begin(), edges.end());

        edges.erase(
            std::unique(edges.begin(), edges.end()),
            edges.end()
        );
    }

    // SCCs mit Tarjan berechnen.
    Tarjan tarjan(graph, max_var);
    tarjan.run(active);

    // Jeder Variable ihre SCC-ID zuordnen.
    std::vector<int> component_id(max_var + 1, -1);

    for (size_t i = 0; i < tarjan.components.size(); i++) {
        for (int v : tarjan.components[i]) {
            component_id[v] = i;
        }
    }

    // Graph der SCCs aufbauen.
    std::vector<std::vector<int>> scc_graph(
        tarjan.components.size()
    );

    std::vector<int> indegree(
        tarjan.components.size(), 0
    );

    for (int u : active) {
        for (int v : graph[u]) {
            int cu = component_id[u];
            int cv = component_id[v];

            if (cu != cv) {
                scc_graph[cu].push_back(cv);
            }
        }
    }

    // Doppelte Kanten im SCC-Graph entfernen.
    for (auto& edges : scc_graph) {
        std::sort(edges.begin(), edges.end());

        edges.erase(
            std::unique(edges.begin(), edges.end()),
            edges.end()
        );

        for (int v : edges) {
            indegree[v]++;
        }
    }

    // Topologische Sortierung mit Kahn.
    std::queue<int> queue;

    for (size_t i = 0; i < tarjan.components.size(); i++) {
        if (indegree[i] == 0) {
            queue.push(i);
        }
    }

    // Autarkieliterale nach SCC gruppieren.
    std::vector<std::vector<int>> result;

    while (!queue.empty()) {
        int u = queue.front();
        queue.pop();

        std::vector<int> partition;

        for (int lit : input.cadical_autarkie) {
            if (component_id[std::abs(lit)] == u) {
                partition.push_back(lit);
            }
        }

        result.push_back(partition);

        for (int v : scc_graph[u]) {
            indegree[v]--;

            if (indegree[v] == 0) {
                queue.push(v);
            }
        }
    }

    return result.size();
}
std::vector<int> get_scc_order(
    const std::vector<std::vector<int>>& graph,
    const std::vector<int>& active,
    int max_var,
    std::vector<int>& component_id
) {
    Tarjan tarjan(graph, max_var);
    tarjan.run(active);

    component_id.resize(max_var + 1, -1);

    for (size_t i = 0; i < tarjan.components.size(); i++) {
        for (int v : tarjan.components[i]) {
            component_id[v] = i;
        }
    }

    std::vector<std::vector<int>> scc_graph(
        tarjan.components.size()
    );

    std::vector<int> indegree(
        tarjan.components.size(), 0
    );

    for (int u : active) {
        for (int v : graph[u]) {
            int cu = component_id[u];
            int cv = component_id[v];

            if (cu != cv) {
                scc_graph[cu].push_back(cv);
            }
        }
    }

    for (auto& edges : scc_graph) {
        std::sort(edges.begin(), edges.end());
        edges.erase(
            std::unique(edges.begin(), edges.end()),
            edges.end()
        );

        for (int v : edges) {
            indegree[v]++;
        }
    }

    std::queue<int> q;

    for (size_t i = 0; i < indegree.size(); i++) {
        if (indegree[i] == 0) {
            q.push(i);
        }
    }

    std::vector<int> order(
        tarjan.components.size(), -1
    );

    int current_order = 0;

    while (!q.empty()) {
        int u = q.front();
        q.pop();

        order[u] = current_order++;

        for (int v : scc_graph[u]) {
            indegree[v]--;

            if (indegree[v] == 0) {
                q.push(v);
            }
        }
    }

    return order;
}
int algo4_to_6(
    const InputData& input,
    int algo
) {
    int max_var = get_max_var(input);

    std::vector<int> autarky_val =
        create_autarky_values(input);

    std::vector<int> active;

    for (int lit : input.cadical_autarkie) {
        active.push_back(std::abs(lit));
    }

    // Positive und negative Vorkommen zählen.
    std::vector<int> positive_occ(max_var + 1, 0);
    std::vector<int> negative_occ(max_var + 1, 0);

    for (const auto& clause : input.clauses) {
        for (int lit : clause) {
            if (lit > 0) {
                positive_occ[lit]++;
            } else {
                negative_occ[-lit]++;
            }
        }
    }

    std::vector<std::vector<int>> graph(max_var + 1);

    // Graph aufbauen.
    for (const auto& clause : input.clauses) {
        int sat_var = 0;
        int best_score = -1;

        std::vector<int> falsified_vars;

        for (int lit : clause) {
            int status = literal_status(lit, autarky_val);
            int var = std::abs(lit);

            if (status > 0) {
                int score = 0;

                if (algo == 4) {
                    // Algo 4: erstes erfüllendes Literal.
                    score = 0;
                }

                if (algo == 5) {
                    // Algo 5: häufigstes Vorkommen
                    // des erfüllenden Literals.
                    if (lit > 0) {
                        score = positive_occ[var];
                    } else {
                        score = negative_occ[var];
                    }
                }

                if (algo == 6) {
                    // Algo 6: Verhältnis positiver
                    // und negativer Vorkommen.
                    int pos = positive_occ[var];
                    int neg = negative_occ[var];

                    score = pos + neg == 0
                        ? 0
                        : (pos * 1000) / (pos + neg);
                }

                if (sat_var == 0 || score > best_score) {
                    sat_var = var;
                    best_score = score;
                }
            }

            if (status < 0) {
                falsified_vars.push_back(var);
            }
        }

        if (sat_var != 0) {
            for (int false_var : falsified_vars) {
                graph[sat_var].push_back(false_var);
            }
        }
    }

    // Doppelte Kanten entfernen.
    for (auto& edges : graph) {
        std::sort(edges.begin(), edges.end());
        edges.erase(
            std::unique(edges.begin(), edges.end()),
            edges.end()
        );
    }

    // SCCs berechnen und topologisch ordnen.
    std::vector<int> component_id;

    std::vector<int> order = get_scc_order(
        graph,
        active,
        max_var,
        component_id
    );

    // Ordnung jeder Autarkievariablen bestimmen.
    std::vector<int> order_of_var(max_var + 1, -1);

    for (int var : active) {
        int component = component_id[var];

        if (component != -1) {
            order_of_var[var] = order[component];
        }
    }

    // Partitionen anhand der Ordnung zählen.
    std::unordered_set<int> partition_orders;

    for (const auto& clause : input.clauses) {
        int best_order = -1;

        for (int lit : clause) {
            if (literal_status(lit, autarky_val) > 0) {
                int var = std::abs(lit);
                int current_order = order_of_var[var];

                if (current_order != -1 &&
                    (best_order == -1 ||
                     current_order < best_order)) {
                    best_order = current_order;
                }
            }
        }

        if (best_order != -1) {
            partition_orders.insert(best_order);
        }
    }

    return static_cast<int>(partition_orders.size());
}
int algo4(const InputData& input) {return algo4_to_6(input, 4); }
int algo5(const InputData& input) {return algo4_to_6(input, 5);}
int algo6(const InputData& input) {return algo4_to_6(input, 6);}

int main(int argc, char* argv[]) {
    InputData input = read_input(argv[1]); 
    std::cout << input.cadical_autarkie.size() << std::endl;
    // std::cout << "Algo 1: " << algo1(input) << " Partitionen\n";
    // std::cout << "Algo 2: " << algo2(input) << " Partitionen\n";
    // std::cout << "Algo 3: " << algo3(input) << " Partitionen\n";
    // std::cout << "Algo 4: " << algo4(input) << " Partitionen\n";
    // std::cout << "Algo 5: " << algo5(input) << " Partitionen\n";
    // std::cout << "Algo 6: " << algo6(input) << " Partitionen\n";
    return 0;
}