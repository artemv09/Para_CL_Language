#include "test_program.hpp"

#include <initializer_list>
#include <iterator>
#include <optional>

namespace
{
struct Expected_Token
{
    Token_Type type;
    std::string_view text;
    std::optional<Source_Location> location = std::nullopt;
};

void expect_token(const std::unique_ptr<Token_Value>& token, const Expected_Token& expected)
{
    ASSERT_NE(token, nullptr);
    EXPECT_EQ(token->token_type, expected.type);
    EXPECT_EQ(token->token_name, expected.text);
    if (expected.location)
    {
        expect_location(token->location, *expected.location);
    }
}

void expect_tokens(std::string_view source, std::initializer_list<Expected_Token> expected)
{
    SCOPED_TRACE(source);
    const Test_Source file(source);
    Lexer lexer(file.name());

    for (const auto& token : expected)
    {
        SCOPED_TRACE(token.text);
        expect_token(lexer.next_token(), token);
    }
    if (expected.size() == 0 || std::prev(expected.end())->type != Token_Type::EndFile)
    {
        expect_token(lexer.next_token(), {Token_Type::EndFile, ""});
    }
}

void expect_lexer_error(const std::string& source, const std::string& diagnostic)
{
    SCOPED_TRACE(source);
    const Test_Source file(source);
    Lexer lexer(file.name());

    expect_diagnostic([&] { lexer.next_token(); }, file.name() + diagnostic);
}

const std::initializer_list<Expected_Token> operators = {
    {Token_Type::Plus, "+"}, {Token_Type::Minus, "-"}, {Token_Type::Multiplic, "*"},
    {Token_Type::Division, "/"}, {Token_Type::Percent, "%"}, {Token_Type::Assign, "="},
    {Token_Type::Equal, "=="}, {Token_Type::NotEqual, "!="}, {Token_Type::LogicNo, "!"},
    {Token_Type::LogicAnd, "&&"}, {Token_Type::LogicOr, "||"}, {Token_Type::Less, "<"},
    {Token_Type::LessEqual, "<="}, {Token_Type::Greater, ">"}, {Token_Type::GreaterEqual, ">="},
    {Token_Type::LeftParen, "("}, {Token_Type::RightParen, ")"}, {Token_Type::LeftBrace, "{"},
    {Token_Type::RightBrace, "}"}, {Token_Type::Semicolon, ";"}, {Token_Type::Question, "?"}};
} // namespace

TEST(LexerTest, DefaultLexerStartsAtEndOfFile)
{
    Lexer lexer;
    expect_token(lexer.next_token(), {Token_Type::EndFile, "", Source_Location{1, 1, 0}});
}

TEST(LexerTest, EmptyFileStartsAtEndOfFile)
{
    expect_tokens("", {{Token_Type::EndFile, "", Source_Location{1, 1, 0}}});
}

TEST(LexerTest, EndOfFileRemainsStableAfterRepeatedReads)
{
    const Test_Source file("x");
    Lexer lexer(file.name());
    expect_token(lexer.next_token(), {Token_Type::Identifier, "x"});

    for (int i = 0; i < 3; ++i)
    {
        SCOPED_TRACE(i);
        expect_token(lexer.next_token(), {Token_Type::EndFile, "", Source_Location{1, 2, 1}});
    }
}

TEST(LexerTest, ReadingAheadPreservesPreviousTokens)
{
    const Test_Source file("first second");
    Lexer lexer(file.name());

    const auto first = lexer.next_token();
    const auto second = lexer.next_token();
    const auto end = lexer.next_token();

    expect_token(first, {Token_Type::Identifier, "first", Source_Location{1, 1, 0}});
    expect_token(second, {Token_Type::Identifier, "second", Source_Location{1, 7, 6}});
    expect_token(end, {Token_Type::EndFile, ""});
}

TEST(LexerTest, RecognizesKeywordsIncludingElseIfAsTwoTokens)
{
    expect_tokens("if else while print else if", {
        {Token_Type::If, "if"}, {Token_Type::Else, "else"}, {Token_Type::While, "while"},
        {Token_Type::Print, "print"}, {Token_Type::Else, "else"}, {Token_Type::If, "if"}});
}

TEST(LexerTest, ReadsIdentifiersIncludingKeywordPrefixesAndMixedCase)
{
    for (const auto* name : {"x", "_name", "A1", "counter_2", "ifelse", "while2", "print_", "_if", "Else"})
    {
        expect_tokens(name, {{Token_Type::Identifier, name}});
    }
}

TEST(LexerTest, PreservesLeadingZerosAndIntegersBeyondInt64)
{
    expect_tokens("0 12345 0012 9223372036854775808 999999999999999999999999999999", {
        {Token_Type::Integer, "0"}, {Token_Type::Integer, "12345"}, {Token_Type::Integer, "0012"},
        {Token_Type::Integer, "9223372036854775808"}, {Token_Type::Integer, "999999999999999999999999999999"}});
}

TEST(LexerTest, SeparatesAdjacentTokensWithoutWhitespace)
{
    expect_tokens("x=12+3;", {
        {Token_Type::Identifier, "x"}, {Token_Type::Assign, "="}, {Token_Type::Integer, "12"},
        {Token_Type::Plus, "+"}, {Token_Type::Integer, "3"}, {Token_Type::Semicolon, ";"}});
}

TEST(LexerTest, KeepsMinusSeparateFromInteger)
{
    expect_tokens("-52", {{Token_Type::Minus, "-"}, {Token_Type::Integer, "52"}});
}

TEST(LexerTest, RecognizesOperatorsAndDelimiters)
{
    expect_tokens("+ - * / % = == != ! && || < <= > >= ( ) { } ; ?", operators);
}

TEST(LexerTest, RecognizesEachOperatorAndDelimiterAtEndOfFile)
{
    for (const auto& token : operators)
    {
        expect_tokens(token.text, {token});
    }
}

TEST(LexerTest, ConsumesTheLongestMatchingOperator)
{
    expect_tokens("a===b!==c<=d>=e", {
        {Token_Type::Identifier, "a"}, {Token_Type::Equal, "=="}, {Token_Type::Assign, "="},
        {Token_Type::Identifier, "b"}, {Token_Type::NotEqual, "!="}, {Token_Type::Assign, "="},
        {Token_Type::Identifier, "c"}, {Token_Type::LessEqual, "<="}, {Token_Type::Identifier, "d"},
        {Token_Type::GreaterEqual, ">="}, {Token_Type::Identifier, "e"}});
}

TEST(LexerTest, SkipsConsecutiveCommentsAndTrailingCommentWithoutNewline)
{
    expect_tokens("// first\n  // second\n4/2// last", {
        {Token_Type::Integer, "4"}, {Token_Type::Division, "/"}, {Token_Type::Integer, "2"}});
}

TEST(LexerTest, TracksPositionsAcrossWhitespaceAndComments)
{
    expect_tokens("x\n  print x;// hi\n\tname!=2;", {
        {Token_Type::Identifier, "x", Source_Location{1, 1, 0}},
        {Token_Type::Print, "print", Source_Location{2, 3, 4}},
        {Token_Type::Identifier, "x", Source_Location{2, 9, 10}},
        {Token_Type::Semicolon, ";", Source_Location{2, 10, 11}},
        {Token_Type::Identifier, "name", Source_Location{3, 2, 19}},
        {Token_Type::NotEqual, "!=", Source_Location{3, 6, 23}},
        {Token_Type::Integer, "2", Source_Location{3, 8, 25}},
        {Token_Type::Semicolon, ";", Source_Location{3, 9, 26}},
        {Token_Type::EndFile, "", Source_Location{3, 10, 27}}});
}

TEST(LexerTest, TracksPositionsOfAdjacentLogicalOperators)
{
    expect_tokens("!x\na!=b&&c||d", {
        {Token_Type::LogicNo, "!", Source_Location{1, 1, 0}},
        {Token_Type::Identifier, "x", Source_Location{1, 2, 1}},
        {Token_Type::Identifier, "a", Source_Location{2, 1, 3}},
        {Token_Type::NotEqual, "!=", Source_Location{2, 2, 4}},
        {Token_Type::Identifier, "b", Source_Location{2, 4, 6}},
        {Token_Type::LogicAnd, "&&", Source_Location{2, 5, 7}},
        {Token_Type::Identifier, "c", Source_Location{2, 7, 9}},
        {Token_Type::LogicOr, "||", Source_Location{2, 8, 10}},
        {Token_Type::Identifier, "d", Source_Location{2, 10, 12}},
        {Token_Type::EndFile, "", Source_Location{2, 11, 13}}});
}

TEST(LexerTest, ReportsUnknownCharacterAfterValidStatements)
{
    const Test_Source file("x=1;\nprint @;");
    Lexer lexer(file.name());

    const Expected_Token prefix[] = {
        {Token_Type::Identifier, "x"}, {Token_Type::Assign, "="}, {Token_Type::Integer, "1"},
        {Token_Type::Semicolon, ";"}, {Token_Type::Print, "print"}};
    for (const auto& token : prefix)
    {
        expect_token(lexer.next_token(), token);
    }
    expect_diagnostic([&] { lexer.next_token(); }, file.name() + ":2:7: ошибка: неизвестный символ '@'");
}

TEST(LexerTest, RejectsUnsupportedCharacters)
{
    for (const std::string symbol : {"@", ".", ",", "[", "\""})
    {
        expect_lexer_error(symbol, ":1:1: ошибка: неизвестный символ '" + symbol + "'");
    }
}

TEST(LexerTest, RejectsIdentifiersAttachedToIntegerLiterals)
{
    for (const std::string literal : {"123abc", "12_name", "0x10"})
    {
        expect_lexer_error("\n  " + literal, ":2:3: ошибка: неверный целочисленный литерал");
    }
}

TEST(LexerTest, ReportsIncompleteLogicalOperatorsBeforeWhitespaceAndAtEndOfFile)
{
    for (const std::string symbol : {"&", "|"})
    {
        const auto message = "ошибка: ожидался второй '" + symbol + "' для оператора '" + symbol + symbol + "'";
        expect_lexer_error(symbol, ":1:1: " + message);
        expect_lexer_error("// comment\n  " + symbol + " x", ":2:3: " + message);
    }
}
