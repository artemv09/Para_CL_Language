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

    expect_diagnostic([&] { execute(*program, input); }, test_file_name() + ":" + location + ": error: " + message);
}
}

TEST(InterpreterTest, EmptyProgram)
{
    expect_output("", "");
    expect_output("{}", "");
}

TEST(InterpreterTest, Arithmetic)
{
    expect_expressions({{"7+3", 10}, {"7-3", 4}, {"7*3", 21}, {"7/3", 2}, {"7%3", 1},
                        {"2+3*4", 14}, {"(2+3)*4", 20}, {"10-3-2", 5}});
}

TEST(InterpreterTest, UnarySigns)
{
    expect_expressions({{"+5", 5}, {"-5", -5}, {"-(-5)", 5}});
}

TEST(InterpreterTest, SignedDivision)
{
    expect_expressions({{"-7/3", -2}, {"-7%3", -1}, {"7/-3", -2}, {"7%-3", 1}});
}

TEST(InterpreterTest, Comparisons)
{
    expect_expressions({{"1<2", 1}, {"2<2", 0}, {"2<-1", 0},
                        {"-1<=2", 1}, {"2<=2", 1}, {"3<=2", 0},
                        {"3>2", 1}, {"2>2", 0}, {"-1>2", 0},
                        {"2>=-1", 1}, {"2>=2", 1}, {"1>=2", 0},
                        {"2==2", 1}, {"1==2", 0}, {"1!=2", 1}, {"2!=2", 0}});
}

TEST(InterpreterTest, LogicalOperators)
{
    expect_expressions({{"!0", 1}, {"!(-3)", 0}, {"!!7", 1}, {"2 && 5", 1}, {"0 || -3", 1}});
}

TEST(InterpreterTest, ShortCircuitInput)
{
    expect_output("print 0 && ?; print 1 || ?; print ?;", "0\n1\n9\n", "9");
}

TEST(InterpreterTest, LogicalEvaluationOrder)
{
    expect_output("print !?; print ? && ?; print ? || ?; print ?;", "1\n0\n1\n9\n", "0 2 0 0 -3 9");
}

TEST(InterpreterTest, ShortCircuitErrors)
{
    expect_output("print 0 && (1 / 0); print 1 || (1 / 0);", "0\n1\n");
    expect_runtime_error("print 1 && (1 / 0);", "1:15", "division by zero");
    expect_runtime_error("print 0 || (1 / 0);", "1:15", "division by zero");
}

TEST(InterpreterTest, ShortCircuitAssignment)
{
    expect_output(R"(
        x=2;
        print 0 && (x=3); print x;
        print 1 || (x=4); print x;
        print 1 && (x=5); print x;
        print 0 || (x=6); print x;
    )", "0\n2\n1\n2\n1\n5\n1\n6\n");
}

TEST(InterpreterTest, Reassignment)
{
    expect_output("x=5; print x; x=x+2; print x;", "5\n7\n");
}

TEST(InterpreterTest, AssignmentOrder)
{
    expect_output("x=0; print (x=3)-(x=x+2); print x;", "-2\n5\n");
}

TEST(InterpreterTest, OuterVariableUpdate)
{
    expect_output("x=1; {{x=x+1;}} print x;", "2\n");
}

TEST(InterpreterTest, UnbracedUpdates)
{
    expect_output("x=0; if(1) x=3; if(0) x=4; else x=x+2; print x;", "5\n");
}

TEST(InterpreterTest, BranchSelection)
{
    expect_output("if(1){print 7;}else{print 1/0;}", "7\n");
    expect_output("if(0){print 1/0;}else{print 8;}", "8\n");
    expect_output("if(0){x=?;} print ?;", "9\n", "9");
}

TEST(InterpreterTest, DanglingElse)
{
    expect_output("if(1) if(0) print 3; else print 2;", "2\n");
    expect_output("if(0) if(0) print 3; else print 2;", "");
}

TEST(InterpreterTest, ElseIfChain)
{
    expect_output(R"(
        if(0) print 0;
        else if(1) print 1;
        else if(?) print 2;
        else print 3;
    )", "1\n");
    expect_output("if(0){} else if(0) print 1; else print 3;", "3\n");
}

TEST(InterpreterTest, NonzeroCondition)
{
    expect_output("if(-2) print 1; if(42) print 2; if(0) print 3;", "1\n2\n");
}

TEST(InterpreterTest, WhileSkipped)
{
    expect_output("while(0){print 1/0;} print 2;", "2\n");
}

TEST(InterpreterTest, WhileCondition)
{
    expect_output("i=3; while(i>0){print i; i=i-1;} print i;", "3\n2\n1\n0\n");
    expect_output("while(x=?) print x; print x;", "2\n1\n0\n", "2 1 0");
}

TEST(InterpreterTest, NestedLoops)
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

TEST(InterpreterTest, Fibonacci)
{
    const auto program = checked_program(R"(
        n=?; a=0; b=1; i=0;
        while(i<n) {
            print a;
            next=a+b;
            a=b;
            b=next;
            i=i+1;
        }
    )");

    EXPECT_EQ(execute(*program, "6"), "0\n1\n1\n2\n3\n5\n");
    EXPECT_EQ(execute(*program, "0"), "");
}

TEST(InterpreterTest, InputOrder)
{
    expect_output("print ?-?;", "7\n", "10 3");
}

TEST(InterpreterTest, InvalidInput)
{
    for (const auto* input : {"", "abc", "9223372036854775808", "-9223372036854775809"})
    {
        expect_runtime_error("x=?;", "1:3", "failed to read an integer", input);
    }
    expect_runtime_error("x=?;\ny=?;", "2:3", "failed to read an integer", "1");
}

TEST(InterpreterTest, DivisionByZero)
{
    expect_runtime_error("print 1/0;", "1:8", "division by zero");
    expect_runtime_error("print 1%0;", "1:8", "division by zero");
    expect_runtime_error("x=2; print 5/(x-2);", "1:13", "division by zero");
}

TEST(InterpreterTest, Int64Limits)
{
    expect_output("x=?; print x+0; print x*0; print (-x)*(-1);", maximum + "\n0\n" + maximum + "\n", maximum);
    expect_output("x=?; print x-0; print x/1; print x*1; print x%1; print x-x;",
                  minimum + "\n" + minimum + "\n" + minimum + "\n0\n0\n", minimum);
}

TEST(InterpreterTest, AddSubOverflow)
{
    expect_runtime_error("print ?+1;", "1:8", "int64_t overflow in addition", maximum);
    expect_runtime_error("print ?+(-1);", "1:8", "int64_t overflow in addition", minimum);
    expect_runtime_error("print ?-1;", "1:8", "int64_t overflow in subtraction", minimum);
    expect_runtime_error("print ?-(-1);", "1:8", "int64_t overflow in subtraction", maximum);
}

TEST(InterpreterTest, MultiplicationOverflow)
{
    const std::string message = "int64_t overflow in multiplication";
    expect_runtime_error("print ?*2;", "1:8", message, maximum);
    expect_runtime_error("print ?*2;", "1:8", message, minimum);
    expect_runtime_error("print 2*?;", "1:8", message, minimum);
    expect_runtime_error("print ?*(-1);", "1:8", message, minimum);
}

TEST(InterpreterTest, NegationOverflow)
{
    const std::string message = "int64_t overflow in negation";
    expect_runtime_error("print --9223372036854775808;", "1:7", message);
    expect_runtime_error("x=?; print -x;", "1:12", message, minimum);
}

TEST(InterpreterTest, DivisionOverflow)
{
    const std::string message = "int64_t overflow in division or remainder";
    expect_runtime_error("x=?; print x/-1;", "1:13", message, minimum);
    expect_runtime_error("x=?; print x%-1;", "1:13", message, minimum);
}

TEST(InterpreterTest, RepeatedExecution)
{
    const auto program = checked_program("x=0; x=x+1; print x;");
    const auto unchecked = parse_program("print x;");
    Test_Streams streams;
    Interpreter interpreter(test_file_name());

    interpreter.run_code(program.get());
    interpreter.run_code(program.get());

    EXPECT_EQ(streams.str(), "1\n1\n");
    expect_diagnostic([&] { interpreter.run_code(unchecked.get()); },
                      test_file_name() + ":1:7: error: variable 'x' is not declared");
}

TEST(InterpreterTest, RuntimeRecovery)
{
    const auto failing = checked_program("x=1; {print 1/0;}");
    const auto valid = checked_program("{x=2;} x=3; print x;");
    Test_Streams streams;
    Interpreter interpreter(test_file_name());

    ASSERT_NO_FATAL_FAILURE(expect_diagnostic([&] { interpreter.run_code(failing.get()); },
                                              test_file_name() + ":1:14: error: division by zero"));
    ASSERT_NO_THROW(interpreter.run_code(valid.get()));
    EXPECT_EQ(streams.str(), "3\n");
}

TEST(InterpreterTest, ScopeCleanup)
{
    const auto failing = checked_program("x=1; {y=2; print 1/0;}");
    Interpreter interpreter(test_file_name());

    ASSERT_NO_FATAL_FAILURE(expect_diagnostic([&] { interpreter.run_code(failing.get()); },
                                              test_file_name() + ":1:19: error: division by zero"));
    for (const std::string name : {"x", "y"})
    {
        SCOPED_TRACE(name);
        const auto unchecked = parse_program("print " + name + ";");
        expect_diagnostic([&] { interpreter.run_code(unchecked.get()); },
                          test_file_name() + ":1:7: error: variable '" + name + "' is not declared");
    }
}
