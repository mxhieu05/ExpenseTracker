#include "ConsoleUI.h"
#include "ExpenseManager.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

void printUsage(std::ostream& out, const char* programName) {
    const std::string name = (programName != nullptr && programName[0] != '\0')
        ? programName
        : "ExpenseTracker";
    out << "Usage: " << name << " [csv_file_path]\n"
        << "  csv_file_path  Optional path to the CSV expense file "
        << "(default: data/expenses.csv)\n"
        << "  -h, --help     Show this help message and exit\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        std::filesystem::path storagePath = std::filesystem::path("data") / "expenses.csv";

        if (argc > 2) {
            std::cerr << "Error: Too many arguments.\n";
            printUsage(std::cerr, argc > 0 ? argv[0] : nullptr);
            return 1;
        }

        if (argc == 2) {
            const std::string arg = argv[1] != nullptr ? argv[1] : "";
            if (arg == "-h" || arg == "--help") {
                printUsage(std::cout, argv[0]);
                return 0;
            }
            if (arg.empty()) {
                std::cerr << "Error: CSV file path argument cannot be empty.\n";
                printUsage(std::cerr, argv[0]);
                return 1;
            }
            storagePath = std::filesystem::path(arg);
        }

        expense_tracker::ExpenseManager manager(storagePath);
        expense_tracker::ConsoleUI ui(manager, std::cin, std::cout);
        return ui.run() ? 0 : 1;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Fatal error: An unexpected exception occurred.\n";
        return 1;
    }
}
