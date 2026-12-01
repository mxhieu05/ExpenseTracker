#pragma once

#include "Expense.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace expense_tracker {

struct LoadResult {
    bool fileExisted = false;
    bool success = true;
    std::vector<Expense> expenses;
    std::size_t skippedRows = 0;
    std::vector<std::string> warnings;
    std::string errorMessage;

    bool isPartial() const noexcept { return success && skippedRows != 0; }
};

class CsvStorage {
public:
    explicit CsvStorage(std::filesystem::path filePath);

    const std::filesystem::path& filePath() const noexcept;

    LoadResult load() const;
    bool save(const std::vector<Expense>& expenses, std::string& errorMessage) const;

    static std::string escapeCsvField(const std::string& field);
    static bool parseCsvLine(
        const std::string& line,
        std::vector<std::string>& outFields,
        std::string& errorReason);

private:
    std::filesystem::path filePath_;
};

} // namespace expense_tracker
