#pragma once

#include "ExpenseManager.h"

#include <iostream>
#include <string>

namespace expense_tracker {

class ConsoleUI {
public:
    explicit ConsoleUI(
        ExpenseManager& manager,
        std::istream& in = std::cin,
        std::ostream& out = std::cout);

    bool run();

private:
    bool readLine(std::string& outLine);
    void printStartupStatus(const LoadResult& loadResult);
    void printMenu();

    bool handleAddExpense();
    void handleViewExpenses();
    void handleCalculateTotal();
    void handleCategorySummary();
    bool handleDeleteExpense();

    ExpenseManager& manager_;
    std::istream& in_;
    std::ostream& out_;
};

} // namespace expense_tracker
