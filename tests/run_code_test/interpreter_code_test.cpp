#include <gtest/gtest.h>

#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "interpreter.hpp"
#include "semantic_analyzer.hpp"
#include "test_program.hpp"

namespace
{
namespace fs = std::filesystem;

const std::string minimum = "-9223372036854775808";
const std::string maximum = "9223372036854775807";
const std::string division_overflow = "1:9: error: int64_t overflow in division or remainder";

class Test_Streams
{
    private:
        std::istringstream input;
        std::ostringstream output;
        std::streambuf* old_input = std::cin.rdbuf(input.rdbuf());
        std::streambuf* old_output = std::cout.rdbuf(output.rdbuf());

    public:
        explicit Test_Streams(const std::string& data) : input(data) {}

        ~Test_Streams()
        {
            std::cout.rdbuf(old_output);
            std::cin.rdbuf(old_input);
        }

        Test_Streams(const Test_Streams&) = delete;
        Test_Streams& operator=(const Test_Streams&) = delete;
        Test_Streams(Test_Streams&&) = delete;
        Test_Streams& operator=(Test_Streams&&) = delete;

        std::string str() const
        {
            return output.str();
        }
};

std::unique_ptr<Block_Stmt> parse_file(const std::string& source)
{
    Lexer lexer(source);
    Parser parser(lexer, source);
    return parser.parse_program();
}

class InterpreterCodeTest : public testing::Test
{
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
            const auto program = parse_file(source);
            ASSERT_NE(program, nullptr);

            Segmantic_Analiz analyzer(source);
            ASSERT_NO_THROW(analyzer.segmantic_check(program.get()));

            for (const auto& [input, output, diagnostic] : cases)
            {
                SCOPED_TRACE("stdin = " + testing::PrintToString(input));
                Test_Streams streams(input);
                Interpreter interpreter(source);

                if (diagnostic.empty())
                {
                    EXPECT_NO_THROW(interpreter.run_code(program.get()));
                }
                else
                {
                    expect_diagnostic([&] { interpreter.run_code(program.get()); }, source + ":" + diagnostic);
                }
                EXPECT_EQ(streams.str(), output);
            }
        }

        void expect_semantic_error(const std::string& name, const std::string& diagnostic)
        {
            SCOPED_TRACE(name);
            const auto source = (fs::path(PARACL_CODE_DIR) / name).string();
            const auto program = parse_file(source);
            ASSERT_NE(program, nullptr);

            Segmantic_Analiz analyzer(source);
            expect_diagnostic([&] { analyzer.segmantic_check(program.get()); }, source + ":" + diagnostic);
        }
};
}

TEST_F(InterpreterCodeTest, Addition)
{
    expect_runs("add.pcl", {
        {"7 3", "10\n"},
        {"-7 3", "-4\n"},
        {"9223372036854775806 1", maximum + "\n"},
        {"-9223372036854775807 -1", minimum + "\n"}});
}

TEST_F(InterpreterCodeTest, Subtraction)
{
    expect_runs("subtract.pcl", {
        {"7 3", "4\n"},
        {"3 7", "-4\n"},
        {"-7 -3", "-4\n"},
        {"-9223372036854775807 1", minimum + "\n"},
        {"9223372036854775806 -1", maximum + "\n"}});
}

TEST_F(InterpreterCodeTest, Multiplication)
{
    expect_runs("multiply.pcl", {
        {"7 3", "21\n"},
        {"-7 3", "-21\n"},
        {minimum + " 0", "0\n"},
        {"-9223372036854775807 -1", maximum + "\n"},
        {"-4611686018427387904 2", minimum + "\n"}});
}

TEST_F(InterpreterCodeTest, Division)
{
    expect_runs("divide.pcl", {
        {"7 3", "2\n"},
        {"-7 3", "-2\n"},
        {"7 -3", "-2\n"},
        {"-7 -3", "2\n"},
        {minimum + " 1", minimum + "\n"},
        {maximum + " -1", "-9223372036854775807\n"}});
}

TEST_F(InterpreterCodeTest, Remainder)
{
    expect_runs("remainder.pcl", {
        {"7 3", "1\n"},
        {"-7 3", "-1\n"},
        {"7 -3", "1\n"},
        {"-7 -3", "-1\n"},
        {minimum + " 3", "-2\n"},
        {maximum + " -1", "0\n"}});
}

TEST_F(InterpreterCodeTest, Negation)
{
    expect_runs("negate.pcl", {
        {"7", "-7\n"},
        {"-7", "7\n"},
        {maximum, "-9223372036854775807\n"},
        {"-9223372036854775807", maximum + "\n"}});
}

TEST_F(InterpreterCodeTest, UnaryOperators)
{
    expect_runs("unary.pcl", {
        {"0", "0\n1\n0\n"},
        {"-7", "-7\n0\n1\n"}});
}

TEST_F(InterpreterCodeTest, SignedComparisons)
{
    expect_runs("comparisons.pcl", {
        {"-1 2", "1\n1\n0\n0\n0\n1\n"},
        {"2 2", "0\n1\n0\n1\n1\n0\n"},
        {"2 -1", "0\n0\n1\n1\n0\n1\n"}});
}

TEST_F(InterpreterCodeTest, NestedShortCircuit)
{
    expect_runs("short_circuit.pcl", {
        {"0 9", "0\n0\n9\n"},
        {"2 -3 9", "1\n0\n9\n"},
        {"-1 0 4 9", "1\n3\n9\n"},
        {"1 0 13 9", "0\n0\n9\n"}});
}

TEST_F(InterpreterCodeTest, NestedAssignmentValues)
{
    expect_program("001.pcl", "", "1\n2\n4\n");
}

TEST_F(InterpreterCodeTest, AssignmentReadsInputOnce)
{
    expect_program("assignment_input.pcl", "7\n9\n", "7\n7\n9\n");
}

TEST_F(InterpreterCodeTest, OuterVariableUpdatedInBlock)
{
    expect_program("block_scope.pcl", "", "3\n7\n");
}

TEST_F(InterpreterCodeTest, IfAssignment)
{
    expect_runs("if_assignment.pcl", {
        {"3", "3\n13\n"},
        {"-2", "-2\n8\n"},
        {"0", "0\n9\n"}});
}

TEST_F(InterpreterCodeTest, BranchSelection)
{
    expect_runs("branch_selection.pcl", {
        {"0\n", "10\n"},
        {"1\n", "20\n"},
        {"2\n", "30\n"},
        {"3\n", "40\n"}});
}

TEST_F(InterpreterCodeTest, NestedBranches)
{
    expect_runs("005.pcl", {
        {"1 1", "3\n"},
        {"1 0", "2\n"},
        {"0 1", "1\n"},
        {"0 0", "0\n"}});
}

TEST_F(InterpreterCodeTest, EmptyStatementBeforeWhile)
{
    expect_program("003.pcl", "1\n0\n", "");
}

TEST_F(InterpreterCodeTest, FibonacciNumber)
{
    expect_runs("004.pcl", {
        {"0\n", "0\n"},
        {"5\n", "5\n"},
        {"6\n", "8\n"}});
}

TEST_F(InterpreterCodeTest, FibonacciIterations)
{
    expect_runs("fibonacci.pcl", {
        {"0\n", "1\n"},
        {"5\n", "8\n"}});
}

TEST_F(InterpreterCodeTest, VariableOutsideScope)
{
    expect_semantic_error("undeclared_variable.pcl", "4:7: error: variable 'y' is not declared");
}

TEST_F(InterpreterCodeTest, AdditionOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in addition";
    expect_runs("add.pcl", {
        {maximum + " 1", "", overflow},
        {minimum + " -1", "", overflow}});
}

TEST_F(InterpreterCodeTest, SubtractionOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in subtraction";
    expect_runs("subtract.pcl", {
        {minimum + " 1", "", overflow},
        {maximum + " -1", "", overflow}});
}

TEST_F(InterpreterCodeTest, MultiplicationOverflow)
{
    const std::string overflow = "1:9: error: int64_t overflow in multiplication";
    expect_runs("multiply.pcl", {
        {"4611686018427387904 2", "", overflow},
        {"-4611686018427387905 2", "", overflow},
        {minimum + " -1", "", overflow}});
}

TEST_F(InterpreterCodeTest, DivisionErrors)
{
    expect_runs("divide.pcl", {
        {"7 0", "", "1:9: error: division by zero"},
        {minimum + " -1", "", division_overflow}});
}

TEST_F(InterpreterCodeTest, RemainderErrors)
{
    expect_runs("remainder.pcl", {
        {"7 0", "", "1:9: error: division by zero"},
        {minimum + " -1", "", division_overflow}});
}

TEST_F(InterpreterCodeTest, NegationOverflow)
{
    expect_program("negate.pcl", minimum, "", "1:7: error: int64_t overflow in negation");
}

TEST_F(InterpreterCodeTest, OutputBeforeDivisionByZero)
{
    expect_program("division_by_zero.pcl", "", "42\n", "3:10: error: division by zero");
}

TEST_F(InterpreterCodeTest, RequiredLogicalOperand)
{
    expect_program("short_circuit.pcl", "1 0 0", "", "2:26: error: division by zero");
}

TEST_F(InterpreterCodeTest, MissingLoopInput)
{
    expect_program("003.pcl", "1", "", "2:8: error: failed to read an integer");
}

TEST_F(InterpreterCodeTest, InvalidInputLocation)
{
    expect_runs("assignment_input.pcl", {
        {"7 abc", "7\n7\n", "3:7: error: failed to read an integer"},
        {"9223372036854775808", "", "1:12: error: failed to read an integer"}});
}
