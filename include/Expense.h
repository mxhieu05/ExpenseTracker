#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace expense_tracker {

const std::vector<std::string>& defaultCategories();

std::string trim(const std::string& text);

std::string formatVnd(std::int64_t amount);

bool parsePositiveInt(const std::string& input, int& outValue);

bool parsePositiveInt64(const std::string& input, std::int64_t& outValue);

class Expense {
public:
    Expense(int id, std::string description, std::int64_t amount, std::string category);

    int id() const noexcept;
    const std::string& description() const noexcept;
    std::int64_t amount() const noexcept;
    const std::string& category() const noexcept;

    bool operator==(const Expense& other) const noexcept;
    bool operator!=(const Expense& other) const noexcept;

private:
    int id_;
    std::string description_;
    std::int64_t amount_;
    std::string category_;
};

} // namespace expense_tracker
