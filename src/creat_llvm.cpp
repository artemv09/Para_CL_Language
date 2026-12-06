#include "creat_llvm.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

explicit LLVM_Visitor::LLVM_Visitor(): context(), module("paracl", context), builder(context)
{
}

bool LLVM_Visitor::creat_llvm(const Node* program)
{
    program->accept(*this);
}

void LLVM_Visitor::visit(const Integer_Expr& node)
{
    resulte_value = llvm::ConstantInt::getSigned(llvm::Type::getInt64Ty(context), node.value);
} 

void LLVM_Visitor::visit(const Variable_Expr& node)
{
    llvm::AllocaInst* address = find_variable(node.name);
    if (!address)
    {
        throw std::logic_error("Не найдена переменная " + node.name);
    }

    result_value = builder.CreateLoad(builder.getInt64Ty(), address, node.name);
}

void LLVM_Visitor::visit(const Input_Expr& node) 
{
    auto* type_func = llvm::FuctionType::get(builder.getInt64Ty(), false);
    auto func = module.getOrInsertFunction("read_value_consol", type_func);

    result_value = builder.CreateCall(func, {}, "input");
}

void LLVM_Visitor::visit(const Unary_Expr& node)
{

}

void LLVM_Visitor::visit(const Binary_Expr& node)
{
} 

void LLVM_Visitor::visit(const Assignment_Stmt& node)
{
    node.expression->accept(*this);
    llvm::Value* value = result_value;

    const std::string& name = node.target->name;
    llvm::AllocaInst* address = find_variable(name);

    if (!address)
    {
        auto& entry = builder.GetInsertBlock()->getParent()->getEntryBlock();
        llvm::IRBuilder<> entry_builder(&entry, entry.begin());

        address = entry_builder.CreateAlloca(builder.getInt64Ty(), nullptr, name + ".addr");
        scopes.back().emplace(name, address);
    }

    builder.CreateStore(value, address);
} 

void LLVM_Visitor::visit(const Print_Stmt& node)
{

} 

void LLVM_Visitor::visit(const Block_Stmt& node)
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

void LLVM_Visitor::visit(const If_Stmt& node)
{

}

void LLVM_Visitor::visit(const While_Stmt& node)
{

}

llvm::AllocaInst* LLVM_Visitor::find_varible(const std::string name)
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
        {
            const auto found = scope->find(variable.name);

            if (found != scope->end())
            {
                return found->second;
            }
        }
    return nullptr;
}