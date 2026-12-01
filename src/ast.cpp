#include "ast.hpp"

#include "ast_visitor.hpp"
#include <utility>

Node::Node(Source_Location location, Node_Type node_type)
    : location(location), node_type(node_type)
{
}

Integer_Expr::Integer_Expr(Source_Location location, std::int64_t value)
    : Expr(location, Node_Type::Integer), value(value)
{
}

void Integer_Expr::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Variable_Expr::Variable_Expr(Source_Location location, std::string name)
    : Expr(location, Node_Type::Variable), name(std::move(name))
{
}

void Variable_Expr::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Input_Expr::Input_Expr(Source_Location location)
    : Expr(location, Node_Type::Input)
{
}

void Input_Expr::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Unary_Expr::Unary_Expr(Source_Location location, Token_Type operation, std::unique_ptr<Expr> operand)
    : Expr(location, Node_Type::Unary), operation(operation), operand(std::move(operand))
{
}

void Unary_Expr::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Binary_Expr::Binary_Expr(Source_Location location, Token_Type operation, std::unique_ptr<Expr> left, std::unique_ptr<Expr> right)
    : Expr(location, Node_Type::Binary), operation(operation), left(std::move(left)), right(std::move(right))
{
}

void Binary_Expr::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Assignment_Stmt::Assignment_Stmt(Source_Location location, std::unique_ptr<Variable_Expr> target, std::unique_ptr<Expr> expression)
    : Stmt(location, Node_Type::Assignment), target(std::move(target)), expression(std::move(expression))
{
}

void Assignment_Stmt::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Print_Stmt::Print_Stmt(Source_Location location, std::unique_ptr<Expr> expression)
    : Stmt(location, Node_Type::Print), expression(std::move(expression))
{
}

void Print_Stmt::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

Block_Stmt::Block_Stmt(Source_Location location)
    : Stmt(location, Node_Type::Block)
{
}

void Block_Stmt::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

If_Stmt::If_Stmt(Source_Location location, std::unique_ptr<Expr> condition, std::unique_ptr<Stmt> body, std::unique_ptr<Stmt> alternative)
    : Stmt(location, Node_Type::If), condition(std::move(condition)), body(std::move(body)), alternative(std::move(alternative))
{
}

void If_Stmt::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}

While_Stmt::While_Stmt(Source_Location location, std::unique_ptr<Expr> condition, std::unique_ptr<Block_Stmt> body)
    : Stmt(location, Node_Type::While), condition(std::move(condition)), body(std::move(body))
{
}

void While_Stmt::accept(AST_Visitor& visitor) const
{
    visitor.visit(*this);
}
