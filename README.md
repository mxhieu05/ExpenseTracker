# ExpenseTracker

ExpenseTracker is a C++17 command-line application for recording and summarizing expenses in Vietnamese đồng (VND). It stores expenses in a local CSV file and uses only the C++ standard library.

## Features

- **Add Expense**: Validates non-empty single-line descriptions, positive integer VND amounts (`std::int64_t`), and numbered categories (`1`–`6`: `Food`, `Transportation`, `Education`, `Entertainment`, `Bills`, `Other`).
- **View Expenses**: Renders an aligned console table with ID, Category, formatted Amount (VND), and Description.
- **Calculate Total**: Displays total spending formatted with thousands separators (`e.g., 50,000 VND`) and overflow protection.
- **Category Summary**: Displays counts and subtotals for all 6 default categories (plus any extra custom categories loaded from CSV) along with a Grand Total row.
- **Delete Expense**: Removes a transaction by positive integer ID and saves immediately. The in-memory change takes effect after the save succeeds.
- **Resilient CSV Storage**:
  - Supports Windows `CRLF` line endings, optional `UTF-8` BOM, optional case-insensitive header row, and quoted commas and doubled quotes in single-line fields.
  - Opens files with malformed rows in read-only mode. Valid records remain visible and the original CSV is preserved.
  - Writes through a sibling `.tmp` staging file that is flushed and closed before replacement.

Use one running instance per CSV file. Concurrent instances share a staging path and can overwrite each other's changes.

## Project Structure

```text
ExpenseTracker/
├── .gitignore
├── CMakeLists.txt
├── README.md
├── data/
│   └── .gitkeep         # Runtime CSV files are ignored
├── include/
│   ├── ConsoleUI.h
│   ├── CsvStorage.h
│   ├── Expense.h
│   └── ExpenseManager.h
├── src/
│   ├── ConsoleUI.cpp
│   ├── CsvStorage.cpp
│   ├── Expense.cpp
│   ├── ExpenseManager.cpp
│   └── main.cpp
└── tests/
    └── ExpenseTrackerTests.cpp
```

## Build and run on Windows

Install Visual Studio with the Desktop development with C++ workload and a C++17-capable MSVC toolset. The project requires CMake 3.16 or newer. Use a CMake version that supports your installed Visual Studio generator.

From the repository root in PowerShell, configure and build an x64 Release binary with the Visual Studio generator:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Run the test suite from the build directory:

```powershell
Push-Location build
ctest -C Release --output-on-failure
Pop-Location
```

From the repository root, start the application:

```powershell
.\build\Release\ExpenseTracker.exe
```

The default CSV path, `data/expenses.csv`, is relative to the working directory. The file is created on the first successful save. Pass a different path to work with a separate CSV.

### Command-Line Options

```text
Usage: ExpenseTracker [csv_file_path]
  csv_file_path  Optional path to the CSV expense file (default: data/expenses.csv)
  -h, --help     Show this help message and exit
```

## CSV File Format

By default, records are stored in `data/expenses.csv` using the following columns:

```csv
id,description,amount,category
1,"Lunch, Pho & Tea",65000,Food
2,Grab ride,45000,Transportation
```

- `id`: Positive unique integer (`int`). IDs increase within a session. On startup the next ID is based on the highest ID still present in the CSV.
- `description`: Non-empty single-line text (quoted automatically when containing commas or quotes).
- `amount`: Positive whole number in VND (`int64_t`).
- `category`: Non-empty single-line category name.

Each record occupies one physical line. Quoted fields can contain commas and doubled quotes. The writer uses LF line endings.

## Interactive Menu Walkthrough

1. **Add Expense**: Enter a non-empty description, a positive integer VND amount, and choose a category (`1`–`6`). Invalid entries re-prompt cleanly.
2. **View Expenses**: Prints all recorded expenses in an aligned table or notifies you if no expenses exist.
3. **Calculate Total**: Prints total spending in VND and the total number of transactions.
4. **Category Summary**: Prints per-category transaction counts and VND totals, plus a Grand Total.
5. **Delete Expense**: Prompts for a positive transaction ID (re-prompting on invalid numeric format) and removes the matching entry, or reports an error if the ID does not exist.
6. **Exit**: Exits the application cleanly (EOF on standard input also terminates cleanly).
