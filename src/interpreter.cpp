#include "interpreter.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

Interpreter::Interpreter(std::string file_name): file_name(std::move(file_name)), input(std::cin), output(std::cout)
{
}

void Interpreter::error(const Source_Location& location, const std::string& message) const
{
    const Diagnostic diagnostic{location, message};
    throw std::runtime_error(diagnostic.format(file_name));
}

void Interpreter::run_code(const Node* program)
{
    program->accept(*this);
}

std::int64_t Interpreter::evaluate(const Expr& node)
{
    node.accept(*this);
    return result_value;
}

bool Interpreter::condition(const Expr& expression)
{
    return evaluate(expression) != 0;
}

void Interpreter::visit(const Integer_Expr& node)
{
    result_value = node.value;
}

void Interpreter::visit(const Variable_Expr& node)
{
    result_value = read_variable(node);
}

void Interpreter::visit(const Input_Expr& node)
{
    if (!(input >> result_value))
    {
        error(node.location, "ошибка ввода целого числа");
    }
}

void Interpreter::visit(const Unary_Expr& node)
{
    const auto operand = evaluate(*node.operand);
    switch (node.operation)
    {
        case Token_Type::LogicNo:
            result_value = (operand == 0);
            return;
        case Token_Type::Plus:
            result_value = operand;
            return;
        case Token_Type::Minus:
            if (operand == std::numeric_limits<std::int64_t>::min())
            {
                error(node.location, "переполнение int64_t при смене знака");
            }
            result_value = -operand;
            return;
        default:
            error(node.location, "несуществующая унарная операция");
    }
}

void Interpreter::visit(const Binary_Expr& node)
{
    if (node.operation == Token_Type::Assign)
    {
        const auto& target = dynamic_cast<const Variable_Expr&>(*node.left);
        const auto value = evaluate(*node.right);
        assign_variable(target.name, value);
        result_value = value;
        return;
    }

    const auto left = evaluate(*node.left);
    if (node.operation == Token_Type::LogicAnd)
    {
        result_value = (left != 0) && condition(*node.right);
        return;
    }
    if (node.operation == Token_Type::LogicOr)
    {
        result_value = (left != 0) || condition(*node.right);
        return;
    }

    const auto right = evaluate(*node.right);
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();

    switch (node.operation)
    {
        case Token_Type::Plus:
            if ((right > 0 && left > maximum - right) || (right < 0 && left < minimum - right))
            {
                error(node.location, "переполнение int64_t при сложении");
            }
            result_value = left + right;
            return;
        case Token_Type::Minus:
            if ((right > 0 && left < minimum + right) || (right < 0 && left > maximum + right))
            {
                error(node.location, "переполнение int64_t при вычитании");
            }
            result_value = left - right;
            return;
        case Token_Type::Multiplic:
            if ((left > 0 && right > 0 && left > maximum / right) ||
                (left > 0 && right < 0 && right < minimum / left) ||
                (left < 0 && right > 0 && left < minimum / right) ||
                (left < 0 && right < 0 && left < maximum / right))
            {
                error(node.location, "переполнение int64_t при умножении");
            }
            result_value = left * right;
            return;
        case Token_Type::Division:
        case Token_Type::Percent:
            if (right == 0)
            {
                error(node.location, "деление на ноль");
            }
            if (left == minimum && right == -1)
            {
                error(node.location, "переполнение int64_t при делении или вычислении остатка");
            }
            result_value = (node.operation == Token_Type::Division) ? left / right : left % right;
            return;
        case Token_Type::Less:
            result_value = left < right;
            return;
        case Token_Type::LessEqual:
            result_value = left <= right;
            return;
        case Token_Type::Greater:
            result_value = left > right;
            return;
        case Token_Type::GreaterEqual:
            result_value = left >= right;
            return;
        case Token_Type::Equal:
            result_value = left == right;
            return;
        case Token_Type::NotEqual:
            result_value = left != right;
            return;
        default:
            error(node.location, "несуществующая бинарная операция");
    }
}

void Interpreter::visit(const Assignment_Stmt& node)
{
    const auto value = evaluate(*node.expression);
    assign_variable(node.target->name, value);
}

void Interpreter::visit(const Print_Stmt& node)
{
    output << evaluate(*node.expression) << '\n';
}

void Interpreter::visit(const Block_Stmt& node)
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

void Interpreter::visit(const If_Stmt& node)
{
    if (condition(*node.condition))
    {
        node.body->accept(*this);
    }
    else if (node.alternative)
    {
        node.alternative->accept(*this);
    }
}

void Interpreter::visit(const While_Stmt& node)
{
    while (condition(*node.condition))
    {
        node.body->accept(*this);
    }
}

void Interpreter::assign_variable(const std::string& name, std::int64_t value)
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
    {
        auto variable = scope->find(name);

        if (variable != scope->end())
        {
            variable->second = value;
            return;
        }
    }

    scopes.back().emplace(name, value);
}

std::int64_t Interpreter::read_variable(const Variable_Expr& variable) const
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
    {
        const auto found = scope->find(variable.name);

        if (found != scope->end())
        {
            return found->second;
        }
    }

    error(variable.location, "Переменная '" + variable.name + "' не объявлена");
}
