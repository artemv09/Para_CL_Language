#include "test_program.hpp"

#include <cstdint>
#include <limits>
#include <typeinfo>
#include <utility>

namespace
{
const std::string expected_statement = ": error: expected start of a statement (variable name, 'print', '{', 'if', or 'while'), got ";

template <class T>
const T& node_as(const auto& node)
{
    const auto* result = dynamic_cast<const T*>(node.get());
    if (!result)
    {
        const auto actual = node ? typeid(*node).name() : "nullptr";
        throw std::logic_error(std::string("Expected node ") + typeid(T).name() + ", got " + actual);
    }
    return *result;
}

template <class T>
const T& only_statement(const Block_Stmt& block)
{
    if (block.statements.size() != 1)
    {
        throw std::logic_error("Expected one statement, got " + std::to_string(block.statements.size()));
    }
    return node_as<T>(block.statements.front());
}

const Binary_Expr& printed_binary(const Block_Stmt& program)
{
    return node_as<Binary_Expr>(only_statement<Print_Stmt>(program).expression);
}

void expect_input_assignment(const std::unique_ptr<Expr>& condition)
{
    const auto& assignment = node_as<Binary_Expr>(condition);

    EXPECT_EQ(assignment.operation, Token_Type::Assign);
    EXPECT_EQ(node_as<Variable_Expr>(assignment.left).name, "x");
    EXPECT_EQ(node_as<Input_Expr>(assignment.right).node_type, Node_Type::Input);
}

void expect_parse_error(const std::string& source, const std::string& diagnostic)
{
    SCOPED_TRACE(source);
    expect_diagnostic([&] { parse_program(source); }, test_file_name() + ":" + diagnostic);
}
}

TEST(ParserTest, EmptyProgram)
{
    for (const auto* source : {"", ";", ";;;"})
    {
        SCOPED_TRACE(source);
        const auto program = parse_program(source);

        EXPECT_EQ(program->node_type, Node_Type::Block);
        EXPECT_TRUE(program->statements.empty());
        expect_location(program->location, {1, 1, 0});
    }
}

TEST(ParserTest, StatementOrder)
{
    const auto program = parse_program("x=52; print x; x=2;");

    ASSERT_EQ(program->statements.size(), 3u);
    const auto& first = node_as<Assignment_Stmt>(program->statements[0]);
    const auto& print = node_as<Print_Stmt>(program->statements[1]);
    const auto& last = node_as<Assignment_Stmt>(program->statements[2]);
    EXPECT_EQ(first.node_type, Node_Type::Assignment);
    EXPECT_EQ(node_as<Variable_Expr>(first.target).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(first.expression).value, 52);
    EXPECT_EQ(print.node_type, Node_Type::Print);
    EXPECT_EQ(node_as<Variable_Expr>(print.expression).name, "x");
    EXPECT_EQ(node_as<Variable_Expr>(last.target).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(last.expression).value, 2);
}

TEST(ParserTest, PrintInput)
{
    const auto program = parse_program("print ?;");
    const auto& print = only_statement<Print_Stmt>(*program);

    EXPECT_EQ(node_as<Input_Expr>(print.expression).node_type, Node_Type::Input);
}

TEST(ParserTest, NestedAssignment)
{
    const auto program = parse_program("x=2+(y=5);");
    const auto& assignment = only_statement<Assignment_Stmt>(*program);
    const auto& sum = node_as<Binary_Expr>(assignment.expression);
    const auto& nested = node_as<Binary_Expr>(sum.right);

    EXPECT_EQ(node_as<Variable_Expr>(assignment.target).name, "x");
    EXPECT_EQ(sum.operation, Token_Type::Plus);
    EXPECT_EQ(node_as<Integer_Expr>(sum.left).value, 2);
    EXPECT_EQ(nested.operation, Token_Type::Assign);
    EXPECT_EQ(node_as<Variable_Expr>(nested.left).name, "y");
    EXPECT_EQ(node_as<Integer_Expr>(nested.right).value, 5);
}

TEST(ParserTest, ArithmeticPrecedence)
{
    const auto program = parse_program("print 2+3*4;");
    const auto& sum = printed_binary(*program);
    const auto& product = node_as<Binary_Expr>(sum.right);

    EXPECT_EQ(sum.operation, Token_Type::Plus);
    EXPECT_EQ(node_as<Integer_Expr>(sum.left).value, 2);
    EXPECT_EQ(product.operation, Token_Type::Multiplic);
    EXPECT_EQ(node_as<Integer_Expr>(product.left).value, 3);
    EXPECT_EQ(node_as<Integer_Expr>(product.right).value, 4);
}

TEST(ParserTest, ArithmeticParentheses)
{
    const auto program = parse_program("print ((2+3))*4;");
    const auto& product = printed_binary(*program);
    const auto& sum = node_as<Binary_Expr>(product.left);

    EXPECT_EQ(product.operation, Token_Type::Multiplic);
    EXPECT_EQ(sum.operation, Token_Type::Plus);
    EXPECT_EQ(node_as<Integer_Expr>(sum.left).value, 2);
    EXPECT_EQ(node_as<Integer_Expr>(sum.right).value, 3);
    EXPECT_EQ(node_as<Integer_Expr>(product.right).value, 4);
}

TEST(ParserTest, LeftAssociativity)
{
    const struct
    {
        const char* source;
        Token_Type first;
        Token_Type second;
    } cases[] = {
        {"print 10-3-2;", Token_Type::Minus, Token_Type::Minus},
        {"print 10/3%2;", Token_Type::Division, Token_Type::Percent},
        {"print 10<3<=2;", Token_Type::Less, Token_Type::LessEqual},
        {"print 10==3!=2;", Token_Type::Equal, Token_Type::NotEqual}};

    for (const auto& [source, first, second] : cases)
    {
        SCOPED_TRACE(source);
        const auto program = parse_program(source);
        const auto& root = printed_binary(*program);
        const auto& left = node_as<Binary_Expr>(root.left);

        EXPECT_EQ(root.operation, second);
        EXPECT_EQ(left.operation, first);
        EXPECT_EQ(node_as<Integer_Expr>(left.left).value, 10);
        EXPECT_EQ(node_as<Integer_Expr>(left.right).value, 3);
        EXPECT_EQ(node_as<Integer_Expr>(root.right).value, 2);
    }
}

TEST(ParserTest, UnaryPrecedence)
{
    const auto program = parse_program("print -+x*2;");
    const auto& product = printed_binary(*program);
    const auto& minus = node_as<Unary_Expr>(product.left);
    const auto& plus = node_as<Unary_Expr>(minus.operand);

    EXPECT_EQ(product.operation, Token_Type::Multiplic);
    EXPECT_EQ(minus.node_type, Node_Type::Unary);
    EXPECT_EQ(minus.operation, Token_Type::Minus);
    EXPECT_EQ(plus.operation, Token_Type::Plus);
    EXPECT_EQ(node_as<Variable_Expr>(plus.operand).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(product.right).value, 2);
}

TEST(ParserTest, ComparisonPrecedence)
{
    const auto program = parse_program("print a == b < c + d;");
    const auto& equality = printed_binary(*program);
    const auto& comparison = node_as<Binary_Expr>(equality.right);
    const auto& sum = node_as<Binary_Expr>(comparison.right);

    EXPECT_EQ(equality.operation, Token_Type::Equal);
    EXPECT_EQ(node_as<Variable_Expr>(equality.left).name, "a");
    EXPECT_EQ(comparison.operation, Token_Type::Less);
    EXPECT_EQ(node_as<Variable_Expr>(comparison.left).name, "b");
    EXPECT_EQ(sum.operation, Token_Type::Plus);
    EXPECT_EQ(node_as<Variable_Expr>(sum.left).name, "c");
    EXPECT_EQ(node_as<Variable_Expr>(sum.right).name, "d");
}

TEST(ParserTest, LogicalPrecedence)
{
    const auto program = parse_program("print a || b && !c;");
    const auto& root = printed_binary(*program);
    const auto& conjunction = node_as<Binary_Expr>(root.right);
    const auto& negation = node_as<Unary_Expr>(conjunction.right);

    EXPECT_EQ(root.operation, Token_Type::LogicOr);
    EXPECT_EQ(node_as<Variable_Expr>(root.left).name, "a");
    EXPECT_EQ(conjunction.operation, Token_Type::LogicAnd);
    EXPECT_EQ(node_as<Variable_Expr>(conjunction.left).name, "b");
    EXPECT_EQ(negation.operation, Token_Type::LogicNo);
    EXPECT_EQ(node_as<Variable_Expr>(negation.operand).name, "c");
}

TEST(ParserTest, EqualityBeforeAnd)
{
    const auto program = parse_program("print a && b == c;");
    const auto& root = printed_binary(*program);
    const auto& equality = node_as<Binary_Expr>(root.right);

    EXPECT_EQ(root.operation, Token_Type::LogicAnd);
    EXPECT_EQ(node_as<Variable_Expr>(root.left).name, "a");
    EXPECT_EQ(equality.operation, Token_Type::Equal);
    EXPECT_EQ(node_as<Variable_Expr>(equality.left).name, "b");
    EXPECT_EQ(node_as<Variable_Expr>(equality.right).name, "c");
}

TEST(ParserTest, LogicalParentheses)
{
    const auto program = parse_program("print (a || b) && !(c == d);");
    const auto& root = printed_binary(*program);
    const auto& disjunction = node_as<Binary_Expr>(root.left);
    const auto& negation = node_as<Unary_Expr>(root.right);
    const auto& equality = node_as<Binary_Expr>(negation.operand);

    EXPECT_EQ(root.operation, Token_Type::LogicAnd);
    EXPECT_EQ(disjunction.operation, Token_Type::LogicOr);
    EXPECT_EQ(node_as<Variable_Expr>(disjunction.left).name, "a");
    EXPECT_EQ(node_as<Variable_Expr>(disjunction.right).name, "b");
    EXPECT_EQ(negation.operation, Token_Type::LogicNo);
    EXPECT_EQ(equality.operation, Token_Type::Equal);
    EXPECT_EQ(node_as<Variable_Expr>(equality.left).name, "c");
    EXPECT_EQ(node_as<Variable_Expr>(equality.right).name, "d");
}

TEST(ParserTest, LogicalAssociativity)
{
    const std::pair<const char*, Token_Type> cases[] = {
        {"print a || b || c;", Token_Type::LogicOr}, {"print a && b && c;", Token_Type::LogicAnd}};

    for (const auto& [source, operation] : cases)
    {
        SCOPED_TRACE(source);
        const auto program = parse_program(source);
        const auto& root = printed_binary(*program);
        const auto& left = node_as<Binary_Expr>(root.left);

        EXPECT_EQ(root.operation, operation);
        EXPECT_EQ(left.operation, operation);
        EXPECT_EQ(node_as<Variable_Expr>(left.left).name, "a");
        EXPECT_EQ(node_as<Variable_Expr>(left.right).name, "b");
        EXPECT_EQ(node_as<Variable_Expr>(root.right).name, "c");
    }
}

TEST(ParserTest, NestedBlocks)
{
    const auto program = parse_program("{} {;{};}");

    ASSERT_EQ(program->statements.size(), 2u);
    EXPECT_TRUE(node_as<Block_Stmt>(program->statements[0]).statements.empty());
    const auto& outer = node_as<Block_Stmt>(program->statements[1]);
    EXPECT_EQ(outer.node_type, Node_Type::Block);
    EXPECT_TRUE(only_statement<Block_Stmt>(outer).statements.empty());
}

TEST(ParserTest, IfWithoutElse)
{
    const auto program = parse_program("if(x){}");
    const auto& branch = only_statement<If_Stmt>(*program);

    EXPECT_EQ(branch.node_type, Node_Type::If);
    EXPECT_EQ(node_as<Variable_Expr>(branch.condition).name, "x");
    const auto& body = node_as<Block_Stmt>(branch.body);
    EXPECT_EQ(body.node_type, Node_Type::Block);
    EXPECT_TRUE(body.statements.empty());
    EXPECT_EQ(branch.alternative, nullptr);
}

TEST(ParserTest, UnbracedIfElse)
{
    const auto program = parse_program("if(1) print 2; else x=3;");
    const auto& branch = only_statement<If_Stmt>(*program);
    const auto& print = only_statement<Print_Stmt>(node_as<Block_Stmt>(branch.body));
    const auto& assignment = only_statement<Assignment_Stmt>(node_as<Block_Stmt>(branch.alternative));

    EXPECT_EQ(node_as<Integer_Expr>(branch.condition).value, 1);
    EXPECT_EQ(node_as<Integer_Expr>(print.expression).value, 2);
    EXPECT_EQ(node_as<Variable_Expr>(assignment.target).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(assignment.expression).value, 3);
}

TEST(ParserTest, ElseIfChain)
{
    for (const std::string ending : {"", "else{}"})
    {
        const auto source = "if(a){}else if(b){}else if(c){}" + ending;
        SCOPED_TRACE(source);
        const auto program = parse_program(source);
        const auto& first = only_statement<If_Stmt>(*program);
        const auto& second = node_as<If_Stmt>(first.alternative);
        const auto& third = node_as<If_Stmt>(second.alternative);

        EXPECT_EQ(node_as<Variable_Expr>(first.condition).name, "a");
        EXPECT_EQ(node_as<Variable_Expr>(second.condition).name, "b");
        EXPECT_EQ(node_as<Variable_Expr>(third.condition).name, "c");
        if (ending.empty())
        {
            EXPECT_EQ(third.alternative, nullptr);
        }
        else
        {
            EXPECT_TRUE(node_as<Block_Stmt>(third.alternative).statements.empty());
        }
    }
}

TEST(ParserTest, IfAssignment)
{
    for (const auto* source : {"if (x = ?) {}", "if ((x = ?)) {}"})
    {
        SCOPED_TRACE(source);
        const auto program = parse_program(source);
        expect_input_assignment(only_statement<If_Stmt>(*program).condition);
    }
}

TEST(ParserTest, WhileAssignment)
{
    const auto program = parse_program("while (x = ?) {}");
    expect_input_assignment(only_statement<While_Stmt>(*program).condition);
}

TEST(ParserTest, WhileLoop)
{
    const auto program = parse_program("while(x>0){x=x-1;}");
    const auto& loop = only_statement<While_Stmt>(*program);
    const auto& condition = node_as<Binary_Expr>(loop.condition);
    const auto& assignment = only_statement<Assignment_Stmt>(node_as<Block_Stmt>(loop.body));
    const auto& difference = node_as<Binary_Expr>(assignment.expression);

    EXPECT_EQ(loop.node_type, Node_Type::While);
    EXPECT_EQ(condition.operation, Token_Type::Greater);
    EXPECT_EQ(node_as<Variable_Expr>(condition.left).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(condition.right).value, 0);
    EXPECT_EQ(node_as<Variable_Expr>(assignment.target).name, "x");
    EXPECT_EQ(difference.operation, Token_Type::Minus);
    EXPECT_EQ(node_as<Variable_Expr>(difference.left).name, "x");
    EXPECT_EQ(node_as<Integer_Expr>(difference.right).value, 1);
}

TEST(ParserTest, UnbracedWhile)
{
    const auto program = parse_program("while(1) print 2;");
    const auto& loop = only_statement<While_Stmt>(*program);
    const auto& print = only_statement<Print_Stmt>(node_as<Block_Stmt>(loop.body));

    EXPECT_EQ(node_as<Integer_Expr>(loop.condition).value, 1);
    EXPECT_EQ(node_as<Integer_Expr>(print.expression).value, 2);
}

TEST(ParserTest, NodePositions)
{
    const auto program = parse_program("\n {\n  print x+12;\n }");
    const auto& block = only_statement<Block_Stmt>(*program);
    const auto& print = only_statement<Print_Stmt>(block);
    const auto& sum = node_as<Binary_Expr>(print.expression);
    const auto& variable = node_as<Variable_Expr>(sum.left);
    const auto& number = node_as<Integer_Expr>(sum.right);

    EXPECT_EQ(sum.node_type, Node_Type::Binary);
    EXPECT_EQ(variable.node_type, Node_Type::Variable);
    EXPECT_EQ(number.node_type, Node_Type::Integer);
    expect_location(program->location, {1, 1, 0});
    expect_location(block.location, {2, 2, 2});
    expect_location(print.location, {3, 3, 6});
    expect_location(variable.location, {3, 9, 12});
    expect_location(sum.location, {3, 10, 13});
    expect_location(number.location, {3, 11, 14});
}

TEST(ParserTest, Int64Min)
{
    for (const auto* source : {"print -9223372036854775808;", "print -0009223372036854775808;"})
    {
        SCOPED_TRACE(source);
        const auto program = parse_program(source);
        const auto& number = node_as<Integer_Expr>(only_statement<Print_Stmt>(*program).expression);

        EXPECT_EQ(number.value, std::numeric_limits<std::int64_t>::min());
        expect_location(number.location, {1, 7, 6});
    }
}

TEST(ParserTest, Int64Max)
{
    const auto program = parse_program("print 9223372036854775807;");
    const auto& print = only_statement<Print_Stmt>(*program);

    EXPECT_EQ(node_as<Integer_Expr>(print.expression).value, std::numeric_limits<std::int64_t>::max());
}

TEST(ParserTest, IntegerOutOfRange)
{
    const std::string digits[] = {"9223372036854775808", "9223372036854775809", std::string(100, '9')};
    for (const auto& value : digits)
    {
        const auto error = "expected an integer in the int64_t range, got '" + value + "'";
        expect_parse_error("print " + value + ";", "1:7: error: " + error);
    }
    expect_parse_error("print -9223372036854775809;", "1:8: error: expected an integer in the int64_t range, got '9223372036854775809'");
}

TEST(ParserTest, MissingSemicolon)
{
    expect_parse_error("x=1", "1:4: error: expected ';', got end of file");
    expect_parse_error("print 1", "1:8: error: expected ';', got end of file");
    expect_parse_error("x=1\nprint x;", "2:1: error: expected ';', got 'print'");
    expect_parse_error("if(1) print 2 else print 3;", "1:15: error: expected ';', got 'else'");
    expect_parse_error("if(1){} else x=1", "1:17: error: expected ';', got end of file");
}

TEST(ParserTest, MissingOperand)
{
    expect_parse_error("x=;", "1:3: error: expected an expression, got ';'");
    expect_parse_error("print 1+;", "1:9: error: expected an expression, got ';'");
    expect_parse_error("print ();", "1:8: error: expected an expression, got ')'");
    expect_parse_error("print !;", "1:8: error: expected an expression, got ';'");
    expect_parse_error("print 1 && ;", "1:12: error: expected an expression, got ';'");
}

TEST(ParserTest, UnclosedDelimiters)
{
    expect_parse_error("print (1", "1:9: error: expected ')', got end of file");
    expect_parse_error("{x=1;", "1:6: error: expected '}', got end of file");
}

TEST(ParserTest, InvalidAssignmentTarget)
{
    expect_parse_error("print (a || b = 1);", "1:15: error: expected a variable name on the left of '=', got '='");
    expect_parse_error("if (x + 1 = 3) {}", "1:11: error: expected a variable name on the left of '=', got '='");
}

TEST(ParserTest, InvalidStatements)
{
    expect_parse_error("else {}", "1:1: error: 'else' without a matching 'if'");
    expect_parse_error("a=b=1;", "1:4: error: expected ';', got '='");
    expect_parse_error("x+1;", "1:2: error: expected '=', got '+'");
    expect_parse_error("}", "1:1" + expected_statement + "'}'");
}

TEST(ParserTest, EmptyBodyNeedsBraces)
{
    const auto error = expected_statement + "';'";
    expect_parse_error("if(1);", "1:6" + error);
    expect_parse_error("if(0){} else;", "1:13" + error);
    expect_parse_error("if(0){} else if(1);", "1:19" + error);
    expect_parse_error("while(0);", "1:9" + error);
}
