#pragma once

#include "CsvStorage.h"
#include "Expense.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace expense_tracker {

struct CategoryTotal {
    std::string category;
    std::int64_t totalAmount = 0;
    std::size_t count = 0;
};

class ExpenseManager {
public:
    explicit ExpenseManager(
        std::filesystem::path storagePath = std::filesystem::path("data") / "expenses.csv");

    LoadResult loadFromStorage();
    bool saveToStorage(std::string& errorMessage) const;

    const Expense& addExpense(
        const std::string& description,
        std::int64_t amount,
        const std::string& category);

    bool deleteExpense(int id, std::string& errorMessage);

    const std::vector<Expense>& getAllExpenses() const noexcept;
    bool empty() const noexcept;
    std::size_t count() const noexcept;

    std::int64_t calculateTotal() const;
    std::vector<CategoryTotal> getCategorySummary() const;

    const std::filesystem::path& storagePath() const noexcept;

    static bool parsePositiveAmount(const std::string& input, std::int64_t& outAmount);
    static bool parsePositiveId(const std::string& input, int& outId);

private:
    std::vector<Expense> expenses_;
    CsvStorage storage_;
    int nextId_ = 1;
    bool readOnly_ = false;
};

} // namespace expense_tracker
