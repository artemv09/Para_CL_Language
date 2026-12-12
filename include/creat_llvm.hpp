#ifndef CREAT_LLVM_HPP_
#define CREAT_LLVM_HPP_

#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/ToolOutputFile.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/FileSystem.h>

#include "ast.hpp"
#include "lexer.hpp"
#include "ast_visitor.hpp"

class LLVM_Visitor : public AST_Visitor
{
    private:
        const std::string file_name;
        std::error_code file_error;
        llvm::ToolOutputFile ir_file;

        llvm::LLVMContext context;
        llvm::Module module;
        llvm::IRBuilder<> builder;

        std::vector<std::unordered_map<std::string, llvm::AllocaInst*>> scopes;
        llvm::Value* result_value = nullptr;

        llvm::AllocaInst* find_variable(const std::string& name) const;
        void assign_variable(const std::string& name, llvm::Value* value);
        void simplification_logical_operation(const Binary_Expr& node, llvm::Value* left);
        void error_report_if(llvm::Value* flag, const Source_Location& location, const std::string& message);
        llvm::Value* check(llvm::Intrinsic::ID operation, llvm::Value* left, llvm::Value* right,
                           const Source_Location& location, const std::string& message);
        void error(const Source_Location& location, const std::string& message) const;
        void create_exe();

    public:
        explicit LLVM_Visitor(const std::string& file_name);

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

        void creat_llvm(const Node* program);
};

#endif
