#ifndef SEMANTIC_ANALYZER_HPP_
#define SEMANTIC_ANALYZER_HPP_

#include "ast.hpp"
#include "ast_visitor.hpp"

#include <vector>
#include <unordered_set>
#include <string>
#include <utility>

class Segmantic_Analiz : public AST_Visitor
{
    private:
        std::string file_name;
        std::vector<std::unordered_set<std::string>> scopes;
        bool can_declare_variables = true;

        bool checking_presence_advance(const std::string& name) const;
        void check_without_declarations(const Expr& expression);
        void declare_if_unknown(const std::string& name, const Source_Location& location);
        void error_undeclared(const std::string& name, const Source_Location& location, const std::string& message) const;

    public:
        Segmantic_Analiz(std::string file_name): file_name(std::move(file_name))
        {
        }

        Segmantic_Analiz(const Segmantic_Analiz&) = delete;
        Segmantic_Analiz& operator=(const Segmantic_Analiz&) = delete;
        Segmantic_Analiz(Segmantic_Analiz&&) = delete;
        Segmantic_Analiz& operator=(Segmantic_Analiz&&) = delete;

        void segmantic_check(const Node* node);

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
};

#endif
