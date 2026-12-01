#include "CsvStorage.h"

#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace expense_tracker {

namespace {

char toLowerAscii(char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<char>(ch - 'A' + 'a');
    }
    return ch;
}

bool equalsIgnoreCaseAscii(const std::string& lhs, const std::string& rhs) noexcept {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        if (toLowerAscii(lhs[i]) != toLowerAscii(rhs[i])) {
            return false;
        }
    }
    return true;
}

bool isHeaderRow(const std::vector<std::string>& fields) {
    if (fields.size() != 4) {
        return false;
    }
    return equalsIgnoreCaseAscii(trim(fields[0]), "id") &&
           equalsIgnoreCaseAscii(trim(fields[1]), "description") &&
           equalsIgnoreCaseAscii(trim(fields[2]), "amount") &&
           equalsIgnoreCaseAscii(trim(fields[3]), "category");
}

void stripUtf8Bom(std::string& line) {
    if (line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);
    }
}

void appendRowWarning(
    LoadResult& result,
    std::size_t lineNumber,
    const std::string& reason) {
    ++result.skippedRows;
    result.warnings.push_back("Line " + std::to_string(lineNumber) + ": " + reason);
}

bool validateStoragePath(const std::filesystem::path& filePath, std::string& errorMessage) {
    if (filePath.empty()) {
        errorMessage = "Storage file path cannot be empty.";
        return false;
    }
    if (!filePath.has_filename()) {
        errorMessage = "Storage path must refer to a file, not a directory: '" + filePath.string() + "'.";
        return false;
    }
    return true;
}

} // namespace

CsvStorage::CsvStorage(std::filesystem::path filePath)
    : filePath_(std::move(filePath)) {}

const std::filesystem::path& CsvStorage::filePath() const noexcept {
    return filePath_;
}

LoadResult CsvStorage::load() const {
    LoadResult result;

    if (!validateStoragePath(filePath_, result.errorMessage)) {
        result.success = false;
        return result;
    }

    std::error_code ec;
    const bool exists = std::filesystem::exists(filePath_, ec);
    if (ec) {
        result.success = false;
        result.errorMessage = "Failed to inspect storage path '" + filePath_.string() + "': " + ec.message();
        return result;
    }

    if (!exists) {
        result.fileExisted = false;
        result.success = true;
        return result;
    }

    result.fileExisted = true;
    const bool isRegular = std::filesystem::is_regular_file(filePath_, ec);
    if (ec || !isRegular) {
        result.success = false;
        result.errorMessage = ec
            ? ("Failed to inspect storage file '" + filePath_.string() + "': " + ec.message())
            : ("Storage path is not a regular file: '" + filePath_.string() + "'.");
        return result;
    }

    std::ifstream in(filePath_, std::ios::binary);
    if (!in.is_open()) {
        result.success = false;
        result.errorMessage = "Failed to open storage file for reading: '" + filePath_.string() + "'.";
        return result;
    }

    std::string line;
    std::size_t lineNumber = 0;
    bool sawFirstNonEmptyLine = false;
    std::unordered_set<int> seenIds;

    while (std::getline(in, line)) {
        ++lineNumber;

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (lineNumber == 1) {
            stripUtf8Bom(line);
        }
        if (trim(line).empty()) {
            continue;
        }

        const bool isFirstNonEmptyLine = !sawFirstNonEmptyLine;
        sawFirstNonEmptyLine = true;

        std::vector<std::string> fields;
        std::string parseError;
        if (!parseCsvLine(line, fields, parseError)) {
            appendRowWarning(result, lineNumber, parseError);
            continue;
        }

        if (isFirstNonEmptyLine && isHeaderRow(fields)) {
            continue;
        }

        if (fields.size() != 4) {
            appendRowWarning(
                result,
                lineNumber,
                "Expected 4 columns, found " + std::to_string(fields.size()) + ".");
            continue;
        }

        int id = 0;
        if (!parsePositiveInt(fields[0], id)) {
            appendRowWarning(result, lineNumber, "Invalid or overflowing positive integer ID.");
            continue;
        }

        if (seenIds.find(id) != seenIds.end()) {
            appendRowWarning(
                result,
                lineNumber,
                "Duplicate expense ID " + std::to_string(id) + ".");
            continue;
        }

        std::int64_t amount = 0;
        if (!parsePositiveInt64(fields[2], amount)) {
            appendRowWarning(result, lineNumber, "Invalid or overflowing positive integer amount.");
            continue;
        }

        try {
            Expense expense(id, fields[1], amount, fields[3]);
            seenIds.insert(id);
            result.expenses.push_back(std::move(expense));
        } catch (const std::invalid_argument& ex) {
            appendRowWarning(result, lineNumber, ex.what());
        }
    }

    if (in.bad()) {
        result.success = false;
        result.errorMessage = "I/O error while reading storage file: '" + filePath_.string() + "'.";
        return result;
    }

    return result;
}

bool CsvStorage::save(const std::vector<Expense>& expenses, std::string& errorMessage) const {
    errorMessage.clear();

    if (!validateStoragePath(filePath_, errorMessage)) {
        return false;
    }

    std::error_code ec;
    if (std::filesystem::exists(filePath_, ec) && !ec &&
        std::filesystem::is_directory(filePath_, ec) && !ec) {
        errorMessage = "Storage path is a directory, not a file: '" + filePath_.string() + "'.";
        return false;
    }
    if (ec) {
        errorMessage = "Failed to inspect storage path '" + filePath_.string() + "': " + ec.message();
        return false;
    }

    if (filePath_.has_parent_path()) {
        std::filesystem::create_directories(filePath_.parent_path(), ec);
        if (ec) {
            errorMessage = "Failed to create storage directory '" +
                           filePath_.parent_path().string() + "': " + ec.message();
            return false;
        }
    }

    std::filesystem::path tempPath = filePath_;
    tempPath += ".tmp";

    {
        std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            errorMessage = "Failed to open temporary file for writing: '" + tempPath.string() + "'.";
            return false;
        }

        out << "id,description,amount,category\n";
        for (const Expense& expense : expenses) {
            out << expense.id() << ','
                << escapeCsvField(expense.description()) << ','
                << expense.amount() << ','
                << escapeCsvField(expense.category()) << '\n';
        }

        out.flush();
        const bool streamHealthy = static_cast<bool>(out);
        out.close();

        if (!streamHealthy || out.fail()) {
            std::error_code removeEc;
            std::filesystem::remove(tempPath, removeEc);
            errorMessage = "Failed while writing temporary file: '" + tempPath.string() + "'.";
            return false;
        }
    }

    std::error_code renameEc;
    std::filesystem::rename(tempPath, filePath_, renameEc);
    if (renameEc) {
        std::error_code removeEc;
        std::filesystem::remove(tempPath, removeEc);
        errorMessage = "Failed to replace storage file '" + filePath_.string() + "': " + renameEc.message();
        return false;
    }

    return true;
}

std::string CsvStorage::escapeCsvField(const std::string& field) {
    if (field.find_first_of(",\"\r\n") == std::string::npos) {
        return field;
    }

    std::string escaped;
    escaped.reserve(field.size() + 2);
    escaped.push_back('"');
    for (const char ch : field) {
        if (ch == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(ch);
    }
    escaped.push_back('"');
    return escaped;
}

bool CsvStorage::parseCsvLine(
    const std::string& line,
    std::vector<std::string>& outFields,
    std::string& errorReason) {
    outFields.clear();
    errorReason.clear();

    std::string currentField;
    bool inQuotes = false;
    bool atFieldStart = true;
    bool justClosedQuote = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];

        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    currentField.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                    justClosedQuote = true;
                }
            } else {
                currentField.push_back(ch);
            }
            continue;
        }

        if (justClosedQuote) {
            if (ch == ',') {
                outFields.push_back(std::move(currentField));
                currentField.clear();
                atFieldStart = true;
                justClosedQuote = false;
            } else {
                errorReason = "Unexpected character after closing quote.";
                outFields.clear();
                return false;
            }
        } else if (atFieldStart && ch == '"') {
            inQuotes = true;
            atFieldStart = false;
        } else if (ch == '"') {
            errorReason = "Unexpected quote inside unquoted field.";
            outFields.clear();
            return false;
        } else if (ch == ',') {
            outFields.push_back(std::move(currentField));
            currentField.clear();
            atFieldStart = true;
        } else {
            currentField.push_back(ch);
            atFieldStart = false;
        }
    }

    if (inQuotes) {
        errorReason = "Unclosed quoted field.";
        outFields.clear();
        return false;
    }

    outFields.push_back(std::move(currentField));
    return true;
}

} // namespace expense_tracker
