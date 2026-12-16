#ifndef TEST_PROGRAM_HPP_
#define TEST_PROGRAM_HPP_

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#include "parser.hpp"

inline std::string create_unique_test_name()
{
    const auto* test = testing::UnitTest::GetInstance()->current_test_info();
    return std::string(test->test_suite_name()) + "_" + test->name();
}

inline std::string test_file_name()
{
    return create_unique_test_name() + ".pcl";
}

class Test_Directory
{
    private:
        std::filesystem::path directory;

    public:
        explicit Test_Directory(const std::filesystem::path& root = std::filesystem::temp_directory_path())
        {
            const auto prefix = "paracl-test-" + create_unique_test_name() + "-";
            for (unsigned i = 0;; ++i)
            {
                directory = root / (prefix + std::to_string(i));
                std::error_code error;
                if (std::filesystem::create_directory(directory, error))
                {
                    return;
                }
                if (error && error != std::errc::file_exists)
                {
                    throw std::filesystem::filesystem_error("Failed to create a temporary directory", directory, error);
                }
            }
        }

        ~Test_Directory()
        {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
            if (error)
            {
                ADD_FAILURE() << "Failed to remove " << directory << ": " << error.message();
            }
        }

        Test_Directory(const Test_Directory&) = delete;
        Test_Directory& operator=(const Test_Directory&) = delete;
        Test_Directory(Test_Directory&&) = delete;
        Test_Directory& operator=(Test_Directory&&) = delete;

        const std::filesystem::path& path() const
        {
            return directory;
        }
};

class Test_Source
{
    private:
        Test_Directory directory;

    public:
        explicit Test_Source(std::string_view source)
        {
            std::ofstream file(name(), std::ios::binary);
            file << source;
            file.close();
            if (!file)
            {
                throw std::logic_error("Failed to write " + name());
            }
        }

        std::string name() const
        {
            return (directory.path() / "source.pcl").string();
        }
};

inline std::unique_ptr<Block_Stmt> parse_program(std::string_view source)
{
    const Test_Source file(source);
    Lexer lexer(file.name());
    Parser parser(lexer, test_file_name());

    auto program = parser.parse_program();
    if (!program)
    {
        throw std::logic_error("Parser did not return a root block");
    }
    return program;
}

inline void expect_location(Source_Location actual, Source_Location expected)
{
    EXPECT_EQ(actual.line, expected.line);
    EXPECT_EQ(actual.column, expected.column);
    EXPECT_EQ(actual.offset, expected.offset);
}

template <typename Action>
void expect_diagnostic(Action action, const std::string& expected)
{
    try
    {
        action();
        FAIL() << "Expected error: " << expected;
    }
    catch (const std::runtime_error& error)
    {
        EXPECT_EQ(error.what(), expected);
    }
}

#endif
