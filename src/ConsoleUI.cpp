#include "ConsoleUI.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <string>
#include <vector>

namespace expense_tracker {

namespace {

std::string padRight(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text;
    }
    return text + std::string(width - text.size(), ' ');
}

std::string padLeft(const std::string& text, std::size_t width) {
    if (text.size() >= width) {
        return text;
    }
    return std::string(width - text.size(), ' ') + text;
}

} // namespace

ConsoleUI::ConsoleUI(ExpenseManager& manager, std::istream& in, std::ostream& out)
    : manager_(manager), in_(in), out_(out) {}

bool ConsoleUI::run() {
    const LoadResult loadResult = manager_.loadFromStorage();
    printStartupStatus(loadResult);
    if (!loadResult.success) {
        return false;
    }

    while (true) {
        printMenu();

        std::string line;
        if (!readLine(line)) {
            out_ << "\nInput ended. Exiting Expense Tracker.\n";
            return true;
        }

        int choice = 0;
        if (!ExpenseManager::parsePositiveId(line, choice) || choice < 1 || choice > 6) {
            out_ << "Invalid choice. Please enter a number from 1 to 6.\n";
            continue;
        }

        if (loadResult.isPartial() && (choice == 1 || choice == 5)) {
            out_ << "Changes are unavailable while storage is read-only.\n";
            continue;
        }

        switch (choice) {
            case 1:
                if (!handleAddExpense()) {
                    out_ << "\nInput ended. Exiting Expense Tracker.\n";
                    return true;
                }
                break;
            case 2:
                handleViewExpenses();
                break;
            case 3:
                handleCalculateTotal();
                break;
            case 4:
                handleCategorySummary();
                break;
            case 5:
                if (!handleDeleteExpense()) {
                    out_ << "\nInput ended. Exiting Expense Tracker.\n";
                    return true;
                }
                break;
            case 6:
                out_ << "Goodbye!\n";
                return true;
            default:
                break;
        }
    }
}

bool ConsoleUI::readLine(std::string& outLine) {
    if (!std::getline(in_, outLine)) {
        return false;
    }
    if (!outLine.empty() && outLine.back() == '\r') {
        outLine.pop_back();
    }
    return true;
}

void ConsoleUI::printStartupStatus(const LoadResult& loadResult) {
    if (!loadResult.success) {
        out_ << "Error loading expenses from \"" << manager_.storagePath().string()
             << "\": " << loadResult.errorMessage << '\n';
        return;
    }

    if (!loadResult.fileExisted) {
        out_ << "No existing expense file found at \"" << manager_.storagePath().string()
             << "\". Starting fresh.\n";
        return;
    }

    out_ << "Loaded " << loadResult.expenses.size() << " expense(s) from \""
         << manager_.storagePath().string() << "\".\n";

    if (loadResult.isPartial()) {
        out_ << "Storage is read-only because CSV rows were rejected. "
                "The original file will not be overwritten.\n";
        out_ << "Warning: Skipped " << loadResult.skippedRows << " malformed row(s):\n";
        for (const std::string& warning : loadResult.warnings) {
            out_ << "  - " << warning << '\n';
        }
    }
}

void ConsoleUI::printMenu() {
    out_ << "\n=== Expense Tracker ===\n"
         << "1. Add Expense\n"
         << "2. View Expenses\n"
         << "3. Calculate Total\n"
         << "4. Category Summary\n"
         << "5. Delete Expense\n"
         << "6. Exit\n"
         << "Select an option (1-6): ";
}

bool ConsoleUI::handleAddExpense() {
    std::string description;
    while (true) {
        out_ << "Enter description: ";
        std::string line;
        if (!readLine(line)) {
            return false;
        }
        description = trim(line);
        if (description.empty() || description.find_first_of("\r\n") != std::string::npos) {
            out_ << "Description cannot be empty or contain line breaks. Please try again.\n";
            continue;
        }
        break;
    }

    std::int64_t amount = 0;
    while (true) {
        out_ << "Enter amount (VND): ";
        std::string line;
        if (!readLine(line)) {
            return false;
        }
        if (!ExpenseManager::parsePositiveAmount(line, amount)) {
            out_ << "Invalid amount. Please enter a positive whole number in VND.\n";
            continue;
        }
        break;
    }

    const std::vector<std::string>& categories = defaultCategories();
    out_ << "Select category:\n";
    for (std::size_t i = 0; i < categories.size(); ++i) {
        out_ << "  " << (i + 1) << ". " << categories[i] << '\n';
    }

    std::string category;
    while (true) {
        out_ << "Select category (1-" << categories.size() << "): ";
        std::string line;
        if (!readLine(line)) {
            return false;
        }
        int categoryChoice = 0;
        if (!ExpenseManager::parsePositiveId(line, categoryChoice) ||
            static_cast<std::size_t>(categoryChoice) > categories.size()) {
            out_ << "Invalid category choice. Please enter a number from 1 to "
                 << categories.size() << ".\n";
            continue;
        }
        category = categories[static_cast<std::size_t>(categoryChoice - 1)];
        break;
    }

    try {
        const Expense& created = manager_.addExpense(description, amount, category);
        out_ << "Added expense #" << created.id() << ": "
             << created.description() << " | "
             << created.category() << " | "
             << formatVnd(created.amount()) << '\n';
    } catch (const std::exception& ex) {
        out_ << "Failed to add expense: " << ex.what() << '\n';
    }

    return true;
}

void ConsoleUI::handleViewExpenses() {
    const std::vector<Expense>& expenses = manager_.getAllExpenses();
    if (expenses.empty()) {
        out_ << "No expenses recorded.\n";
        return;
    }

    std::size_t idWidth = 2;      // "ID"
    std::size_t catWidth = 8;     // "Category"
    std::size_t amountWidth = 12; // "Amount (VND)"
    std::size_t descWidth = 11;   // "Description"

    for (const Expense& expense : expenses) {
        idWidth = std::max(idWidth, std::to_string(expense.id()).size());
        catWidth = std::max(catWidth, expense.category().size());
        amountWidth = std::max(amountWidth, formatVnd(expense.amount()).size());
        descWidth = std::max(descWidth, expense.description().size());
    }

    const std::size_t separatorWidth = idWidth + 2 + catWidth + 2 + amountWidth + 2 + descWidth;

    out_ << padLeft("ID", idWidth) << "  "
         << padRight("Category", catWidth) << "  "
         << padLeft("Amount (VND)", amountWidth) << "  "
         << "Description\n";
    out_ << std::string(separatorWidth, '-') << '\n';

    for (const Expense& expense : expenses) {
        out_ << padLeft(std::to_string(expense.id()), idWidth) << "  "
             << padRight(expense.category(), catWidth) << "  "
             << padLeft(formatVnd(expense.amount()), amountWidth) << "  "
             << expense.description() << '\n';
    }
}

void ConsoleUI::handleCalculateTotal() {
    try {
        const std::int64_t total = manager_.calculateTotal();
        out_ << "Total spending (" << manager_.count() << " expense(s)): "
             << formatVnd(total) << '\n';
    } catch (const std::exception& ex) {
        out_ << "Unable to calculate total: " << ex.what() << '\n';
    }
}

void ConsoleUI::handleCategorySummary() {
    try {
        const std::vector<CategoryTotal> summary = manager_.getCategorySummary();
        const std::int64_t grandTotal = manager_.calculateTotal();
        const std::string grandTotalText = formatVnd(grandTotal);
        const std::string grandCountText = std::to_string(manager_.count());

        std::size_t catWidth = std::string("Grand Total").size();
        std::size_t countWidth = std::max<std::size_t>(5, grandCountText.size()); // "Count"
        std::size_t totalWidth = std::max<std::size_t>(11, grandTotalText.size()); // "Total (VND)"

        for (const CategoryTotal& item : summary) {
            catWidth = std::max(catWidth, item.category.size());
            countWidth = std::max(countWidth, std::to_string(item.count).size());
            totalWidth = std::max(totalWidth, formatVnd(item.totalAmount).size());
        }

        const std::size_t separatorWidth = catWidth + 2 + countWidth + 2 + totalWidth;

        out_ << padRight("Category", catWidth) << "  "
             << padLeft("Count", countWidth) << "  "
             << padLeft("Total (VND)", totalWidth) << '\n';
        out_ << std::string(separatorWidth, '-') << '\n';

        for (const CategoryTotal& item : summary) {
            out_ << padRight(item.category, catWidth) << "  "
                 << padLeft(std::to_string(item.count), countWidth) << "  "
                 << padLeft(formatVnd(item.totalAmount), totalWidth) << '\n';
        }

        out_ << std::string(separatorWidth, '-') << '\n';
        out_ << padRight("Grand Total", catWidth) << "  "
             << padLeft(grandCountText, countWidth) << "  "
             << padLeft(grandTotalText, totalWidth) << '\n';
    } catch (const std::exception& ex) {
        out_ << "Unable to generate category summary: " << ex.what() << '\n';
    }
}

bool ConsoleUI::handleDeleteExpense() {
    if (manager_.empty()) {
        out_ << "No expenses recorded.\n";
        return true;
    }

    int id = 0;
    while (true) {
        out_ << "Enter transaction ID to delete: ";
        std::string line;
        if (!readLine(line)) {
            return false;
        }
        if (!ExpenseManager::parsePositiveId(line, id)) {
            out_ << "Invalid transaction ID. Please enter a positive integer.\n";
            continue;
        }
        break;
    }

    std::string errorMessage;
    if (manager_.deleteExpense(id, errorMessage)) {
        out_ << "Deleted expense #" << id << ".\n";
    } else {
        out_ << "Could not delete expense: " << errorMessage << '\n';
    }

    return true;
}

} // namespace expense_tracker
