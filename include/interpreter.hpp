#ifndef INTERPETER_HPP_
#define INTERPETER_HPP_

#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "ast.hpp"
#include "lexer.hpp"
#include "ast_visitor.hpp"

class Interpreter : public AST_Visitor
{
    private:
        std::string file_name;
        std::vector<std::unordered_map<std::string, std::int64_t>> scopes;
        std::int64_t result_value = 0;

        std::istream& input;
        std::ostream& output;

        void assign_variable(const std::string& name, std::int64_t value);
        std::int64_t read_variable(const Variable_Expr& variable) const;
        [[noreturn]] void error(const Source_Location& location, const std::string& message) const;
        bool condition(const Expr& expression);
        std::int64_t evaluate(const Expr& node);

    public:
        explicit Interpreter(std::string file_name = "<input>");

        void visit(const Integer_Expr& node) override;
        void visit(const Variable_Expr& node) override;
        void visit(const Input_Expr& node) override;
        void visit(const Unary_Expr& node) override;
        void visit(const Binary_Expr& node) override;

        void visit(const Assignment_Stmt& node) override;
        void visit(const Print_Stmt& node) override;
        void visit(const Block_Stmt& node) override;
        void visit(const If_Stmt& node) override;
        void visit(const While_Stmt& node) override;

        Interpreter(const Interpreter&) = delete;
        Interpreter& operator=(const Interpreter&) = delete;
        Interpreter(Interpreter&&) = delete;
        Interpreter& operator=(Interpreter&&) = delete;

        void run_code(const Node* program);
};

#endif
