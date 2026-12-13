#include "student_projects.hpp"

int main(int argc, char* argv[]) {
    try {
        std::filesystem::path path = "projects.db";
        int first = 1;
        if (argc > 1 && std::string(argv[1]) == "--file") {
            if (argc < 4 || std::string(argv[2]).empty()) {
                throw std::invalid_argument("--file requires a path and a command");
            }
            path = argv[2];
            first = 3;
        }
        const std::vector<std::string> args(argv + first, argv + argc);
        if (args.empty() ||
            (args.size() == 1 && (args.front() == "help" || args.front() == "--help"))) {
            student_projects::print_help();
            return 0;
        }
        student_projects::run(path, args);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
