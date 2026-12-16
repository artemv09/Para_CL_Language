#include "semantic_analyzer.hpp"

#include <stdexcept>

void Segmantic_Analiz::segmantic_check(const Node* node)
{
    node->accept(*this);
}

void Segmantic_Analiz::visit(const Integer_Expr&)
{
}

void Segmantic_Analiz::visit(const Variable_Expr& node)
{
    if (!checking_presence_advance(node.name))
    {
        error_undeclared(node.name, node.location, "' is not declared");
    }
}

void Segmantic_Analiz::visit(const Input_Expr&)
{
}

void Segmantic_Analiz::visit(const Unary_Expr& node)
{
    node.operand->accept(*this);
}

void Segmantic_Analiz::visit(const Binary_Expr& node)
{
    if (node.operation == Token_Type::Assign)
    {
        node.right->accept(*this);
        const auto& target = dynamic_cast<const Variable_Expr&>(*node.left);
        declare_if_unknown(target.name, target.location);
        return;
    }

    node.left->accept(*this);
    if (node.operation != Token_Type::LogicAnd && node.operation != Token_Type::LogicOr)
    {
        node.right->accept(*this);
        return;
    }

    check_without_declarations(*node.right);
}

void Segmantic_Analiz::check_without_declarations(const Expr& expression)
{
    const bool previous = can_declare_variables;
    can_declare_variables = false;
    try
    {
        expression.accept(*this);
    }
    catch (...)
    {
        can_declare_variables = previous;
        throw;
    }
    can_declare_variables = previous;
}

void Segmantic_Analiz::visit(const Assignment_Stmt& node)
{
    node.expression->accept(*this);
    declare_if_unknown(node.target->name, node.target->location);
}

void Segmantic_Analiz::visit(const Print_Stmt& node)
{
    node.expression->accept(*this);
}

void Segmantic_Analiz::visit(const Block_Stmt& node)
{
    scopes.emplace_back();
    try
    {
        for (const auto& statement : node.statements)
        {
            statement->accept(*this);
        }
    }
    catch (...)
    {
        scopes.pop_back();
        throw;
    }
    scopes.pop_back();
}

void Segmantic_Analiz::visit(const If_Stmt& node)
{
    node.condition->accept(*this);
    node.body->accept(*this);
    const Stmt* alternative = node.alternative.get();
    
    while (const auto* branch = dynamic_cast<const If_Stmt*>(alternative))
    {
        check_without_declarations(*branch->condition);
        branch->body->accept(*this);
        alternative = branch->alternative.get();
    }

    if (alternative)
    {
        alternative->accept(*this);
    }
}

void Segmantic_Analiz::visit(const While_Stmt& node)
{
    node.condition->accept(*this);
    node.body->accept(*this);
}

void Segmantic_Analiz::declare_if_unknown(const std::string& name, const Source_Location& location)
{
    if (checking_presence_advance(name))
    {
        return;
    }

    if (!can_declare_variables)
    {
        error_undeclared(name, location, "' must be declared before assignment in this expression");
    }

    scopes.back().insert(name);
}

bool Segmantic_Analiz::checking_presence_advance(const std::string& name) const
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
    {
        if (scope->find(name) != scope->end())
        {
            return true;
        }
    }

    return false;
}

void Segmantic_Analiz::error_undeclared(const std::string& name, const Source_Location& location, const std::string& message) const
{
    const Diagnostic diagnostic{location, "variable '" + name + message};

    throw std::runtime_error(diagnostic.format(file_name));
}
