#include "semantic_analyzer.hpp"
#include "test_program.hpp"

namespace
{
class SemanticAnalyzerTest : public testing::Test
{
    protected:
        Segmantic_Analiz analyzer{test_file_name()};

        void expect_valid(std::string_view source)
        {
            SCOPED_TRACE(source);
            const auto program = parse_program(source);
            EXPECT_NO_THROW(analyzer.segmantic_check(program.get()));
        }

        void expect_error(std::string_view source, const std::string& location, const std::string& message)
        {
            SCOPED_TRACE(source);
            const auto program = parse_program(source);
            expect_diagnostic([&] { analyzer.segmantic_check(program.get()); },
                              test_file_name() + ":" + location + ": ошибка: " + message);
        }

        void expect_undeclared(std::string_view source, const std::string& location, const std::string& name)
        {
            expect_error(source, location, "переменная '" + name + "' не объявлена");
        }

        void expect_forbidden_declaration(std::string_view source, const std::string& location)
        {
            expect_error(source, location, "переменная 'x' нельзя впервые присвоить значение в этом выражении");
        }
};
} // namespace

TEST_F(SemanticAnalyzerTest, AcceptsReadsAndUpdatesAfterFirstAssignment)
{
    expect_valid("x=1; x=x+1; print x;");
    expect_valid("x=1; {{print x; x=x+1;}}");
    expect_valid("x=(y=1); print x+y;");
}

TEST_F(SemanticAnalyzerTest, ChecksRightHandSideBeforeDeclaringTarget)
{
    expect_undeclared("a=b+1;", "1:3", "b");
    expect_undeclared("x=x+1;", "1:3", "x");
    expect_undeclared("print (x=x+1);", "1:10", "x");
}

TEST_F(SemanticAnalyzerTest, ReportsUndeclaredReadsInsideExpressions)
{
    expect_undeclared("x=1;\nprint missing;", "2:7", "missing");
    expect_undeclared("print -a;", "1:8", "a");
    expect_undeclared("print !a;", "1:8", "a");
    expect_undeclared("print a+1;", "1:7", "a");
    expect_undeclared("print 1+a;", "1:9", "a");
}

TEST_F(SemanticAnalyzerTest, KeepsBlockVariablesLocal)
{
    expect_undeclared("{x=1;} print x;", "1:14", "x");
    expect_undeclared("{x=1;} {print x;}", "1:15", "x");
    expect_undeclared("if(1){x=1;}else{print x;}", "1:23", "x");
}

TEST_F(SemanticAnalyzerTest, KeepsUnbracedBodyVariablesLocal)
{
    expect_undeclared("if(0) x=1;\nprint x;", "2:7", "x");
    expect_undeclared("if(1) x=3; if(0) x=4; else x=x+2; print x;", "1:30", "x");
    expect_undeclared("if(0) {} else x=1;\nprint x;", "2:7", "x");
    expect_undeclared("while(0) x=1;\nprint x;", "2:7", "x");
}

TEST_F(SemanticAnalyzerTest, ChecksConditionsBeforeBodies)
{
    expect_undeclared("if(unknown){print body;}", "1:4", "unknown");
    expect_undeclared("while(unknown){print body;}", "1:7", "unknown");
}

TEST_F(SemanticAnalyzerTest, ChecksUnreachableBranches)
{
    expect_undeclared("if(0){print unknown;}", "1:13", "unknown");
    expect_undeclared("if(0) print unknown;", "1:13", "unknown");
    expect_undeclared("if(1){} else print unknown;", "1:20", "unknown");
}

TEST_F(SemanticAnalyzerTest, ChecksReadsEvenWhenShortCircuited)
{
    expect_undeclared("print 1 || unknown;", "1:12", "unknown");
    expect_undeclared("print 0 && unknown;", "1:12", "unknown");
}

TEST_F(SemanticAnalyzerTest, AllowsDeclarationsInUnconditionallyEvaluatedExpressions)
{
    expect_valid("if(x=1){} print x;");
    expect_valid("while(x=?) print x; print x;");
    expect_valid("print (x=1) && x; print x;");
    expect_valid("print (x=0) || x; print x;");
}

TEST_F(SemanticAnalyzerTest, ForbidsFirstAssignmentAnywhereInLogicalRightOperand)
{
    for (const auto* source : {"print 0 && (x=1);", "print 1 && (x=1);",
                               "print 0 || (x=1);", "print 1 || (x=1);"})
    {
        expect_forbidden_declaration(source, "1:13");
    }
    expect_forbidden_declaration("print 1 && (2+(x=1));", "1:16");
    expect_forbidden_declaration("print 0 || ((1 && 2)+(x=1));", "1:23");
}

TEST_F(SemanticAnalyzerTest, ForbidsFirstAssignmentInEveryElseIfCondition)
{
    expect_forbidden_declaration("if(0){} else if(x=1){}", "1:17");
    expect_forbidden_declaration("if(1){} else if(0){} else if(!(x=1)){}", "1:32");
}

TEST_F(SemanticAnalyzerTest, AllowsReassignmentInConditionalExpressions)
{
    expect_valid("x=0; {print 1 && (x=x+1); print 0 || (x=2);}");
    expect_valid("x=0; if(0){} else if(x=1){y=x;}");
}

TEST_F(SemanticAnalyzerTest, RestoresDeclarationPermissionAfterError)
{
    expect_forbidden_declaration("print 1 && (x=1);", "1:13");
    expect_valid("x=1;");
}

TEST_F(SemanticAnalyzerTest, ClearsNestedScopesAfterFailedAssignmentExpression)
{
    expect_undeclared("outer=1; {inner=2; print (x=x+1);}", "1:29", "x");
    expect_undeclared("print outer;", "1:7", "outer");
    expect_undeclared("print inner;", "1:7", "inner");
}

TEST_F(SemanticAnalyzerTest, RechecksSameTreeWithoutLeakingDeclarations)
{
    const auto program = parse_program("x=1; {print x;}");

    ASSERT_NO_THROW(analyzer.segmantic_check(program.get()));
    EXPECT_NO_THROW(analyzer.segmantic_check(program.get()));
    expect_undeclared("print x;", "1:7", "x");
}
