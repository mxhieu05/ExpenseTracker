#include "ExpenseManager.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace expense_tracker {

namespace {

constexpr char readOnlyMessage[] = "Storage is read-only because CSV loading was incomplete.";

std::int64_t addAmountsChecked(std::int64_t lhs, std::int64_t rhs) {
    if (rhs > 0 && lhs > std::numeric_limits<std::int64_t>::max() - rhs) {
        throw std::overflow_error("Expense total exceeds 64-bit integer limit.");
    }
    return lhs + rhs;
}

} // namespace

ExpenseManager::ExpenseManager(std::filesystem::path storagePath)
    : storage_(std::move(storagePath)) {}

LoadResult ExpenseManager::loadFromStorage() {
    readOnly_ = true;
    LoadResult result = storage_.load();
    if (!result.success) {
        return result;
    }

    expenses_ = result.expenses;
    int maxId = 0;
    for (const Expense& expense : expenses_) {
        if (expense.id() > maxId) {
            maxId = expense.id();
        }
    }

    if (maxId >= std::numeric_limits<int>::max()) {
        nextId_ = 0;
    } else {
        nextId_ = maxId + 1;
    }

    readOnly_ = result.isPartial();
    return result;
}

bool ExpenseManager::saveToStorage(std::string& errorMessage) const {
    if (readOnly_) {
        errorMessage = readOnlyMessage;
        return false;
    }
    return storage_.save(expenses_, errorMessage);
}

const Expense& ExpenseManager::addExpense(
    const std::string& description,
    std::int64_t amount,
    const std::string& category) {
    if (readOnly_) {
        throw std::runtime_error(readOnlyMessage);
    }
    if (nextId_ <= 0) {
        throw std::overflow_error("Maximum expense ID limit reached.");
    }

    auto candidate = expenses_;
    candidate.emplace_back(nextId_, description, amount, category);

    std::string errorMessage;
    if (!storage_.save(candidate, errorMessage)) {
        throw std::runtime_error(errorMessage);
    }
    expenses_.swap(candidate);

    if (nextId_ == std::numeric_limits<int>::max()) {
        nextId_ = 0;
    } else {
        ++nextId_;
    }

    return expenses_.back();
}

bool ExpenseManager::deleteExpense(int id, std::string& errorMessage) {
    errorMessage.clear();
    if (readOnly_) {
        errorMessage = readOnlyMessage;
        return false;
    }

    if (id <= 0) {
        errorMessage = "Transaction ID must be a positive integer.";
        return false;
    }

    const auto it = std::find_if(
        expenses_.begin(),
        expenses_.end(),
        [id](const Expense& expense) { return expense.id() == id; });

    if (it == expenses_.end()) {
        errorMessage = "No expense found with ID " + std::to_string(id) + ".";
        return false;
    }

    const std::ptrdiff_t originalIndex = std::distance(expenses_.begin(), it);
    auto candidate = expenses_;
    candidate.erase(candidate.begin() + originalIndex);
    if (!storage_.save(candidate, errorMessage)) {
        return false;
    }
    expenses_.swap(candidate);
    return true;
}

const std::vector<Expense>& ExpenseManager::getAllExpenses() const noexcept {
    return expenses_;
}

bool ExpenseManager::empty() const noexcept {
    return expenses_.empty();
}

std::size_t ExpenseManager::count() const noexcept {
    return expenses_.size();
}

std::int64_t ExpenseManager::calculateTotal() const {
    std::int64_t total = 0;
    for (const Expense& expense : expenses_) {
        total = addAmountsChecked(total, expense.amount());
    }
    return total;
}

std::vector<CategoryTotal> ExpenseManager::getCategorySummary() const {
    const std::vector<std::string>& defaults = defaultCategories();

    std::vector<CategoryTotal> summary;
    summary.reserve(defaults.size());

    std::unordered_map<std::string, std::size_t> defaultIndices;
    defaultIndices.reserve(defaults.size());

    for (std::size_t i = 0; i < defaults.size(); ++i) {
        defaultIndices.emplace(defaults[i], i);
        summary.push_back(CategoryTotal{defaults[i], 0, 0});
    }

    std::map<std::string, CategoryTotal> customCategories;

    for (const Expense& expense : expenses_) {
        const auto defaultIt = defaultIndices.find(expense.category());
        if (defaultIt != defaultIndices.end()) {
            CategoryTotal& entry = summary[defaultIt->second];
            entry.totalAmount = addAmountsChecked(entry.totalAmount, expense.amount());
            ++entry.count;
        } else {
            CategoryTotal& customEntry = customCategories[expense.category()];
            if (customEntry.category.empty()) {
                customEntry.category = expense.category();
            }
            customEntry.totalAmount = addAmountsChecked(customEntry.totalAmount, expense.amount());
            ++customEntry.count;
        }
    }

    for (auto& kv : customCategories) {
        summary.push_back(std::move(kv.second));
    }

    return summary;
}

const std::filesystem::path& ExpenseManager::storagePath() const noexcept {
    return storage_.filePath();
}

bool ExpenseManager::parsePositiveAmount(const std::string& input, std::int64_t& outAmount) {
    return parsePositiveInt64(input, outAmount);
}

bool ExpenseManager::parsePositiveId(const std::string& input, int& outId) {
    return parsePositiveInt(input, outId);
}

} // namespace expense_tracker
