cmake_minimum_required(VERSION 3.16)

project(ExpenseTracker VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(expense_tracker_apply_warnings target_name)
    target_compile_options(${target_name} PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4>
        $<$<CXX_COMPILER_ID:MSVC>:/permissive->
        $<$<CXX_COMPILER_ID:MSVC>:/EHsc>
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wpedantic>
    )
endfunction()

add_library(expense_tracker_lib STATIC
    src/Expense.cpp
    src/CsvStorage.cpp
    src/ExpenseManager.cpp
    src/ConsoleUI.cpp
)

target_include_directories(expense_tracker_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
expense_tracker_apply_warnings(expense_tracker_lib)

add_executable(ExpenseTracker
    src/main.cpp
)
target_link_libraries(ExpenseTracker PRIVATE expense_tracker_lib)
expense_tracker_apply_warnings(ExpenseTracker)

enable_testing()

add_executable(ExpenseTrackerTests
    tests/ExpenseTrackerTests.cpp
)
target_link_libraries(ExpenseTrackerTests PRIVATE expense_tracker_lib)
expense_tracker_apply_warnings(ExpenseTrackerTests)

add_test(NAME ExpenseTrackerTests COMMAND ExpenseTrackerTests)
