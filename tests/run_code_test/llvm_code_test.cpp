#include <gtest/gtest.h>
#include <llvm/Support/Program.h>

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>

#include "creat_llvm.hpp"
#include "test_program.hpp"

namespace
{
namespace fs = std::filesystem;

const std::string minimum = "-9223372036854775808";
const std::string maximum = "9223372036854775807";
const std::string division_overflow = "1:9: error: int64_t overflow in division or remainder";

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
        throw std::runtime_error("Failed to open " + name);
    }
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

Run_Result run(const std::string& stage, llvm::ArrayRef<llvm::StringRef> args, const std::string& input = "")
{
    const auto in = stage + ".stdin";
    std::ofstream file(in);
    file << input;
    file.close();
    if (!file)
    {
        throw std::runtime_error("Failed to write " + in);
    }

    const auto out = stage + ".stdout";
    const auto err = stage + ".stderr";
    const std::optional<llvm::StringRef> streams[] = {in, out, err};
    std::string error;
    const int code = llvm::sys::ExecuteAndWait(args.front(), args, std::nullopt, streams, 15, 0, &error);
    if (code < 0)
    {
        throw std::runtime_error(args.front().str() + ": " + error + (fs::exists(err) ? "\n" + read_file(err) : ""));
    }
    return {code, read_file(out), read_file(err)};
}

class LLVMCodeTest : public testing::Test
{
    private:
        const fs::path original = fs::current_path();
        const Test_Directory directory{original};

        void SetUp() override
        {
            fs::current_path(directory.path());
            fs::create_directory("build");
            fs::copy_file(PARACL_RUNTIME, "build/libparacl_runtime.a");
        }

        void TearDown() override
        {
            fs::current_path(original);
        }

    protected:
        struct Program_Case
        {
            std::string input;
            std::string output;
            std::string diagnostic = "";
        };

        void expect_program(const std::string& name, const std::string& input,
                            const std::string& output, const std::string& diagnostic = "")
        {
            expect_runs(name, {{input, output, diagnostic}});
        }

        void expect_runs(const std::string& name, std::initializer_list<Program_Case> cases)
        {
            SCOPED_TRACE(name);
            const auto source = (fs::path(PARACL_CODE_DIR) / name).string();
            const auto executable = fs::path(name).stem().string();
            const auto ir = executable + ".ll";

            Run_Result compilation;
            ASSERT_NO_THROW(compilation = run("compiler", {PARACL_EXECUTABLE, source}));
            ASSERT_EQ(compilation.exit_code, 0) << compilation.stderr_text;
            EXPECT_EQ(compilation.stdout_text, "");
            EXPECT_EQ(compilation.stderr_text, "");
            ASSERT_TRUE(fs::is_regular_file(ir));
            ASSERT_GT(fs::file_size(ir), 0u);
            ASSERT_TRUE(fs::is_regular_file(executable));

            unsigned run_number = 0;
            for (const auto& [input, output, diagnostic] : cases)
            {
                SCOPED_TRACE("stdin = " + testing::PrintToString(input));
                const auto stage = "program-" + std::to_string(++run_number);
                Run_Result result;
                ASSERT_NO_THROW(result = run(stage, {"./" + executable}, input));

                EXPECT_EQ(result.exit_code, diagnostic.empty() ? 0 : 1) << result.stderr_text;
                EXPECT_EQ(result.stdout_text, output);
                EXPECT_EQ(result.stderr_text, diagnostic.empty() ? "" : source + ":" + diagnostic + "\n");
            }
        }

        void expect_semantic_error(const std::string& name, const std::string& diagnostic)
        {
            SCOPED_TRACE(name);
            const auto source = (fs::path(PARACL_CODE_DIR) / name).string();
            const auto executable = fs::path(name).stem().string();

            Run_Result compilation;
            ASSERT_NO_THROW(compilation = run("compiler", {PARACL_EXECUTABLE, source}));

            EXPECT_EQ(compilation.exit_code, 1);
            EXPECT_EQ(compilation.stdout_text, "");
            EXPECT_EQ(compilation.stderr_text, source + ":" + diagnostic + "\n");
            EXPECT_FALSE(fs::exists(executable + ".ll"));
            EXPECT_FALSE(fs::exists(executable));
        }
};

TEST(LLVMVisitor, MissingModule)
{
    LLVM_Visitor visitor("empty.pcl");
    EXPECT_THROW(visitor.get_module(), std::logic_error);
}
}

TEST_F(LLVMCodeTest, Addition)
{
    expect_runs("add.pcl", {
        {"7 3", "10\n"},
        {"-7 3", "-4\n"},
        {"9223372036854775806 1", maximum + "\n"},
        {"-9223372036854775807 -1", minimum + "\n"}});
}

TEST_F(LLVMCodeTest, Subtraction)
{
    expect_runs("subtract.pcl", {
        {"7 3", "4\n"},
        {"3 7", "-4\n"},
        {"-7 -3", "-4\n"},
        {"-9223372036854775807 1", minimum + "\n"},
        {"9223372036854775806 -1", maximum + "\n"}});
}

TEST_F(LLVMCodeTest, Multiplication)
{
    expect_runs("multiply.pcl", {
        {"7 3", "21\n"},
        {"-7 3", "-21\n"},
        {minimum + " 0", "0\n"},
        {"-9223372036854775807 -1", maximum + "\n"},
        {"-4611686018427387904 2", minimum + "\n"}});
}

TEST_F(LLVMCodeTest, Division)
{
    expect_runs("divide.pcl", {
        {"7 3", "2\n"},
        {"-7 3", "-2\n"},
        {"7 -3", "-2\n"},
        {"-7 -3", "2\n"},
        {minimum + " 1", minimum + "\n"},
        {maximum + " -1", "-9223372036854775807\n"}});
}

TEST_F(LLVMCodeTest, Remainder)
{
    expect_runs("remainder.pcl", {
        {"7 3", "1\n"},
        {"-7 3", "-1\n"},
        {"7 -3", "1\n"},
        {"-7 -3", "-1\n"},
        {minimum + " 3", "-2\n"},
        {maximum + " -1", "0\n"}});
}

TEST_F(LLVMCodeTest, Negation)
{
    expect_runs("negate.pcl", {
        {"7", "-7\n"},
        {"-7", "7\n"},
        {maximum, "-9223372036854775807\n"},
        {"-9223372036854775807", maximum + "\n"}});
}

TEST_F(LLVMCodeTest, UnaryOperators)
{
    expect_runs("unary.pcl", {
        {"0", "0\n1\n0\n"},
        {"-7", "-7\n0\n1\n"}});
}

TEST_F(LLVMCodeTest, SignedComparisons)
{
    expect_runs("comparisons.pcl", {
        {"-1 2", "1\n1\n0\n0\n0\n1\n"},
        {"2 2", "0\n1\n0\n1\n1\n0\n"},
        {"2 -1", "0\n0\n1\n1\n0\n1\n"}});
}

TEST_F(LLVMCodeTest, NestedShortCircuit)
{
    expect_runs("short_circuit.pcl", {
        {"0 9", "0\n0\n9\n"},
        {"2 -3 9", "1\n0\n9\n"},
        {"-1 0 4 9", "1\n3\n9\n"},
        {"1 0 13 9", "0\n0\n9\n"}});
}

TEST_F(LLVMCodeTest, NestedAssignmentValues)
{
    expect_program("001.pcl", "", "1\n2\n4\n");
}

TEST_F(LLVMCodeTest, AssignmentReadsInputOnce)
{
    expect_program("assignment_input.pcl", "7\n9\n", "7\n7\n9\n");
}

TEST_F(LLVMCodeTest, OuterVariableUpdatedInBlock)
{
    expect_program("block_scope.pcl", "", "3\n7\n");
}

TEST_F(LLVMCodeTest, IfAssignment)
{
    expect_runs("if_assignment.pcl", {
        {"3", "3\n13\n"},
        {"-2", "-2\n8\n"},
        {"0", "0\n9\n"}});
}

TEST_F(LLVMCodeTest, BranchSelection)
{
    expect_runs("branch_selection.pcl", {
        {"0\n", "10\n"},
        {"1\n", "20\n"},
        {"2\n", "30\n"},
        {"3\n", "40\n"}});
}

TEST_F(LLVMCodeTest, NestedBranches)
{
    expect_runs("005.pcl", {
        {"1 1", "3\n"},
        {"1 0", "2\n"},
        {"0 1", "1\n"},
        {"0 0", "0\n"}});
}

TEST_F(LLVMCodeTest, EmptyStatementBeforeWhile)
{
    expect_program("003.pcl", "1\n0\n", "");
}

TEST_F(LLVMCodeTest, FibonacciNumber)
{
    expect_runs("004.pcl", {
        {"0\n", "0\n"},
        {"5\n", "5\n"},
        {"6\n", "8\n"}});
}

TEST_F(LLVMCodeTest, FibonacciIterations)
{
    expect_runs("fibonacci.pcl", {
        {"0\n", "1\n"},
        {"5\n", "8\n"}});
}

TEST_F(LLVMCodeTest, VariableOutsideScope)
{
    expect_semantic_error("undeclared_variable.pcl", "4:7: error: variable 'y' is not declared");
}

TEST_F(LLVMCodeTest, AdditionOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in addition";
    expect_runs("add.pcl", {
        {maximum + " 1", "", overflow},
        {minimum + " -1", "", overflow}});
}

TEST_F(LLVMCodeTest, SubtractionOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in subtraction";
    expect_runs("subtract.pcl", {
        {minimum + " 1", "", overflow},
        {maximum + " -1", "", overflow}});
}

TEST_F(LLVMCodeTest, MultiplicationOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in multiplication";
    expect_runs("multiply.pcl", {
        {"4611686018427387904 2", "", overflow},
        {"-4611686018427387905 2", "", overflow},
        {minimum + " -1", "", overflow}});
}

TEST_F(LLVMCodeTest, DivisionErrors)
{
    expect_runs("divide.pcl", {
        {"7 0", "", "1:9: error: division by zero"},
        {minimum + " -1", "", division_overflow}});
}

TEST_F(LLVMCodeTest, RemainderErrors)
{
    expect_runs("remainder.pcl", {
        {"7 0", "", "1:9: error: division by zero"},
        {minimum + " -1", "", division_overflow}});
}

TEST_F(LLVMCodeTest, NegationOverflow)
{
    expect_program("negate.pcl", minimum, "", "1:7: error: int64_t overflow in negation");
}

TEST_F(LLVMCodeTest, OutputBeforeDivisionByZero)
{
    expect_program("division_by_zero.pcl", "", "42\n", "3:10: error: division by zero");
}

TEST_F(LLVMCodeTest, RequiredLogicalOperand)
{
    expect_program("short_circuit.pcl", "1 0 0", "", "2:26: error: division by zero");
}

TEST_F(LLVMCodeTest, MissingLoopInput)
{
    expect_program("003.pcl", "1", "", "2:8: error: failed to read an integer");
}

TEST_F(LLVMCodeTest, InvalidInputLocation)
{
    expect_runs("assignment_input.pcl", {
        {"7 abc", "7\n7\n", "3:7: error: failed to read an integer"},
        {"9223372036854775808", "", "1:12: error: failed to read an integer"}});
}
