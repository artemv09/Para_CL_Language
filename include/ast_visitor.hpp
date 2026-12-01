#ifndef AST_VISITOR_HPP_
#define AST_VISITOR_HPP_

#include "ast.hpp"

class AST_Visitor
{
    public:
        virtual void visit(const Integer_Expr& node) = 0;
        virtual void visit(const Variable_Expr& node) = 0;
        virtual void visit(const Input_Expr& node) = 0;
        virtual void visit(const Unary_Expr& node) = 0;
        virtual void visit(const Binary_Expr& node) = 0;

        virtual void visit(const Assignment_Stmt& node) = 0;
        virtual void visit(const Print_Stmt& node) = 0;
        virtual void visit(const Block_Stmt& node) = 0;
        virtual void visit(const If_Stmt& node) = 0;
        virtual void visit(const While_Stmt& node) = 0;

        virtual ~AST_Visitor() = default;
};

#endif
