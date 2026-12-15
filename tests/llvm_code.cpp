#include <gtest/gtest.h>
#include <llvm/Support/Program.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>

namespace
{
namespace fs = std::filesystem;

struct Run_Result
{
    int exit_code;
    std::string stdout_text;
    std::string stderr_text;
};

std::string read_file(const std::string& name)
{
    std::ifstream file(name);
    if (!file)
    {
        throw std::runtime_error("Не удалось открыть " + name);
    }
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

Run_Result run(const std::string& stage, llvm::ArrayRef<llvm::StringRef> args, const std::string& input = "")
{
    std::ofstream file("stdin");
    file << input;
    file.close();
    if (!file)
    {
        throw std::runtime_error("Не удалось записать stdin");
    }

    const auto out = stage + ".stdout";
    const auto err = stage + ".stderr";
    const std::optional<llvm::StringRef> streams[] = {"stdin", out, err};
    std::string error;
    const int code = llvm::sys::ExecuteAndWait(args.front(), args, std::nullopt, streams, 15, 0, &error);
    if (code < 0)
    {
        throw std::runtime_error(args.front().str() + ": " + error + "\n" + read_file(err));
    }
    return {code, read_file(out), read_file(err)};
}

class LLVMCodeTest : public testing::Test
{
    private:
        const fs::path original = fs::current_path();
        fs::path directory;

        void SetUp() override
        {
            for (unsigned i = 0;; ++i)
            {
                const auto path = original / ("paracl-llvm-" + std::to_string(i));
                if (fs::create_directory(path))
                {
                    directory = path;
                    break;
                }
            }

            fs::current_path(directory);
            fs::create_directory("build");
            fs::copy_file(PARACL_RUNTIME, "build/libparacl_runtime.a");
        }

        void TearDown() override
        {
            fs::current_path(original);
            if (!directory.empty())
            {
                fs::remove_all(directory);
            }
        }

    protected:
        void expect_program(const std::string& name, const std::string& input,
                            const std::string& output, const std::string& diagnostic = "")
        {
            SCOPED_TRACE(name);
            SCOPED_TRACE(input);
            const auto source = (fs::path(PARACL_CODE_DIR) / name).string();
            const auto compilation = run("compiler", {PARACL_EXECUTABLE, source});

            ASSERT_EQ(compilation.exit_code, 0) << compilation.stderr_text;
            const auto executable = fs::path(name).stem().string();
            ASSERT_TRUE(fs::is_regular_file(executable + ".ll"));
            ASSERT_TRUE(fs::is_regular_file(executable));

            const auto result = run("program", {"./" + executable}, input);

            EXPECT_EQ(result.exit_code, diagnostic.empty() ? 0 : 1) << result.stderr_text;
            EXPECT_EQ(result.stdout_text, output);
            EXPECT_EQ(result.stderr_text, diagnostic.empty() ? "" : source + ":" + diagnostic + "\n");
        }
};
} // namespace

TEST_F(LLVMCodeTest, NestedAssignmentValues)
{
    expect_program("001.pcl", "", "1\n2\n4\n");
}

TEST_F(LLVMCodeTest, EmptyStatementBeforeWhile)
{
    expect_program("003.pcl", "1\n0\n", "");
}

TEST_F(LLVMCodeTest, FibonacciNumberAtZero)
{
    expect_program("004.pcl", "0\n", "0\n");
}

TEST_F(LLVMCodeTest, FibonacciNumberAtFive)
{
    expect_program("004.pcl", "5\n", "5\n");
}

TEST_F(LLVMCodeTest, NestedIfSelectsThree)
{
    expect_program("005.pcl", "1 1", "3\n");
}

TEST_F(LLVMCodeTest, NestedIfSelectsTwo)
{
    expect_program("005.pcl", "1 0", "2\n");
}

TEST_F(LLVMCodeTest, NestedElseIfSelectsOne)
{
    expect_program("005.pcl", "0 1", "1\n");
}

TEST_F(LLVMCodeTest, NestedElseSelectsZero)
{
    expect_program("005.pcl", "0 0", "0\n");
}

TEST_F(LLVMCodeTest, FibonacciZeroIterations)
{
    expect_program("fibonacci.pcl", "0\n", "1\n");
}

TEST_F(LLVMCodeTest, FibonacciFiveIterations)
{
    expect_program("fibonacci.pcl", "5\n", "8\n");
}

TEST_F(LLVMCodeTest, ElseIfSelectionIf)
{
    expect_program("branch_selection.pcl", "0\n", "10\n");
}

TEST_F(LLVMCodeTest, ElseIfSelectionFirstElseIf)
{
    expect_program("branch_selection.pcl", "1\n", "20\n");
}

TEST_F(LLVMCodeTest, ElseIfSelectionSecondElseIf)
{
    expect_program("branch_selection.pcl", "2\n", "30\n");
}

TEST_F(LLVMCodeTest, ElseIfSelectionElse)
{
    expect_program("branch_selection.pcl", "3\n", "40\n");
}

TEST_F(LLVMCodeTest, OuterVariableUpdatedInBlock)
{
    expect_program("block_scope.pcl", "", "3\n7\n");
}

TEST_F(LLVMCodeTest, AssignmentReadsInputOnce)
{
    expect_program("assignment_input.pcl", "7\n9\n", "7\n7\n9\n");
}

TEST_F(LLVMCodeTest, VariableOutsideScope)
{
    const auto source = (fs::path(PARACL_CODE_DIR) / "undeclared_variable.pcl").string();

    const auto compilation = run("compiler", {PARACL_EXECUTABLE, source});

    EXPECT_EQ(compilation.exit_code, 1);
    EXPECT_EQ(compilation.stdout_text, "");
    EXPECT_EQ(compilation.stderr_text, source + ":4:7: ошибка: переменная 'y' не объявлена\n");
    EXPECT_FALSE(fs::exists("undeclared_variable"));
}

TEST_F(LLVMCodeTest, DivisionByZero)
{
    expect_program("division_by_zero.pcl", "", "42\n", "3:10: ошибка: деление на ноль");
}

TEST_F(LLVMCodeTest, InvalidInputLocation)
{
    expect_program("assignment_input.pcl", "7 abc", "7\n7\n", "3:7: ошибка: ошибка ввода целого числа");
}
