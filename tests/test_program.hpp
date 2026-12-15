#ifndef TEST_PROGRAM_HPP_
#define TEST_PROGRAM_HPP_

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "parser.hpp"

inline std::string test_file_name()
{
    const auto* test = testing::UnitTest::GetInstance()->current_test_info();
    return std::string(test->test_suite_name()) + "_" + test->name() + ".pcl";
}

class Test_Source
{
    private:
        std::filesystem::path directory;

        Test_Source()
        {
            const auto root = std::filesystem::temp_directory_path();
            for (unsigned i = 0;; ++i)
            {
                directory = root / ("paracl-test-" + std::to_string(i));
                if (std::filesystem::create_directory(directory))
                {
                    return;
                }
            }
        }

    public:
        explicit Test_Source(std::string_view source) : Test_Source()
        {
            std::ofstream file(name(), std::ios::binary);
            file << source;
            file.close();
            if (!file)
            {
                throw std::logic_error("Не удалось записать " + name());
            }
        }

        ~Test_Source()
        {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
            if (error)
            {
                ADD_FAILURE() << "Не удалось удалить " << directory << ": " << error.message();
            }
        }

        Test_Source(const Test_Source&) = delete;
        Test_Source& operator=(const Test_Source&) = delete;
        Test_Source(Test_Source&&) = delete;
        Test_Source& operator=(Test_Source&&) = delete;

        std::string name() const
        {
            return (directory / "source.pcl").string();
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
        throw std::logic_error("Парсер не вернул корневой блок");
    }
    return program;
}

inline void expect_location(Source_Location actual, Source_Location expected)
{
    EXPECT_EQ(actual.line, expected.line);
    EXPECT_EQ(actual.column, expected.column);
    EXPECT_EQ(actual.offset, expected.offset);
}

template <class Action>
void expect_diagnostic(Action action, const std::string& expected)
{
    try
    {
        action();
        FAIL() << "Ожидалась ошибка: " << expected;
    }
    catch (const std::runtime_error& error)
    {
        EXPECT_EQ(error.what(), expected);
    }
}

#endif
