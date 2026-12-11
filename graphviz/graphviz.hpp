#ifndef GRAPHVIZ_HPP_
#define GRAPHVIZ_HPP_

#include "ast_visitor.hpp"

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <string>
#include <cstdlib>

class Node;

class Graphviz_Writer
{
    private:
        std::ostream& output;
        std::size_t next_id = 0;

    public:
        explicit Graphviz_Writer(std::ostream& output);

        void begin_graph();
        void end_graph();
        void add_edge(std::size_t parent, std::size_t child);
        std::size_t add_node(const std::string& label);
};

class Graphviz_Visitor : public AST_Visitor
{
    private:
        Graphviz_Writer& writer;

        std::size_t result_id = 0;

    public:
        explicit Graphviz_Visitor(Graphviz_Writer& writer);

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

void write_dot(const Node* root, std::ostream& output);
void dump_graphviz(const Node* root, const std::filesystem::path& source);
void run_graphviz_dot(const::std::filesystem::path& name);

#endif
