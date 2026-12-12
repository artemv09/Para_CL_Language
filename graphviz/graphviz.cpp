#include "graphviz.hpp"
#include "ast.hpp"

#include <fstream>
#include <ostream>
#include <stdexcept>

namespace
{
const char* operator_name(Token_Type operation)
{
    switch (operation)
    {
        case Token_Type::Plus:
            return "+";
        case Token_Type::Minus:
            return "-";
        case Token_Type::Multiplic:
            return "*";
        case Token_Type::Division:
            return "/";
        case Token_Type::Percent:
            return "%";
        case Token_Type::Less:
            return "<";
        case Token_Type::LessEqual:
            return "<=";
        case Token_Type::Greater:
            return ">";
        case Token_Type::GreaterEqual:
            return ">=";
        case Token_Type::Equal:
            return "==";
        case Token_Type::NotEqual:
            return "!=";
        case Token_Type::LogicNo:
            return "!";
        case Token_Type::LogicAnd:
            return "&&";
        case Token_Type::LogicOr:
            return "||";
        case Token_Type::Assign:
            return "=";
        default:
            return "unknown";
    }
}
} // namespace

Graphviz_Writer::Graphviz_Writer(std::ostream& output): output(output)
{
}

void Graphviz_Writer::begin_graph()
{
    next_id = 0;
    output << "digraph AST {\n  node [shape=box];\n  ordering=out;\n";
}

std::size_t Graphviz_Writer::add_node(const std::string& label)
{
    const auto id = next_id++;
    output << "  node" << id << " [label=\"";
    for (char character : label)
    {
        switch (character)
        {
            case '\\':
                output << "\\\\";
                break;
            case '"':
                output << "\\\"";
                break;
            case '\n':
                output << "\\n";
                break;
            case '\r':
                output << "\\r";
                break;
            default:
                output << character;
                break;
        }
    }
    output << "\"];\n";
    return id;
}

void Graphviz_Writer::add_edge(std::size_t parent, std::size_t child)
{
    output << "  node" << parent << " -> node" << child << ";\n";
}

void Graphviz_Writer::end_graph()
{
    output << "}\n";
    if (!output)
    {
        throw std::runtime_error("Не удалось записать дерево Graphviz");
    }
}

Graphviz_Visitor::Graphviz_Visitor(Graphviz_Writer& writer): writer(writer)
{
}

void Graphviz_Visitor::visit(const Integer_Expr& node)
{
    result_id = writer.add_node("Integer_Expr\n" + std::to_string(node.value));
}

void Graphviz_Visitor::visit(const Variable_Expr& node)
{
    result_id = writer.add_node("Variable_Expr\n" + node.name);
}

void Graphviz_Visitor::visit(const Input_Expr&)
{
    result_id = writer.add_node("Input_Expr\n?");
}

void Graphviz_Visitor::visit(const Unary_Expr& node)
{
    const auto id = writer.add_node(std::string("Unary_Expr\n") + operator_name(node.operation));

    node.operand->accept(*this);
    writer.add_edge(id, result_id);
    result_id = id;
}

void Graphviz_Visitor::visit(const Binary_Expr& node)
{
    const auto id = writer.add_node(std::string("Binary_Expr\n") + operator_name(node.operation));

    node.left->accept(*this);
    writer.add_edge(id, result_id);
    node.right->accept(*this);
    writer.add_edge(id, result_id);
    result_id = id;
}

void Graphviz_Visitor::visit(const Assignment_Stmt& node)
{
    const auto id = writer.add_node("Assignment_Stmt\n=");

    node.target->accept(*this);
    writer.add_edge(id, result_id);
    node.expression->accept(*this);
    writer.add_edge(id, result_id);
    result_id = id;
}

void Graphviz_Visitor::visit(const Print_Stmt& node)
{
    const auto id = writer.add_node("Print_Stmt\nprint");

    node.expression->accept(*this);
    writer.add_edge(id, result_id);
    result_id = id;
}

void Graphviz_Visitor::visit(const Block_Stmt& node)
{
    const auto id = writer.add_node("Block_Stmt\n{}");

    for (const auto& statement : node.statements)
    {
        statement->accept(*this);
        writer.add_edge(id, result_id);
    }
    result_id = id;
}

void Graphviz_Visitor::visit(const If_Stmt& node)
{
    const auto id = writer.add_node("If_Stmt\nif");

    node.condition->accept(*this);
    writer.add_edge(id, result_id);
    node.body->accept(*this);
    writer.add_edge(id, result_id);
    if (node.alternative)
    {
        node.alternative->accept(*this);
        writer.add_edge(id, result_id);
    }
    result_id = id;
}

void Graphviz_Visitor::visit(const While_Stmt& node)
{
    const auto id = writer.add_node("While_Stmt\nwhile");

    node.condition->accept(*this);
    writer.add_edge(id, result_id);
    node.body->accept(*this);
    writer.add_edge(id, result_id);
    result_id = id;
}

void write_dot(const Node* root, std::ostream& output)
{
    Graphviz_Writer writer(output);
    Graphviz_Visitor visitor(writer);

    writer.begin_graph();
    root->accept(visitor);
    writer.end_graph();
}

void dump_graphviz(const Node* root, const std::filesystem::path& source)
{
    const std::filesystem::path directory = "graphviz";
    std::filesystem::create_directories(directory);
    const auto name = (source.extension() == ".pcl") ? source.stem() : source.filename();
    auto dot_path = directory / name;
    dot_path += ".dot";
    std::ofstream file(dot_path);

    if (!file)
    {
        throw std::runtime_error("Не удалось открыть " + dot_path.string());
    }

    write_dot(root, file);
    file.close();

    run_graphviz_dot(dot_path);

    if (!file)
    {
        throw std::runtime_error("Не удалось сохранить " + dot_path.string());
    }

    return;
}

void run_graphviz_dot(const::std::filesystem::path& name)
{
    auto imagePath = name;
    imagePath.replace_extension(".svg");
    std::string command = "dot -Tsvg \"" + name.string() + "\" -o \"" + imagePath.string() + "\"";
    int resulte = std::system(command.c_str());

    if (resulte != 0)
    {
        throw std::runtime_error("Не удалось создать картинку графа из файла " + name.string());
    }
}
