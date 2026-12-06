#ifndef CREAT_LLVM_HPP_
#define CREAT_LLVM_HPP_

#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include "ast.hpp"
#include "lexer.hpp"
#include "ast_visitor.hpp"

class LLVM_Visitor : public AST_Visitor
{
    private:
        llvm::LLVMContext context;
        llvm::Module module;
        llvm::IRBuilder<> builer;

        std::vector<std::unordered_map<std::string, llvm::AllocaInst*> scopes;
        llvm::Value* result_value = nullptr;

    public:
        explicit LLVM_Visitor();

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

        LLVM_Visitor(const LLVM_Visitor&) = delete;
        LLVM_Visitor& operator=(const LLVM_Visitor&) = delete;
        LLVM_Visitor(LLVM_Visitor&&) = delete;
        LLVM_Visitor& operator=(LLVM_Visitor&&) = delete;

        bool creat_llvm(const Node* program);
};

#endif