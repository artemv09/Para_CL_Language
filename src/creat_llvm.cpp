#include "creat_llvm.hpp"

#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include <cstdlib>

namespace
{
std::string make_ir_path(const std::string& file_name)
{
    auto name = std::filesystem::path(file_name).filename();
    name.replace_extension(".ll");
    return (std::filesystem::path("build") / name).string();
}
} // namespace

LLVM_Visitor::LLVM_Visitor(const std::string& file_name): 
    file_name(file_name),
    ir_file(make_ir_path(file_name), file_error, llvm::sys::fs::OF_None),
    module("paracl", context), builder(context)
{
    if (file_error)
    {
        throw std::system_error(file_error, ir_file.getFilename().str());
    }

    module.setSourceFileName(file_name);
    module.setTargetTriple("x86_64-pc-linux-gnu");
}

void LLVM_Visitor::creat_llvm(const Node* program)
{
    builder.ClearInsertionPoint();
    result_value = nullptr;
    if (auto* previous = module.getFunction("main"))
    {
        previous->eraseFromParent();
    }

    auto* type = llvm::FunctionType::get(builder.getInt32Ty(), false);
    auto* function = llvm::Function::Create(type, llvm::Function::ExternalLinkage, "main", module);
    builder.SetInsertPoint(llvm::BasicBlock::Create(context, "entry", function));
    program->accept(*this);

    builder.CreateRet(builder.getInt32(0));
    if (llvm::verifyModule(module, &llvm::errs()))
    {
        throw std::runtime_error("LLVM-модуль не прошёл проверку");
    }

    auto& output = ir_file.os();
    module.print(output, nullptr);
    output.close();

    ir_file.keep();

    create_exe();
}

void LLVM_Visitor::create_exe()
{
    auto name = (std::filesystem::path(file_name).filename()).stem().string();
    std::string command = "clang++-18 " + ir_file.getFilename().str() + " build/libparacl_runtime.a -o ./" + name;
    int resulte = std::system(command.c_str());

    if(resulte != 0)
    {
        throw std::runtime_error("Не удалось создать испоняемый файл из " + file_name);
    }
}

void LLVM_Visitor::visit(const Integer_Expr& node)
{
    result_value = llvm::ConstantInt::getSigned(llvm::Type::getInt64Ty(context), node.value);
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
    const Diagnostic diagnostic{node.location, "ошибка ввода целого числа"};
    auto* message = builder.CreateGlobalStringPtr(diagnostic.format(module.getSourceFileName()));
    auto* type_func = llvm::FunctionType::get(builder.getInt64Ty(), {builder.getPtrTy()}, false);
    auto func = module.getOrInsertFunction("read_value_consol", type_func);

    result_value = builder.CreateCall(func, {message}, "input");
}

void LLVM_Visitor::visit(const Unary_Expr& node)
{
    node.operand->accept(*this);
    switch (node.operation)
    {
        case Token_Type::LogicNo:
        {
            llvm::Value* is_zero = builder.CreateICmpEQ(result_value, builder.getInt64(0));
            result_value = builder.CreateZExt(is_zero, builder.getInt64Ty());
            return;
        }
        case Token_Type::Plus:
        {
            return;
        }
        case Token_Type::Minus:
        {
            llvm::Value* equal_min = builder.CreateICmpEQ(result_value, builder.getInt64(std::numeric_limits<std::int64_t>::min()), "equal_min");
            error_report_if(equal_min, node.location, "переполнение int64_t при смене знака");
            result_value = builder.CreateNeg(result_value, "neg");
            return;
        }
        default:
        {
            error(node.location, "несуществующая унарная операция");
        }
    }
}

void LLVM_Visitor::visit(const Binary_Expr& node)
{
    if (node.operation == Token_Type::Assign)
    {
        const auto& target = dynamic_cast<const Variable_Expr&>(*node.left);
        node.right->accept(*this);
        assign_variable(target.name, result_value);
        return;
    }

    node.left->accept(*this);
    llvm::Value* left = result_value;
    if (node.operation == Token_Type::LogicAnd || node.operation == Token_Type::LogicOr)
    {
        simplification_logical_operation(node, left);
        return;
    }

    node.right->accept(*this);
    llvm::Value* right = result_value;
    llvm::CmpInst::Predicate predicate;

    switch (node.operation)
    {
        case Token_Type::Plus:
            result_value = check(llvm::Intrinsic::sadd_with_overflow, left, right, node.location, "переполнение int64_t при сложении");
            return;
        case Token_Type::Minus:
            result_value = check(llvm::Intrinsic::ssub_with_overflow, left, right, node.location, "переполнение int64_t при вычитании");
            return;
        case Token_Type::Multiplic:
            result_value = check(llvm::Intrinsic::smul_with_overflow, left, right, node.location, "переполнение int64_t при умножении");
            return;
        case Token_Type::Division:
        case Token_Type::Percent:
        {
            auto* is_zero = builder.CreateICmpEQ(right, builder.getInt64(0));
            error_report_if(is_zero, node.location, "деление на ноль");

            auto* minimum = llvm::ConstantInt::getSigned(builder.getInt64Ty(), std::numeric_limits<std::int64_t>::min());
            auto* is_minimum = builder.CreateICmpEQ(left, minimum);
            auto* is_minus_one = builder.CreateICmpEQ(right, builder.getInt64(-1));
            auto* overflow = builder.CreateAnd(is_minimum, is_minus_one);
            error_report_if(overflow, node.location, "переполнение int64_t при делении или вычислении остатка");

            if (node.operation == Token_Type::Division)
            {
                result_value = builder.CreateSDiv(left, right);
            }
            else
            {
                result_value = builder.CreateSRem(left, right);
            }
            return;
        }
        case Token_Type::Less:
            predicate = llvm::CmpInst::ICMP_SLT;
            break;
        case Token_Type::LessEqual:
            predicate = llvm::CmpInst::ICMP_SLE;
            break;
        case Token_Type::Greater:
            predicate = llvm::CmpInst::ICMP_SGT;
            break;
        case Token_Type::GreaterEqual:
            predicate = llvm::CmpInst::ICMP_SGE;
            break;
        case Token_Type::Equal:
            predicate = llvm::CmpInst::ICMP_EQ;
            break;
        case Token_Type::NotEqual:
            predicate = llvm::CmpInst::ICMP_NE;
            break;
        default:
            error(node.location, "несуществующая бинарная операция");
            return;
    }

    auto* comparison = builder.CreateICmp(predicate, left, right);
    result_value = builder.CreateZExt(comparison, builder.getInt64Ty());
}

void LLVM_Visitor::visit(const Assignment_Stmt& node)
{
    node.expression->accept(*this);
    assign_variable(node.target->name, result_value);
} 

void LLVM_Visitor::visit(const Print_Stmt& node)
{
    node.expression->accept(*this);
    auto* type = llvm::FunctionType::get(builder.getVoidTy(), {builder.getInt64Ty()}, false);
    auto out_console = module.getOrInsertFunction("out_console", type);
    builder.CreateCall(out_console, {result_value});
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
    auto* function = builder.GetInsertBlock()->getParent();
    auto* if_block = llvm::BasicBlock::Create(context, "if", function);
    auto* else_block = llvm::BasicBlock::Create(context, "else", function);
    auto* end_block = llvm::BasicBlock::Create(context, "end", function);

    node.condition->accept(*this);

    llvm::Value* condion = builder.CreateICmpNE(result_value, builder.getInt64(0));
    builder.CreateCondBr(condion, if_block, else_block);

    builder.SetInsertPoint(if_block);
    node.body->accept(*this);
    builder.CreateBr(end_block);

    builder.SetInsertPoint(else_block);
    if (node.alternative)
    {
        node.alternative->accept(*this);
    }
    builder.CreateBr(end_block);

    builder.SetInsertPoint(end_block);

}

void LLVM_Visitor::visit(const While_Stmt& node)
{
    auto* function = builder.GetInsertBlock()->getParent();
    auto* condition_block = llvm::BasicBlock::Create(context, "condition", function);
    auto* body_block = llvm::BasicBlock::Create(context, "body", function);
    auto* end_block = llvm::BasicBlock::Create(context, "end", function);

    builder.CreateBr(condition_block);

    builder.SetInsertPoint(condition_block);
    node.condition->accept(*this);
    llvm::Value* condition = builder.CreateICmpNE(result_value, builder.getInt64(0));
    builder.CreateCondBr(condition, body_block, end_block);

    builder.SetInsertPoint(body_block);
    node.body->accept(*this);
    builder.CreateBr(condition_block);

    builder.SetInsertPoint(end_block);
}

llvm::AllocaInst* LLVM_Visitor::find_variable(const std::string& name) const
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
        {
            const auto found = scope->find(name);

            if (found != scope->end())
            {
                return found->second;
            }
        }
    return nullptr;
}

void LLVM_Visitor::error(const Source_Location& location, const std::string& message) const
{
    const Diagnostic diagnostic{location, message};
    throw std::runtime_error(diagnostic.format(module.getSourceFileName()));
}

void LLVM_Visitor::assign_variable(const std::string& name, llvm::Value* value)
{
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

llvm::Value* LLVM_Visitor::check(llvm::Intrinsic::ID operation, llvm::Value* left, llvm::Value* right,
                   const Source_Location& location, const std::string& message)
{
    auto* pair = builder.CreateBinaryIntrinsic(operation, left, right);
    auto* overflow = builder.CreateExtractValue(pair, 1);
    error_report_if(overflow, location, message);

    return builder.CreateExtractValue(pair, 0);
    
}

void LLVM_Visitor::error_report_if(llvm::Value* flag, const Source_Location& location, const std::string& message)
{
    auto* now_func = builder.GetInsertBlock()->getParent();
    auto* faild_block = llvm::BasicBlock::Create(context, "faild_block", now_func); 
    auto* next_block = llvm::BasicBlock::Create(context, "next_block", now_func);

    builder.CreateCondBr(flag, faild_block, next_block);

    builder.SetInsertPoint(faild_block);

    const Diagnostic diagnostic{location, message};
    auto* error_text = builder.CreateGlobalStringPtr(diagnostic.format(module.getSourceFileName()));
    auto* type = llvm::FunctionType::get(builder.getVoidTy(), {builder.getPtrTy()}, false);
    auto report = module.getOrInsertFunction("report_runtime_error", type);
    builder.CreateCall(report, {error_text});

    builder.CreateRet(builder.getInt32(1));

    builder.SetInsertPoint(next_block);
}

void LLVM_Visitor::simplification_logical_operation(const Binary_Expr& node, llvm::Value* left)
{
    auto* function = builder.GetInsertBlock()->getParent();
    auto* zero_block = llvm::BasicBlock::Create(context, "logic_zero", function);
    auto* no_zero_block = llvm::BasicBlock::Create(context, "logic_nonzero", function);
    auto* end_block = llvm::BasicBlock::Create(context, "logic_end", function);

    auto* is_zero = builder.CreateICmpEQ(left, builder.getInt64(0));

    builder.CreateCondBr(is_zero, zero_block, no_zero_block);

    builder.SetInsertPoint(end_block);
    auto* answer = builder.CreatePHI(builder.getInt1Ty(), 2);

    if (node.operation == Token_Type::LogicAnd)
    {
        builder.SetInsertPoint(zero_block);
        answer->addIncoming(builder.getFalse(), zero_block);
        builder.CreateBr(end_block);

        builder.SetInsertPoint(no_zero_block);
        node.right->accept(*this);
        auto* right_true = builder.CreateICmpNE(result_value, builder.getInt64(0));
        answer->addIncoming(right_true, builder.GetInsertBlock());
        builder.CreateBr(end_block);
    }
    else
    {
        builder.SetInsertPoint(zero_block);
        node.right->accept(*this);
        auto* right_true = builder.CreateICmpNE(result_value, builder.getInt64(0));
        answer->addIncoming(right_true, builder.GetInsertBlock());
        builder.CreateBr(end_block);

        builder.SetInsertPoint(no_zero_block);
        answer->addIncoming(builder.getTrue(), no_zero_block);
        builder.CreateBr(end_block);
    }

    builder.SetInsertPoint(end_block);
    result_value = builder.CreateZExt(answer, builder.getInt64Ty());
}
