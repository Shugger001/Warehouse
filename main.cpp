#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <stack>

struct Position {
    int row = 0;
    int col = 0;

    bool operator==(const Position& other) const {
        return row == other.row && col == other.col;
    }
};

struct Frame {
    Position location;
    std::size_t nextDirection = 0;
};

class Maze {
public:
    explicit Maze(std::vector<std::string> rows) : rows_(std::move(rows)) {
        if (rows_.empty()) {
            throw std::runtime_error("The map is empty.");
        }

        const std::size_t width = rows_.front().size();
        if (width == 0) {
            throw std::runtime_error("The map has an empty row.");
        }

        int startCount = 0;
        int goalCount = 0;
        for (std::size_t row = 0; row < rows_.size(); ++row) {
            if (rows_[row].size() != width) {
                throw std::runtime_error("Every map row must have the same width.");
            }
            for (std::size_t col = 0; col < width; ++col) {
                const char tile = rows_[row][col];
                if (tile == 'S') {
                    start_ = {static_cast<int>(row), static_cast<int>(col)};
                    ++startCount;
                } else if (tile == 'G') {
                    goal_ = {static_cast<int>(row), static_cast<int>(col)};
                    ++goalCount;
                } else if (tile != '#' && tile != '.') {
                    throw std::runtime_error(
                        "Unknown map character '" + std::string(1, tile) +
                        "'. Use only #, ., S, and G.");
                }
            }
        }

        if (startCount != 1 || goalCount != 1) {
            throw std::runtime_error("The map must contain exactly one S and one G.");
        }
    }

    static Maze fromFile(const std::string& filename) {
        std::ifstream file(filename);
        if (!file) {
            throw std::runtime_error("Could not open map file: " + filename);
        }

        std::vector<std::string> rows;
        std::string line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!line.empty()) {
                rows.push_back(line);
            }
        }
        return Maze(std::move(rows));
    }

    int height() const { return static_cast<int>(rows_.size()); }
    int width() const { return static_cast<int>(rows_.front().size()); }
    Position start() const { return start_; }
    Position goal() const { return goal_; }
    char tileAt(Position p) const { return rows_[p.row][p.col]; }

    bool contains(Position p) const {
        return p.row >= 0 && p.row < height() && p.col >= 0 && p.col < width();
    }

    bool isOpen(Position p) const {
        return contains(p) && tileAt(p) != '#';
    }

    const std::vector<std::string>& rows() const { return rows_; }

private:
    std::vector<std::string> rows_;
    Position start_;
    Position goal_;
};

class WarehouseBot {
public:
    enum class Status { Exploring, Found, NoRoute };

    explicit WarehouseBot(Maze maze) : maze_(std::move(maze)) {
        reset();
    }

    std::string step() {
        if (status_ == Status::Found) {
            return "Destination already reached. Use reset to explore again.";
        }
        if (status_ == Status::NoRoute) {
            return "No route exists on this map. Use reset to try again.";
        }

        ++decisions_;
        Frame& current = frames_.top();
        if (current.location == maze_.goal()) {
            status_ = Status::Found;
            return "Destination reached.";
        }

        if (current.nextDirection == directions_.size()) {
            const Position deadEnd = current.location;
            frames_.pop();
            if (frames_.empty()) {
                status_ = Status::NoRoute;
                return "All reachable aisles explored. Pop the start frame; no route to the destination.";
            }
            ++backtracks_;
            return "Dead end at " + format(deadEnd) + "; pop it and backtrack to " +
                   format(frames_.top().location) + ".";
        }

        const std::size_t directionIndex = current.nextDirection++;
        const Position from = current.location;
        const Position next{
            from.row + directions_[directionIndex].rowDelta,
            from.col + directions_[directionIndex].colDelta};
        const std::string& directionName = directions_[directionIndex].name;

        if (!maze_.contains(next)) {
            ++blockedChecks_;
            return directionName + " from " + format(from) + " reaches the map boundary.";
        }
        if (!maze_.isOpen(next)) {
            ++blockedChecks_;
            return directionName + " from " + format(from) + " is blocked by a shelf/wall.";
        }
        if (visited_[next.row][next.col]) {
            ++visitedChecks_;
            return directionName + " from " + format(from) + " leads to an already explored aisle.";
        }

        visited_[next.row][next.col] = true;
        ++locationsExplored_;
        frames_.push({next, 0});
        peakDepth_ = std::max(peakDepth_, frames_.size());

        if (next == maze_.goal()) {
            status_ = Status::Found;
            return "Explore " + directionName + " to " + format(next) +
                   "; push it onto the stack. Destination found!";
        }
        return "Explore " + directionName + " to " + format(next) +
               "; push it onto the stack.";
    }

    void reset() {
        frames_ = std::stack<Frame>();
        visited_.assign(maze_.height(), std::vector<bool>(maze_.width(), false));
        frames_.push({maze_.start(), 0});
        visited_[maze_.start().row][maze_.start().col] = true;
        status_ = Status::Exploring;
        decisions_ = 0;
        locationsExplored_ = 1;
        backtracks_ = 0;
        blockedChecks_ = 0;
        visitedChecks_ = 0;
        peakDepth_ = 1;
    }

    void printMap(std::ostream& out) const {
        std::vector<std::vector<bool>> onRoute(maze_.height(),
                                               std::vector<bool>(maze_.width(), false));
        std::stack<Frame> copy = frames_;
        while (!copy.empty()) {
            const Position p = copy.top().location;
            onRoute[p.row][p.col] = true;
            copy.pop();
        }

        const Position current = frames_.empty() ? Position{-1, -1} : frames_.top().location;
        out << "\nWarehouse map  (# shelf/wall, . aisle, + explored, * current route, @ robot)\n";
        for (int row = 0; row < maze_.height(); ++row) {
            for (int col = 0; col < maze_.width(); ++col) {
                const Position p{row, col};
                char display = maze_.tileAt(p);
                if (p == current) {
                    display = '@';
                } else if (p == maze_.start()) {
                    display = 'S';
                } else if (p == maze_.goal()) {
                    display = 'G';
                } else if (onRoute[row][col]) {
                    display = '*';
                } else if (visited_[row][col]) {
                    display = '+';
                }
                out << display;
            }
            out << '\n';
        }
        out << '\n';
    }

    void printStack(std::ostream& out) const {
        if (frames_.empty()) {
            out << "Exploration stack: empty\n";
            return;
        }
        out << "Exploration stack (top first):\n";
        std::stack<Frame> copy = frames_;
        std::size_t depth = frames_.size();
        while (!copy.empty()) {
            const Frame& frame = copy.top();
            out << "  " << std::setw(2) << depth-- << ". " << format(frame.location)
                << "  next direction: " << nextDirectionName(frame.nextDirection) << '\n';
            copy.pop();
        }
    }

    void printRoute(std::ostream& out) const {
        if (frames_.empty()) {
            out << "Current route: empty (the robot has backtracked to the start).\n";
            return;
        }
        std::stack<Frame> copy = frames_;
        std::vector<Position> route;
        while (!copy.empty()) {
            route.push_back(copy.top().location);
            copy.pop();
        }
        std::reverse(route.begin(), route.end());
        out << "Current route (start to robot): ";
        for (std::size_t i = 0; i < route.size(); ++i) {
            if (i > 0) out << " -> ";
            out << format(route[i]);
        }
        out << '\n';
    }

    void printStats(std::ostream& out) const {
        out << "Status: " << statusName() << '\n'
            << "Decision steps: " << decisions_ << '\n'
            << "Unique aisle cells explored: " << locationsExplored_ << '\n'
            << "Backtracks: " << backtracks_ << '\n'
            << "Blocked/visited directions checked: "
            << (blockedChecks_ + visitedChecks_) << '\n'
            << "Current stack depth: " << frames_.size() << '\n'
            << "Maximum stack depth: " << peakDepth_ << '\n';
    }

    bool exploring() const { return status_ == Status::Exploring; }

private:
    struct Direction {
        const char* name;
        int rowDelta;
        int colDelta;
    };

    inline static constexpr std::array<Direction, 4> directions_{{
        {"north", -1, 0}, {"east", 0, 1}, {"south", 1, 0}, {"west", 0, -1}}};

    static std::string format(Position p) {
        return "(" + std::to_string(p.row + 1) + "," + std::to_string(p.col + 1) + ")";
    }

    static std::string nextDirectionName(std::size_t index) {
        if (index >= directions_.size()) return "backtrack next";
        return directions_[index].name;
    }

    std::string statusName() const {
        switch (status_) {
            case Status::Exploring: return "exploring";
            case Status::Found: return "destination found";
            case Status::NoRoute: return "no route";
        }
        return "unknown";
    }

    Maze maze_;
    std::stack<Frame> frames_;
    std::vector<std::vector<bool>> visited_;
    Status status_ = Status::Exploring;
    std::size_t decisions_ = 0;
    std::size_t locationsExplored_ = 0;
    std::size_t backtracks_ = 0;
    std::size_t blockedChecks_ = 0;
    std::size_t visitedChecks_ = 0;
    std::size_t peakDepth_ = 0;
};

std::vector<std::string> defaultMap() {
    return {
        "############",
        "#S...#.....#",
        "#.#..#.#.#G#",
        "#.#...##...#",
        "#...##...#.#",
        "###....#...#",
        "#..........#",
        "############"};
}

std::string trim(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(),
                                        [](unsigned char c) { return std::isspace(c); });
    if (first == value.end()) return {};
    const auto last = std::find_if_not(value.rbegin(), value.rend(),
                                       [](unsigned char c) { return std::isspace(c); }).base();
    return std::string(first, last);
}

void printHelp() {
    std::cout << "Commands:\n"
              << "  step (s)       Explore one direction or backtrack once\n"
              << "  run [limit]    Keep exploring until done (default limit: 10000 steps)\n"
              << "  show           Display the warehouse map\n"
              << "  stack          Show the stack of active exploration frames\n"
              << "  path           Show the current route from start to robot\n"
              << "  stats          Show exploration and stack statistics\n"
              << "  reset          Restart on the current map\n"
              << "  load <file>    Load a different map file\n"
              << "  help           Show these commands\n"
              << "  quit           Exit WarehouseBot\n";
}

void printWelcome() {
    std::cout << "WarehouseBot | Stack-based warehouse exploration\n"
              << "The robot uses depth-first search: push a new aisle onto the stack;\n"
              << "when a location has no unexplored directions, pop it and backtrack.\n"
              << "This demonstrates exploration, not shortest-route planning.\n\n";
}

void runExploration(WarehouseBot& bot, std::size_t limit) {
    std::size_t steps = 0;
    while (bot.exploring() && steps < limit) {
        ++steps;
        std::cout << "Step " << steps << ": " << bot.step() << '\n';
    }
    if (bot.exploring()) {
        std::cout << "Stopped at the step limit. Use run again to continue.\n";
    }
}

int main(int argc, char* argv[]) {
    try {
        std::unique_ptr<WarehouseBot> bot;
        std::string mapFilename;
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--help" || argument == "-h") {
                std::cout << "Usage: warehousebot [--map FILE]\n";
                return 0;
            }
            if (argument == "--map" && i + 1 < argc) {
                mapFilename = argv[++i];
                continue;
            }
            throw std::runtime_error("Unknown or incomplete option: " + argument);
        }

        Maze maze = mapFilename.empty()
                        ? Maze(defaultMap())
                        : Maze::fromFile(mapFilename);
        bot = std::make_unique<WarehouseBot>(std::move(maze));

        printWelcome();
        bot->printMap(std::cout);
        printHelp();

        std::string line;
        while (std::cout << "\nwarehousebot> " && std::getline(std::cin, line)) {
            line = trim(line);
            if (line.empty()) continue;

            std::istringstream input(line);
            std::string command;
            input >> command;

            if (command == "quit" || command == "exit" || command == "q") {
                std::cout << "Goodbye.\n";
                break;
            } else if (command == "help" || command == "?") {
                printHelp();
            } else if (command == "step" || command == "s") {
                std::cout << bot->step() << '\n';
                bot->printMap(std::cout);
            } else if (command == "run") {
                std::size_t limit = 10000;
                std::string limitText;
                if (input >> limitText) {
                    std::size_t consumed = 0;
                    const unsigned long long parsed = std::stoull(limitText, &consumed);
                    if (consumed != limitText.size() || parsed == 0) {
                        std::cout << "Step limit must be a positive integer.\n";
                        continue;
                    }
                    limit = static_cast<std::size_t>(parsed);
                }
                runExploration(*bot, limit);
                bot->printMap(std::cout);
                bot->printStats(std::cout);
            } else if (command == "show" || command == "map") {
                bot->printMap(std::cout);
            } else if (command == "stack") {
                bot->printStack(std::cout);
            } else if (command == "path") {
                bot->printRoute(std::cout);
            } else if (command == "stats") {
                bot->printStats(std::cout);
            } else if (command == "reset") {
                bot->reset();
                std::cout << "Robot reset to the start.\n";
                bot->printMap(std::cout);
            } else if (command == "load") {
                std::string filename;
                std::getline(input, filename);
                filename = trim(filename);
                if (filename.size() >= 2 && filename.front() == '"' && filename.back() == '"') {
                    filename = filename.substr(1, filename.size() - 2);
                }
                if (filename.empty()) {
                    std::cout << "Usage: load <map-file>\n";
                    continue;
                }
                try {
                    *bot = WarehouseBot(Maze::fromFile(filename));
                    std::cout << "Loaded map: " << filename << '\n';
                    bot->printMap(std::cout);
                } catch (const std::exception& error) {
                    std::cout << "Could not load map: " << error.what() << '\n';
                }
            } else {
                std::cout << "Unknown command. Type help to see the command list.\n";
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "WarehouseBot: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
