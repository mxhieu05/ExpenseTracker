#include "ConsoleUI.h"
#include "CsvStorage.h"
#include "Expense.h"
#include "ExpenseManager.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace expense_tracker;

class TestFailure : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ScopedSandboxDir {
public:
    explicit ScopedSandboxDir(const std::string& name)
        : path_(std::filesystem::current_path() / name) {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
        std::filesystem::create_directories(path_, ec);
        if (ec) {
            throw TestFailure("Failed to create test sandbox directory: " + ec.message());
        }
    }

    ~ScopedSandboxDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    ScopedSandboxDir(const ScopedSandboxDir&) = delete;
    ScopedSandboxDir& operator=(const ScopedSandboxDir&) = delete;

    const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    std::filesystem::path path_;
};

void requireTrue(bool condition, const std::string& message) {
    if (!condition) {
        throw TestFailure(message);
    }
}

template <typename T, typename U>
void requireEqual(const T& actual, const U& expected, const std::string& label) {
    if (!(actual == expected)) {
        std::ostringstream oss;
        oss << label << " mismatch: expected [" << expected << "], got [" << actual << "]";
        throw TestFailure(oss.str());
    }
}

template <typename ExceptionType, typename Callable>
void requireThrows(Callable&& fn, const std::string& label) {
    bool threwExpected = false;
    try {
        fn();
    } catch (const ExceptionType&) {
        threwExpected = true;
    } catch (const std::exception& ex) {
        throw TestFailure(label + " threw unexpected exception type: " + ex.what());
    }
    if (!threwExpected) {
        throw TestFailure(label + " did not throw expected exception");
    }
}

void writeBinaryFile(const std::filesystem::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    requireTrue(out.is_open(), "Failed to open test file for writing: " + path.string());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.flush();
    requireTrue(static_cast<bool>(out), "Failed writing test file: " + path.string());
    out.close();
}

void testExpenseBasicsAndFormatting() {
    const std::vector<std::string>& defaults = defaultCategories();
    requireEqual(defaults.size(), static_cast<std::size_t>(6), "defaultCategories size");
    requireEqual(defaults[0], std::string("Food"), "defaultCategories[0]");
    requireEqual(defaults[5], std::string("Other"), "defaultCategories[5]");

    requireEqual(trim("  \t\r\nhello world \n\t "), std::string("hello world"), "trim basic");
    requireEqual(trim("   \t\r\n "), std::string(""), "trim whitespace-only");
    requireEqual(trim(""), std::string(""), "trim empty");

    requireEqual(formatVnd(0), std::string("0 VND"), "formatVnd 0");
    requireEqual(formatVnd(500), std::string("500 VND"), "formatVnd 500");
    requireEqual(formatVnd(50000), std::string("50,000 VND"), "formatVnd 50000");
    requireEqual(formatVnd(1234567890LL), std::string("1,234,567,890 VND"), "formatVnd billion");
    requireEqual(formatVnd(-50000), std::string("-50,000 VND"), "formatVnd negative");
    requireEqual(
        formatVnd(std::numeric_limits<std::int64_t>::min()),
        std::string("-9,223,372,036,854,775,808 VND"),
        "formatVnd INT64_MIN");

    Expense valid(7, "  Pho Bo  ", 65000, "\tFood\r\n");
    requireEqual(valid.id(), 7, "Expense id");
    requireEqual(valid.description(), std::string("Pho Bo"), "Expense trimmed description");
    requireEqual(valid.amount(), static_cast<std::int64_t>(65000), "Expense amount");
    requireEqual(valid.category(), std::string("Food"), "Expense trimmed category");

    Expense same(7, "Pho Bo", 65000, "Food");
    Expense different(8, "Pho Bo", 65000, "Food");
    requireTrue(valid == same, "Expense operator==");
    requireTrue(valid != different, "Expense operator!=");

    requireThrows<std::invalid_argument>(
        []() { Expense(0, "Coffee", 25000, "Food"); },
        "Expense id == 0");
    requireThrows<std::invalid_argument>(
        []() { Expense(-1, "Coffee", 25000, "Food"); },
        "Expense id < 0");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "Coffee", 0, "Food"); },
        "Expense amount == 0");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "Coffee", -100, "Food"); },
        "Expense amount < 0");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "   \t\n ", 25000, "Food"); },
        "Expense blank description");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "Coffee", 25000, "   "); },
        "Expense blank category");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "Line1\nLine2", 25000, "Food"); },
        "Expense newline in description");
    requireThrows<std::invalid_argument>(
        []() { Expense(1, "Coffee", 25000, "Food\rDrink"); },
        "Expense CR in category");
}

void testPositiveParsers() {
    std::int64_t amount = 999;
    requireTrue(ExpenseManager::parsePositiveAmount("50000", amount), "amount 50000");
    requireEqual(amount, static_cast<std::int64_t>(50000), "parsed amount 50000");

    requireTrue(ExpenseManager::parsePositiveAmount("  5000000000 \r\n", amount), "amount > 32-bit");
    requireEqual(amount, static_cast<std::int64_t>(5000000000LL), "parsed amount 5B");

    requireTrue(
        ExpenseManager::parsePositiveAmount("9223372036854775807", amount),
        "amount INT64_MAX");
    requireEqual(amount, std::numeric_limits<std::int64_t>::max(), "parsed INT64_MAX");

    amount = 123;
    requireTrue(!ExpenseManager::parsePositiveAmount("0", amount), "amount 0");
    requireTrue(!ExpenseManager::parsePositiveAmount("-500", amount), "amount negative");
    requireTrue(!ExpenseManager::parsePositiveAmount("+500", amount), "amount plus sign");
    requireTrue(!ExpenseManager::parsePositiveAmount("50.5", amount), "amount decimal");
    requireTrue(!ExpenseManager::parsePositiveAmount("50,000", amount), "amount comma");
    requireTrue(!ExpenseManager::parsePositiveAmount("50abc", amount), "amount trailing chars");
    requireTrue(!ExpenseManager::parsePositiveAmount("abc", amount), "amount alpha");
    requireTrue(!ExpenseManager::parsePositiveAmount("", amount), "amount empty");
    requireTrue(!ExpenseManager::parsePositiveAmount("   ", amount), "amount whitespace");
    requireTrue(!ExpenseManager::parsePositiveAmount("9223372036854775808", amount), "amount overflow");
    requireEqual(amount, static_cast<std::int64_t>(123), "failed amount does not mutate output");

    int id = 42;
    requireTrue(ExpenseManager::parsePositiveId(" 15 ", id), "id 15");
    requireEqual(id, 15, "parsed id 15");
    requireTrue(ExpenseManager::parsePositiveId("2147483647", id), "id INT_MAX");
    requireEqual(id, std::numeric_limits<int>::max(), "parsed INT_MAX");

    id = 77;
    requireTrue(!ExpenseManager::parsePositiveId("0", id), "id 0");
    requireTrue(!ExpenseManager::parsePositiveId("-1", id), "id negative");
    requireTrue(!ExpenseManager::parsePositiveId("+1", id), "id plus sign");
    requireTrue(!ExpenseManager::parsePositiveId("1.0", id), "id float");
    requireTrue(!ExpenseManager::parsePositiveId("1a", id), "id trailing char");
    requireTrue(!ExpenseManager::parsePositiveId("2147483648", id), "id overflow");
    requireEqual(id, 77, "failed id does not mutate output");
}

void testCsvEscapeAndParse() {
    requireEqual(CsvStorage::escapeCsvField("Coffee"), std::string("Coffee"), "escape plain");
    requireEqual(
        CsvStorage::escapeCsvField("Coffee, Tea"),
        std::string("\"Coffee, Tea\""),
        "escape comma");
    requireEqual(
        CsvStorage::escapeCsvField("Say \"Hi\""),
        std::string("\"Say \"\"Hi\"\"\""),
        "escape quotes");
    requireEqual(
        CsvStorage::escapeCsvField("A, \"B\", C"),
        std::string("\"A, \"\"B\"\", C\""),
        "escape comma and quotes");
    requireEqual(
        CsvStorage::escapeCsvField("Line1\nLine2"),
        std::string("\"Line1\nLine2\""),
        "escape newline");

    std::vector<std::string> fields;
    std::string reason;

    requireTrue(CsvStorage::parseCsvLine("1,Coffee,25000,Food", fields, reason), "parse plain row");
    requireEqual(fields.size(), static_cast<std::size_t>(4), "plain row field count");
    requireEqual(fields[1], std::string("Coffee"), "plain row field 1");

    requireTrue(
        CsvStorage::parseCsvLine("2,\"Lunch, Pho & \"\"Tea\"\"\",65000,Food", fields, reason),
        "parse quoted row");
    requireEqual(fields.size(), static_cast<std::size_t>(4), "quoted row field count");
    requireEqual(fields[1], std::string("Lunch, Pho & \"Tea\""), "quoted row unescaped field");

    requireTrue(CsvStorage::parseCsvLine("3,\"\",1000,Other", fields, reason), "parse empty quoted field");
    requireEqual(fields.size(), static_cast<std::size_t>(4), "empty quoted field count");
    requireEqual(fields[1], std::string(""), "empty quoted field content");

    requireTrue(!CsvStorage::parseCsvLine("1,\"unclosed,25000,Food", fields, reason), "unclosed quote");
    requireTrue(!reason.empty(), "unclosed quote reason");

    requireTrue(!CsvStorage::parseCsvLine("1,stray\"quote,25000,Food", fields, reason), "stray quote");
    requireTrue(!reason.empty(), "stray quote reason");

    requireTrue(!CsvStorage::parseCsvLine("1,\"ok\"bad,25000,Food", fields, reason), "trailing after quote");
    requireTrue(!reason.empty(), "trailing after quote reason");
}

void testManagerOperations(const std::filesystem::path& sandboxDir) {
    const std::filesystem::path csvPath = sandboxDir / "nested" / "manager_ops.csv";
    ExpenseManager manager(csvPath);

    const LoadResult initial = manager.loadFromStorage();
    requireTrue(initial.success, "missing file load succeeds");
    requireTrue(!initial.fileExisted, "missing file flagged as non-existent");
    requireTrue(manager.empty(), "manager starts empty");
    requireEqual(manager.count(), static_cast<std::size_t>(0), "initial count");

    const Expense e1 = manager.addExpense("Banh mi", 25000, "Food");
    const Expense e2 = manager.addExpense("Laptop monitor", 3000000000LL, "Education");
    const Expense e3 = manager.addExpense("Grab ride", 45000, "Transportation");

    requireEqual(e1.id(), 1, "first ID");
    requireEqual(e2.id(), 2, "second ID");
    requireEqual(e3.id(), 3, "third ID");
    requireEqual(manager.count(), static_cast<std::size_t>(3), "count after 3 adds");

    requireEqual(
        manager.calculateTotal(),
        static_cast<std::int64_t>(3000070000LL),
        "total exceeding INT_MAX");

    const std::vector<CategoryTotal> summary = manager.getCategorySummary();
    requireEqual(summary.size(), static_cast<std::size_t>(6), "summary has 6 default categories");
    requireEqual(summary[0].category, std::string("Food"), "summary[0] category");
    requireEqual(summary[0].totalAmount, static_cast<std::int64_t>(25000), "summary[0] total");
    requireEqual(summary[0].count, static_cast<std::size_t>(1), "summary[0] count");
    requireEqual(summary[1].category, std::string("Transportation"), "summary[1] category");
    requireEqual(summary[1].totalAmount, static_cast<std::int64_t>(45000), "summary[1] total");
    requireEqual(summary[2].category, std::string("Education"), "summary[2] category");
    requireEqual(summary[2].totalAmount, static_cast<std::int64_t>(3000000000LL), "summary[2] total");
    requireEqual(summary[5].category, std::string("Other"), "summary[5] category");
    requireEqual(summary[5].count, static_cast<std::size_t>(0), "summary[5] count");

    std::string err;
    requireTrue(!manager.deleteExpense(0, err), "delete id 0 fails");
    requireTrue(!err.empty(), "delete id 0 error message");
    requireTrue(!manager.deleteExpense(99, err), "delete missing id fails");
    requireTrue(!err.empty(), "delete missing id error message");
    requireTrue(manager.deleteExpense(2, err), "delete id 2 succeeds");
    requireEqual(manager.count(), static_cast<std::size_t>(2), "count after delete");
    requireEqual(manager.calculateTotal(), static_cast<std::int64_t>(70000), "total after delete");

    const Expense& e4 = manager.addExpense("Books", 120000, "Education");
    requireEqual(e4.id(), 4, "IDs remain monotonic after delete in same session");

    // Verify no leftover .tmp file exists next to csvPath
    std::filesystem::path tmpPath = csvPath;
    tmpPath += ".tmp";
    requireTrue(!std::filesystem::exists(tmpPath), "no leftover .tmp file after save");
}

void testPersistenceAcrossRestarts(const std::filesystem::path& sandboxDir) {
    const std::filesystem::path csvPath = sandboxDir / "persistence.csv";

    {
        ExpenseManager managerA(csvPath);
        requireTrue(managerA.loadFromStorage().success, "managerA initial load");
        managerA.addExpense("Coffee, Milk & \"Sugar\"", 35000, "Food");
        managerA.addExpense("Bus pass", 150000, "Transportation");
        managerA.addExpense("Movie \"IMAX\", Ticket", 220000, "Entertainment");

        std::string err;
        requireTrue(managerA.deleteExpense(2, err), "managerA delete id 2");
    }

    {
        ExpenseManager managerB(csvPath);
        const LoadResult loaded = managerB.loadFromStorage();
        requireTrue(loaded.success, "managerB load success");
        requireTrue(loaded.fileExisted, "managerB fileExisted");
        requireEqual(loaded.skippedRows, static_cast<std::size_t>(0), "managerB skippedRows");
        requireEqual(managerB.count(), static_cast<std::size_t>(2), "managerB surviving count");

        const std::vector<Expense>& all = managerB.getAllExpenses();
        requireEqual(all[0].id(), 1, "surviving[0] id");
        requireEqual(all[0].description(), std::string("Coffee, Milk & \"Sugar\""), "surviving[0] desc");
        requireEqual(all[1].id(), 3, "surviving[1] id");
        requireEqual(all[1].description(), std::string("Movie \"IMAX\", Ticket"), "surviving[1] desc");
        requireEqual(managerB.calculateTotal(), static_cast<std::int64_t>(255000), "managerB total");

        const Expense& nextExpense = managerB.addExpense("Internet Bill", 280000, "Bills");
        requireEqual(nextExpense.id(), 4, "managerB nextId after maxId == 3");
    }
}

void testMalformedCsvAndErrorPaths(const std::filesystem::path& sandboxDir) {
    // 1. UTF-8 BOM + CRLF + blank lines + case-insensitive trimmed header + valid + malformed rows + custom categories
    const std::filesystem::path mixedCsv = sandboxDir / "mixed_malformed.csv";
    const std::string content =
        "\xEF\xBB\xBF"
        " \r\n"
        "  ID , Description , AMOUNT , Category  \r\n"
        "10,\"Lunch, \"\"Special\"\"\",55000,Food\r\n"
        "bad_col_count,only_three,1000\r\n"
        "11,Bad amount,-500,Food\r\n"
        "12,Zero amount,0,Food\r\n"
        "10,Duplicate ID,20000,Other\r\n"
        "13,   ,20000,Other\r\n"
        "14,\"Unclosed quote,20000,Other\r\n"
        "15,Overflow amount,99999999999999999999999,Other\r\n"
        "16,Guitar strings,180000,Music\r\n"
        "17,Drawing tablet,420000,Art\r\n"
        "\r\n";
    writeBinaryFile(mixedCsv, content);

    ExpenseManager manager(mixedCsv);
    const LoadResult res = manager.loadFromStorage();
    requireTrue(res.fileExisted, "mixed fileExisted");
    requireTrue(res.success, "mixed load success");
    requireEqual(manager.count(), static_cast<std::size_t>(3), "3 valid rows recovered");
    requireEqual(res.skippedRows, static_cast<std::size_t>(7), "7 malformed rows skipped");
    requireEqual(res.warnings.size(), static_cast<std::size_t>(7), "7 warning messages");

    // Verify custom categories ("Art", "Music") appended after 6 defaults in sorted order
    const std::vector<CategoryTotal> summary = manager.getCategorySummary();
    requireEqual(summary.size(), static_cast<std::size_t>(8), "6 default + 2 custom categories");
    requireEqual(summary[0].category, std::string("Food"), "default category 0");
    requireEqual(summary[0].totalAmount, static_cast<std::int64_t>(55000), "Food total");
    requireEqual(summary[6].category, std::string("Art"), "custom category 0 sorted");
    requireEqual(summary[6].totalAmount, static_cast<std::int64_t>(420000), "Art total");
    requireEqual(summary[7].category, std::string("Music"), "custom category 1 sorted");
    requireEqual(summary[7].totalAmount, static_cast<std::int64_t>(180000), "Music total");

    // 2. Directory passed as file path
    const std::filesystem::path dirAsFile = sandboxDir / "not_a_file";
    std::filesystem::create_directories(dirAsFile);
    CsvStorage dirStorage(dirAsFile);
    const LoadResult dirLoad = dirStorage.load();
    requireTrue(dirLoad.fileExisted, "directory exists");
    requireTrue(!dirLoad.success, "loading directory fails");
    requireTrue(!dirLoad.errorMessage.empty(), "directory load error message");

    std::string saveErr;
    requireTrue(!dirStorage.save(manager.getAllExpenses(), saveErr), "saving to directory fails");
    requireTrue(!saveErr.empty(), "directory save error message");

    // 2b. Non-existent path ending with trailing slash must be rejected without creating a directory
    const std::filesystem::path trailingSlashPath = sandboxDir / "trailing_dir/";
    CsvStorage trailingStorage(trailingSlashPath);
    const LoadResult trailingLoad = trailingStorage.load();
    requireTrue(!trailingLoad.success, "trailing slash load fails");
    requireTrue(!trailingStorage.save(manager.getAllExpenses(), saveErr), "trailing slash save fails");
    requireTrue(!std::filesystem::exists(sandboxDir / "trailing_dir"), "trailing slash save creates no dir");

    // 3. INT_MAX ID overflow guard
    const std::filesystem::path maxIdCsv = sandboxDir / "max_id.csv";
    writeBinaryFile(maxIdCsv, "id,description,amount,category\n2147483647,Final,1000,Other\n");
    ExpenseManager maxIdManager(maxIdCsv);
    requireTrue(maxIdManager.loadFromStorage().success, "maxId load success");
    requireThrows<std::overflow_error>(
        [&]() { maxIdManager.addExpense("Next", 1000, "Other"); },
        "addExpense throws overflow_error when max ID already INT_MAX");
}

void testConsoleUIEndToEnd(const std::filesystem::path& sandboxDir) {
    const std::filesystem::path uiCsv = sandboxDir / "ui_test.csv";

    // Session 1: exercise invalid menu inputs, empty view/delete, add with retries, view, total, summary, delete with retries, exit
    {
        ExpenseManager manager(uiCsv);
        std::istringstream input(
            "0\n"
            "abc\n"
            "2\n"       // View when empty
            "5\n"       // Delete when empty
            "1\n"       // Add Expense #1
            "   \n"     // Invalid empty description
            "Morning Coffee\n"
            "-50\n"     // Invalid amount
            "12.5\n"    // Invalid float amount
            "35000\n"
            "9\n"       // Invalid category
            "1\n"       // Food
            "1\n"       // Add Expense #2
            "Bus Ticket\n"
            "15000\n"
            "2\n"       // Transportation
            "2\n"       // View Expenses
            "3\n"       // Calculate Total
            "4\n"       // Category Summary
            "5\n"       // Delete Expense
            "not_an_id\n" // Invalid ID -> re-prompt
            "99\n"      // Missing ID -> error, return to menu
            "5\n"       // Delete Expense
            "1\n"       // Delete ID 1 -> succeeds
            "6\n"       // Exit
        );
        std::ostringstream output;
        ConsoleUI ui(manager, input, output);
        requireTrue(ui.run(), "UI session 1 succeeds");

        const std::string outText = output.str();
        requireTrue(outText.find("Starting fresh.") != std::string::npos, "UI startup fresh message");
        requireTrue(outText.find("Invalid choice.") != std::string::npos, "UI invalid menu prompt");
        requireTrue(outText.find("No expenses recorded.") != std::string::npos, "UI empty view");
        requireTrue(outText.find("Description cannot be empty") != std::string::npos, "UI blank desc retry");
        requireTrue(outText.find("Invalid amount.") != std::string::npos, "UI invalid amount retry");
        requireTrue(outText.find("Invalid category choice.") != std::string::npos, "UI invalid cat retry");
        requireTrue(outText.find("Added expense #1: Morning Coffee | Food | 35,000 VND") != std::string::npos, "UI added #1");
        requireTrue(outText.find("Added expense #2: Bus Ticket | Transportation | 15,000 VND") != std::string::npos, "UI added #2");
        requireTrue(outText.find("Total spending (2 expense(s)): 50,000 VND") != std::string::npos, "UI total");
        requireTrue(outText.find("Grand Total") != std::string::npos, "UI category summary grand total");
        requireTrue(outText.find("Invalid transaction ID.") != std::string::npos, "UI invalid delete id retry");
        requireTrue(outText.find("No expense found with ID 99.") != std::string::npos, "UI missing delete id");
        requireTrue(outText.find("Deleted expense #1.") != std::string::npos, "UI deleted #1");
        requireTrue(outText.find("Goodbye!") != std::string::npos, "UI exit");
    }

    // Session 2: reload from same CSV + EOF mid-prompt without hanging
    {
        ExpenseManager managerReloaded(uiCsv);
        std::istringstream eofInput("1\nPartial Item\n");
        std::ostringstream output;
        ConsoleUI ui(managerReloaded, eofInput, output);
        requireTrue(ui.run(), "UI session 2 succeeds on EOF");

        const std::string outText = output.str();
        requireTrue(outText.find("Loaded 1 expense(s)") != std::string::npos, "UI reload count");
        requireTrue(outText.find("Exiting Expense Tracker.") != std::string::npos, "UI clean EOF exit");
        requireEqual(managerReloaded.count(), static_cast<std::size_t>(1), "incomplete Add did not persist");
    }

    // Session 3: fatal storage load failure aborts before menu without overwriting
    {
        const std::filesystem::path badDir = sandboxDir / "ui_dir_path";
        std::filesystem::create_directories(badDir);
        ExpenseManager badManager(badDir);
        std::istringstream input("1\nShould Not Run\n1000\n1\n6\n");
        std::ostringstream output;
        ConsoleUI ui(badManager, input, output);
        requireTrue(!ui.run(), "UI aborts when storage load fails");
        const std::string outText = output.str();
        requireTrue(outText.find("Error loading expenses") != std::string::npos, "UI load error printed");
        requireTrue(outText.find("Select an option") == std::string::npos, "UI did not enter menu after load failure");
    }
}

std::string readBinaryFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    requireTrue(in.is_open(), "open fixture for byte comparison");
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void testPartialLoadPreservesFile(const std::filesystem::path& sandboxDir) {
    const auto csv = sandboxDir / "partial.csv";
    const std::string original = "id,description,amount,category\r\n"
        "1,Kept first,15000,Food\r\n"
        "2,Rejected amount,invalid,Other\r\n"
        "3,Kept second,25000,Bills\r\n";
    writeBinaryFile(csv, original);

    ExpenseManager manager(csv);
    const auto result = manager.loadFromStorage();
    requireTrue(result.success, "partially recovered file can be read");
    requireEqual(result.skippedRows, std::size_t{1}, "rejected row count");
    requireEqual(manager.count(), std::size_t{2}, "both valid rows retained");

    requireThrows<std::runtime_error>(
        [&] { manager.addExpense("Blocked add", 5000, "Other"); }, "add rejected after partial load");
    requireEqual(readBinaryFile(csv), original, "blocked add preserved CSV bytes");
    std::string error;
    requireTrue(!manager.deleteExpense(1, error), "delete rejected after partial load");
    requireEqual(readBinaryFile(csv), original, "blocked delete preserved CSV bytes");
    requireTrue(!manager.saveToStorage(error), "direct save rejected after partial load");
    requireEqual(readBinaryFile(csv), original, "blocked save preserved CSV bytes");

    std::istringstream input("2\n1\n5\n6\n");
    std::ostringstream output;
    ConsoleUI ui(manager, input, output);
    requireTrue(ui.run(), "partially recovered file is viewable in CLI");
    const auto shown = output.str();
    requireTrue(shown.find("will not be overwritten") != std::string::npos, "preservation warning shown");
    requireTrue(shown.find("Kept first") != std::string::npos &&
                shown.find("Kept second") != std::string::npos, "both records displayed");
    requireTrue(shown.find("Enter description:") == std::string::npos &&
                shown.find("Enter transaction ID") == std::string::npos, "writes blocked before prompting");
    requireEqual(readBinaryFile(csv), original, "CLI left CSV unchanged");

    const std::string allRejected = "id,description,amount,category\n1,Rejected,invalid,Other\n";
    writeBinaryFile(csv, allRejected);
    requireTrue(manager.loadFromStorage().success && manager.empty(), "all-rejected file stays viewable");
    requireThrows<std::runtime_error>(
        [&] { manager.addExpense("Blocked first add", 5000, "Other"); },
        "first add rejected when all rows were malformed");
    requireEqual(readBinaryFile(csv), allRejected, "all-rejected CSV preserved");

    writeBinaryFile(csv, "id,description,amount,category\n1,Repaired,15000,Food\n");
    requireTrue(manager.loadFromStorage().success, "complete reload succeeds");
    requireEqual(manager.addExpense("After repair", 7000, "Other").id(), 2,
                 "complete reload permits writes with next ID");
    requireTrue(readBinaryFile(csv).find("After repair") != std::string::npos, "valid CSV stays writable");
}

void testFailedSavePreservesManager(const std::filesystem::path& sandboxDir) {
    const auto csv = sandboxDir / "save_failure.csv";
    const auto saved = sandboxDir / "save_failure_original.csv";
    const std::string original = "id,description,amount,category\n1,Original,15000,Food\n";
    writeBinaryFile(csv, original);
    ExpenseManager manager(csv);
    requireTrue(manager.loadFromStorage().success, "load before forcing save failure");
    const auto before = manager.getAllExpenses();
    const auto address = reinterpret_cast<std::uintptr_t>(manager.getAllExpenses().data());

    std::filesystem::rename(csv, saved);
    std::filesystem::create_directory(csv);
    requireThrows<std::runtime_error>(
        [&] { manager.addExpense("Failed add", 1000, "Other"); }, "add reports save failure");
    requireTrue(manager.getAllExpenses() == before, "failed add preserves records");
    requireEqual(reinterpret_cast<std::uintptr_t>(manager.getAllExpenses().data()), address,
                 "failed add preserves existing references");
    std::string error;
    requireTrue(!manager.deleteExpense(1, error), "delete reports save failure");
    requireTrue(manager.getAllExpenses() == before, "failed delete preserves records");
    requireEqual(readBinaryFile(saved), original, "fixture original bytes preserved");
    requireTrue(std::filesystem::remove(csv), "remove empty destination blocker");
    std::filesystem::rename(saved, csv);
    requireEqual(manager.addExpense("Retry", 1000, "Other").id(), 2, "failed add does not advance ID");
}

struct TestCase {
    const char* name;
    void (*fn)();
};

} // namespace

int main() {
    ScopedSandboxDir sandbox("test_sandbox_tmp");

    const auto runWithSandbox = [&sandbox](auto fn) {
        fn(sandbox.path());
    };

    const TestCase unitTests[] = {
        {"ExpenseBasicsAndFormatting", testExpenseBasicsAndFormatting},
        {"PositiveParsers", testPositiveParsers},
        {"CsvEscapeAndParse", testCsvEscapeAndParse}
    };

    int failures = 0;

    for (const TestCase& test : unitTests) {
        try {
            test.fn();
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& ex) {
            std::cerr << "[FAIL] " << test.name << ": " << ex.what() << '\n';
            ++failures;
        }
    }

    const struct {
        const char* name;
        void (*fn)(const std::filesystem::path&);
    } fsTests[] = {
        {"ManagerOperations", testManagerOperations},
        {"PersistenceAcrossRestarts", testPersistenceAcrossRestarts},
        {"MalformedCsvAndErrorPaths", testMalformedCsvAndErrorPaths},
        {"ConsoleUIEndToEnd", testConsoleUIEndToEnd},
        {"PartialLoadPreservesFile", testPartialLoadPreservesFile},
        {"FailedSavePreservesManager", testFailedSavePreservesManager}
    };

    for (const auto& test : fsTests) {
        try {
            runWithSandbox(test.fn);
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& ex) {
            std::cerr << "[FAIL] " << test.name << ": " << ex.what() << '\n';
            ++failures;
        }
    }

    if (failures > 0) {
        std::cerr << failures << " test suite(s) failed.\n";
        return 1;
    }

    std::cout << "All 9 test suites passed.\n";
    return 0;
}
