#include "interpreter.hpp"
#include "semantic_analyzer.hpp"
#include "test_program.hpp"

#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <utility>

namespace
{
const std::string minimum = "-9223372036854775808";
const std::string maximum = "9223372036854775807";

class Test_Streams
{
    private:
        std::istringstream input;
        std::ostringstream output;
        std::streambuf* old_input = std::cin.rdbuf(input.rdbuf());
        std::streambuf* old_output = std::cout.rdbuf(output.rdbuf());

    public:
        explicit Test_Streams(const std::string& data = "") : input(data) {}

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

std::unique_ptr<Block_Stmt> checked_program(std::string_view source)
{
    auto program = parse_program(source);
    Segmantic_Analiz analyzer(test_file_name());
    analyzer.segmantic_check(program.get());
    return program;
}

std::string execute(const Block_Stmt& program, const std::string& input)
{
    Test_Streams streams(input);
    Interpreter interpreter(test_file_name());

    interpreter.run_code(&program);
    return streams.str();
}

void expect_output(std::string_view source, const std::string& expected, const std::string& input = "")
{
    SCOPED_TRACE(source);
    SCOPED_TRACE(input);
    const auto program = checked_program(source);

    EXPECT_EQ(execute(*program, input), expected);
}

void expect_expressions(std::initializer_list<std::pair<const char*, std::int64_t>> cases)
{
    for (const auto& [expression, expected] : cases)
    {
        expect_output(std::string("print ") + expression + ";", std::to_string(expected) + "\n");
    }
}

void expect_runtime_error(std::string_view source, const std::string& location,
                          const std::string& message, const std::string& input = "")
{
    SCOPED_TRACE(source);
    SCOPED_TRACE(input);
    const auto program = checked_program(source);

    expect_diagnostic([&] { execute(*program, input); }, test_file_name() + ":" + location + ": ошибка: " + message);
}
} // namespace

TEST(InterpreterTest, EmptyProgramsProduceNoOutput)
{
    expect_output("", "");
    expect_output("{}", "");
}

TEST(InterpreterTest, EvaluatesArithmeticExpressions)
{
    expect_expressions({{"7+3", 10}, {"7-3", 4}, {"7*3", 21}, {"7/3", 2}, {"7%3", 1},
                        {"2+3*4", 14}, {"(2+3)*4", 20}, {"10-3-2", 5}});
}

TEST(InterpreterTest, AppliesUnarySigns)
{
    expect_expressions({{"+5", 5}, {"-5", -5}, {"-(-5)", 5}});
}

TEST(InterpreterTest, TruncatesDivisionTowardZeroAndKeepsDividendSignForRemainder)
{
    expect_expressions({{"-7/3", -2}, {"-7%3", -1}, {"7/-3", -2}, {"7%-3", 1}});
}

TEST(InterpreterTest, ComparisonsReturnZeroOrOne)
{
    expect_expressions({{"1<2", 1}, {"2<2", 0}, {"2<=2", 1}, {"3<=2", 0},
                        {"3>2", 1}, {"2>2", 0}, {"2>=2", 1}, {"1>=2", 0},
                        {"2==2", 1}, {"1==2", 0}, {"1!=2", 1}, {"2!=2", 0}});
}

TEST(InterpreterTest, LogicalOperatorsNormalizeNonzeroValues)
{
    expect_expressions({{"!0", 1}, {"!(-3)", 0}, {"!!7", 1}, {"2 && 5", 1}, {"0 || -3", 1}});
}

TEST(InterpreterTest, ShortCircuitSkipsInput)
{
    expect_output("print 0 && ?; print 1 || ?; print ?;", "0\n1\n9\n", "9");
}

TEST(InterpreterTest, EvaluatesRequiredLogicalOperandsOnceInOrder)
{
    expect_output("print !?; print ? && ?; print ? || ?; print ?;", "1\n0\n1\n9\n", "0 2 0 0 -3 9");
}

TEST(InterpreterTest, OnlyEvaluatedLogicalOperandsRaiseErrors)
{
    expect_output("print 0 && (1 / 0); print 1 || (1 / 0);", "0\n1\n");
    expect_runtime_error("print 1 && (1 / 0);", "1:15", "деление на ноль");
    expect_runtime_error("print 0 || (1 / 0);", "1:15", "деление на ноль");
}

TEST(InterpreterTest, OnlyEvaluatedLogicalOperandsUpdateVariables)
{
    expect_output(R"(
        x=2;
        print 0 && (x=3); print x;
        print 1 || (x=4); print x;
        print 1 && (x=5); print x;
        print 0 || (x=6); print x;
    )", "0\n2\n1\n2\n1\n5\n1\n6\n");
}

TEST(InterpreterTest, ReassignmentReadsPreviousValue)
{
    expect_output("x=5; print x; x=x+2; print x;", "5\n7\n");
}

TEST(InterpreterTest, EvaluatesAssignmentExpressionsLeftToRight)
{
    expect_output("x=0; print (x=3)-(x=x+2); print x;", "-2\n5\n");
}

TEST(InterpreterTest, NestedBlocksUpdateOuterVariable)
{
    expect_output("x=1; {{x=x+1;}} print x;", "2\n");
}

TEST(InterpreterTest, UnbracedBranchesUpdateOuterVariable)
{
    expect_output("x=0; if(1) x=3; if(0) x=4; else x=x+2; print x;", "5\n");
}

TEST(InterpreterTest, RunsOnlyChosenBranch)
{
    expect_output("if(1){print 7;}else{print 1/0;}", "7\n");
    expect_output("if(0){print 1/0;}else{print 8;}", "8\n");
    expect_output("if(0){x=?;} print ?;", "9\n", "9");
}

TEST(InterpreterTest, ElseMatchesInnermostIf)
{
    expect_output("if(1) if(0) print 3; else print 2;", "2\n");
    expect_output("if(0) if(0) print 3; else print 2;", "");
}

TEST(InterpreterTest, ElseIfStopsAtFirstTrueCondition)
{
    expect_output(R"(
        if(0) print 0;
        else if(1) print 1;
        else if(?) print 2;
        else print 3;
    )", "1\n");
    expect_output("if(0){} else if(0) print 1; else print 3;", "3\n");
}

TEST(InterpreterTest, TreatsAnyNonzeroConditionAsTrue)
{
    expect_output("if(-2) print 1; if(42) print 2; if(0) print 3;", "1\n2\n");
}

TEST(InterpreterTest, WhileSkipsBodyWhenInitiallyFalse)
{
    expect_output("while(0){print 1/0;} print 2;", "2\n");
}

TEST(InterpreterTest, WhileRechecksConditionAfterEachIteration)
{
    expect_output("i=3; while(i>0){print i; i=i-1;} print i;", "3\n2\n1\n0\n");
    expect_output("while(x=?) print x; print x;", "2\n1\n0\n", "2 1 0");
}

TEST(InterpreterTest, RestartsInnerLoopForEachOuterIteration)
{
    expect_output(R"(
        i=0;
        while(i<2) {
            j=0;
            while(j<2) {
                print i*10+j;
                j=j+1;
            }
            i=i+1;
        }
    )", "0\n1\n10\n11\n");
}

TEST(InterpreterTest, PrintsFirstNFibonacciNumbers)
{
    const auto* source = R"(
        n=?; a=0; b=1; i=0;
        while(i<n) {
            print a;
            next=a+b;
            a=b;
            b=next;
            i=i+1;
        }
    )";

    expect_output(source, "0\n1\n1\n2\n3\n5\n", "6");
    expect_output(source, "", "0");
}

TEST(InterpreterTest, ReadsArithmeticOperandsLeftToRight)
{
    expect_output("print ?-?;", "7\n", "10 3");
}

TEST(InterpreterTest, ReportsInvalidOrMissingInputAtFailedRead)
{
    for (const auto* input : {"", "abc", "9223372036854775808", "-9223372036854775809"})
    {
        expect_runtime_error("x=?;", "1:3", "ошибка ввода целого числа", input);
    }
    expect_runtime_error("x=?;\ny=?;", "2:3", "ошибка ввода целого числа", "1");
}

TEST(InterpreterTest, ReportsZeroDivisorAtOperator)
{
    expect_runtime_error("print 1/0;", "1:8", "деление на ноль");
    expect_runtime_error("print 1%0;", "1:8", "деление на ноль");
    expect_runtime_error("x=2; print 5/(x-2);", "1:13", "деление на ноль");
}

TEST(InterpreterTest, AcceptsArithmeticAtInt64Limits)
{
    expect_output("x=?; print x+0; print x*0; print (-x)*(-1);", maximum + "\n0\n" + maximum + "\n", maximum);
    expect_output("x=?; print x-0; print x/1; print x*1; print x%1; print x-x;",
                  minimum + "\n" + minimum + "\n" + minimum + "\n0\n0\n", minimum);
}

TEST(InterpreterTest, DetectsAdditionAndSubtractionOverflowInBothDirections)
{
    expect_runtime_error("print ?+1;", "1:8", "переполнение int64_t при сложении", maximum);
    expect_runtime_error("print ?+(-1);", "1:8", "переполнение int64_t при сложении", minimum);
    expect_runtime_error("print ?-1;", "1:8", "переполнение int64_t при вычитании", minimum);
    expect_runtime_error("print ?-(-1);", "1:8", "переполнение int64_t при вычитании", maximum);
}

TEST(InterpreterTest, DetectsMultiplicationOverflowForAllSignPairs)
{
    const std::string message = "переполнение int64_t при умножении";
    expect_runtime_error("print ?*2;", "1:8", message, maximum);
    expect_runtime_error("print ?*2;", "1:8", message, minimum);
    expect_runtime_error("print 2*?;", "1:8", message, minimum);
    expect_runtime_error("print ?*(-1);", "1:8", message, minimum);
}

TEST(InterpreterTest, RejectsNegationOfInt64Min)
{
    const std::string message = "переполнение int64_t при смене знака";
    expect_runtime_error("print --9223372036854775808;", "1:7", message);
    expect_runtime_error("x=?; print -x;", "1:12", message, minimum);
}

TEST(InterpreterTest, RejectsDivisionAndRemainderOfInt64MinByMinusOne)
{
    const std::string message = "переполнение int64_t при делении или вычислении остатка";
    expect_runtime_error("x=?; print x/-1;", "1:13", message, minimum);
    expect_runtime_error("x=?; print x%-1;", "1:13", message, minimum);
}

TEST(InterpreterTest, RunsSameTreeTwice)
{
    const auto program = checked_program("x=0; x=x+1; print x;");
    Test_Streams streams;
    Interpreter interpreter;

    interpreter.run_code(program.get());
    interpreter.run_code(program.get());

    EXPECT_EQ(streams.str(), "1\n1\n");
}

TEST(InterpreterTest, RunsValidProgramAfterNestedRuntimeError)
{
    const auto failing = checked_program("x=1; {print 1/0;}");
    const auto valid = checked_program("{x=2;} x=3; print x;");
    Test_Streams streams;
    Interpreter interpreter;

    ASSERT_THROW(interpreter.run_code(failing.get()), std::runtime_error);
    ASSERT_NO_THROW(interpreter.run_code(valid.get()));
    EXPECT_EQ(streams.str(), "3\n");
}

TEST(InterpreterTest, UncheckedTreeCannotReadVariablesFromFailedRun)
{
    const auto failing = checked_program("x=1; {y=2; print 1/0;}");
    Interpreter interpreter(test_file_name());

    ASSERT_THROW(interpreter.run_code(failing.get()), std::runtime_error);
    for (const std::string name : {"x", "y"})
    {
        SCOPED_TRACE(name);
        const auto unchecked = parse_program("print " + name + ";");
        expect_diagnostic([&] { interpreter.run_code(unchecked.get()); },
                          test_file_name() + ":1:7: ошибка: Переменная '" + name + "' не объявлена");
    }
}
