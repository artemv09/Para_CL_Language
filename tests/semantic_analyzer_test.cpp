#include "semantic_analyzer.hpp"
#include "test_program.hpp"

namespace
{
class SemanticTest : public testing::Test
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
                              test_file_name() + ":" + location + ": error: " + message);
        }

        void expect_undeclared(std::string_view source, const std::string& location, const std::string& name)
        {
            expect_error(source, location, "variable '" + name + "' is not declared");
        }

        void expect_forbidden_declaration(std::string_view source, const std::string& location, const std::string& name)
        {
            expect_error(source, location, "variable '" + name + "' must be declared before assignment in this expression");
        }
};
}

TEST_F(SemanticTest, VariableAccess)
{
    expect_valid("x=1; x=x+1; print x;");
    expect_valid("x=1; {{print x; x=x+1;}}");
    expect_valid("x=(y=1); print x+y;");
}

TEST_F(SemanticTest, ReadBeforeDeclaration)
{
    expect_undeclared("a=b+1;", "1:3", "b");
    expect_undeclared("x=x+1;", "1:3", "x");
    expect_undeclared("print (x=x+1);", "1:10", "x");
}

TEST_F(SemanticTest, UndeclaredVariable)
{
    expect_undeclared("x=1;\nprint missing;", "2:7", "missing");
    expect_undeclared("print -a;", "1:8", "a");
    expect_undeclared("print !a;", "1:8", "a");
    expect_undeclared("print a+1;", "1:7", "a");
    expect_undeclared("print 1+a;", "1:9", "a");
}

TEST_F(SemanticTest, BlockScope)
{
    expect_undeclared("{x=1;} print x;", "1:14", "x");
    expect_undeclared("{x=1;} {print x;}", "1:15", "x");
    expect_undeclared("if(1){x=1;}else{print x;}", "1:23", "x");
    expect_undeclared("{a=1; {b=2;}\nprint a+b;}", "2:9", "b");
}

TEST_F(SemanticTest, UnbracedScope)
{
    expect_undeclared("if(0) x=1;\nprint x;", "2:7", "x");
    expect_undeclared("if(1) x=3; if(0) x=4; else x=x+2; print x;", "1:30", "x");
    expect_undeclared("if(0) {} else x=1;\nprint x;", "2:7", "x");
    expect_undeclared("while(0) x=1;\nprint x;", "2:7", "x");
}

TEST_F(SemanticTest, IfConditionScope)
{
    expect_valid("if(x=?) print x; else print x; print x;");
    expect_valid("if(x=0) {} else if(x=1) print x;");
    expect_valid("if(x=?) {} else if(?) {} else if(x==0) {}");
    expect_undeclared("{if(x=?) print x;}\nprint x;", "2:7", "x");
}

TEST_F(SemanticTest, IfSelfRead)
{
    expect_undeclared("if(x=x+1) {}", "1:6", "x");
}

TEST_F(SemanticTest, BranchIsolation)
{
    expect_undeclared("if(?) x=1;\nelse print x;", "2:12", "x");
    expect_undeclared("if(?) x=1;\nelse if(x) {}", "2:9", "x");
    expect_undeclared("if(0) {} else if(?) y=1;\nelse print y;", "2:12", "y");
    expect_undeclared("if(0) {} else if(1) x=1;\nprint x;", "2:7", "x");
}

TEST_F(SemanticTest, OuterVariableUpdate)
{
    expect_valid("x=0; if(?) x=x+1; else if(?) x=x-1; else x=-x; while(x) x=x-1; print x;");
}

TEST_F(SemanticTest, ConditionFirst)
{
    expect_undeclared("if(unknown){print body;}", "1:4", "unknown");
    expect_undeclared("while(unknown){print body;}", "1:7", "unknown");
}

TEST_F(SemanticTest, UnreachableBranches)
{
    expect_undeclared("if(0){print unknown;}", "1:13", "unknown");
    expect_undeclared("if(0) print unknown;", "1:13", "unknown");
    expect_undeclared("if(1){} else print unknown;", "1:20", "unknown");
    expect_undeclared("if(1){}\nelse if(?) print unknown;", "2:18", "unknown");
    expect_undeclared("while(0) print unknown;", "1:16", "unknown");
}

TEST_F(SemanticTest, ShortCircuitReads)
{
    expect_undeclared("print 1 || unknown;", "1:12", "unknown");
    expect_undeclared("print 0 && unknown;", "1:12", "unknown");
}

TEST_F(SemanticTest, UnconditionalDeclarations)
{
    expect_valid("if(x=1){} print x;");
    expect_valid("while(x=?) print x; print x;");
    expect_valid("print (x=1) && x; print x;");
    expect_valid("print (x=0) || x; print x;");
}

TEST_F(SemanticTest, LogicalDeclarationError)
{
    for (const auto* source : {"print 0 && (x=1);", "print 1 && (x=1);",
                               "print 0 || (x=1);", "print 1 || (x=1);"})
    {
        expect_forbidden_declaration(source, "1:13", "x");
    }
    expect_forbidden_declaration("print 1 && (2+(x=1));", "1:16", "x");
    expect_forbidden_declaration("print 0 || ((1 && 2)+(x=1));", "1:23", "x");
    expect_forbidden_declaration("print 0 || ((fresh=1) && 1);", "1:14", "fresh");
}

TEST_F(SemanticTest, ElseIfDeclarationError)
{
    expect_forbidden_declaration("if(0){} else if(x=1){}", "1:17", "x");
    expect_forbidden_declaration("if(1){} else if(0){} else if(!(x=1)){}", "1:32", "x");
}

TEST_F(SemanticTest, ConditionalReassignment)
{
    expect_valid("x=0; {print 1 && (x=x+1); print 0 || (x=2);}");
    expect_valid("x=0; if(0){} else if(x=1){y=x;}");
    expect_valid("x=0; print 1 && (0 || (x=x+1)); y=x;");
}

TEST_F(SemanticTest, DeclarationRecovery)
{
    expect_forbidden_declaration("print 1 && (x=1);", "1:13", "x");
    expect_valid("x=1;");
}

TEST_F(SemanticTest, NestedConditionRecovery)
{
    expect_forbidden_declaration("if(first=?) {} else if(first ||\n  (next=1)) {}", "2:4", "next");
    expect_undeclared("print first;", "1:7", "first");
    expect_valid("fresh=1;");
}

TEST_F(SemanticTest, ScopeCleanup)
{
    expect_undeclared("outer=1; {inner=2; print (x=x+1);}", "1:29", "x");
    expect_undeclared("print outer;", "1:7", "outer");
    expect_undeclared("print inner;", "1:7", "inner");
}

TEST_F(SemanticTest, RepeatedAnalysis)
{
    const auto program = parse_program("x=1; {print x;}");

    ASSERT_NO_THROW(analyzer.segmantic_check(program.get()));
    EXPECT_NO_THROW(analyzer.segmantic_check(program.get()));
    expect_undeclared("print x;", "1:7", "x");
}
