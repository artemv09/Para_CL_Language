#ifndef LLVM_OUTPUT_HPP_
#define LLVM_OUTPUT_HPP_

#include <filesystem>
#include <iostream>
namespace llvm
{
class Module;
}

class LLVM_Output
{
    private:
        std::filesystem::path ir_path;
        std::filesystem::path executable_path;

    public:
        explicit LLVM_Output(const std::filesystem::path& source);

        void write_ir(const llvm::Module& module) const;
        void create_exe() const;
};

#endif
