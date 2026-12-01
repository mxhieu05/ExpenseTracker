#include "Expense.h"

#include <limits>
#include <stdexcept>
#include <utility>

namespace expense_tracker {

namespace {

bool isAsciiWhitespace(char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

bool containsLineBreak(const std::string& text) noexcept {
    return text.find_first_of("\r\n") != std::string::npos;
}

template <typename IntType>
bool parseStrictPositiveInteger(const std::string& input, IntType& outValue) {
    const std::string trimmed = trim(input);
    if (trimmed.empty()) {
        return false;
    }

    constexpr IntType maxVal = std::numeric_limits<IntType>::max();
    IntType value = 0;

    for (const char ch : trimmed) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        const IntType digit = static_cast<IntType>(ch - '0');
        if (value > (maxVal - digit) / static_cast<IntType>(10)) {
            return false;
        }
        value = static_cast<IntType>(value * static_cast<IntType>(10) + digit);
    }

    if (value <= 0) {
        return false;
    }

    outValue = value;
    return true;
}

} // namespace

const std::vector<std::string>& defaultCategories() {
    static const std::vector<std::string> kCategories = {
        "Food",
        "Transportation",
        "Education",
        "Entertainment",
        "Bills",
        "Other"
    };
    return kCategories;
}

std::string trim(const std::string& text) {
    std::size_t start = 0;
    while (start < text.size() && isAsciiWhitespace(text[start])) {
        ++start;
    }
    if (start == text.size()) {
        return {};
    }

    std::size_t end = text.size();
    while (end > start && isAsciiWhitespace(text[end - 1])) {
        --end;
    }
    return text.substr(start, end - start);
}

std::string formatVnd(std::int64_t amount) {
    const bool negative = amount < 0;
    const std::uint64_t absAmount = negative
        ? (static_cast<std::uint64_t>(-(amount + 1)) + 1ULL)
        : static_cast<std::uint64_t>(amount);

    const std::string digits = std::to_string(absAmount);
    std::string formatted;
    formatted.reserve(digits.size() + digits.size() / 3 + (negative ? 1 : 0) + 4);

    if (negative) {
        formatted.push_back('-');
    }

    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) {
            formatted.push_back(',');
        }
        formatted.push_back(digits[i]);
    }

    formatted.append(" VND");
    return formatted;
}

bool parsePositiveInt(const std::string& input, int& outValue) {
    return parseStrictPositiveInteger<int>(input, outValue);
}

bool parsePositiveInt64(const std::string& input, std::int64_t& outValue) {
    return parseStrictPositiveInteger<std::int64_t>(input, outValue);
}

Expense::Expense(int id, std::string description, std::int64_t amount, std::string category)
    : id_(id),
      description_(trim(description)),
      amount_(amount),
      category_(trim(category)) {
    if (id_ <= 0) {
        throw std::invalid_argument("Expense ID must be positive.");
    }
    if (amount_ <= 0) {
        throw std::invalid_argument("Expense amount must be positive.");
    }
    if (description_.empty() || containsLineBreak(description_)) {
        throw std::invalid_argument("Expense description must not be empty or contain line breaks.");
    }
    if (category_.empty() || containsLineBreak(category_)) {
        throw std::invalid_argument("Expense category must not be empty or contain line breaks.");
    }
}

int Expense::id() const noexcept {
    return id_;
}

const std::string& Expense::description() const noexcept {
    return description_;
}

std::int64_t Expense::amount() const noexcept {
    return amount_;
}

const std::string& Expense::category() const noexcept {
    return category_;
}

bool Expense::operator==(const Expense& other) const noexcept {
    return id_ == other.id_ &&
           description_ == other.description_ &&
           amount_ == other.amount_ &&
           category_ == other.category_;
}

bool Expense::operator!=(const Expense& other) const noexcept {
    return !(*this == other);
}

} // namespace expense_tracker
