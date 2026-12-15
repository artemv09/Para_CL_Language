#include "llvm_output.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>

#include <llvm/IR/Module.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Program.h>
#include <llvm/Support/ToolOutputFile.h>

LLVM_Output::LLVM_Output(const std::filesystem::path& source)
    : ir_path(std::filesystem::path("build") / source.filename()),
      executable_path(std::filesystem::path(".") / source.stem())
{
    ir_path.replace_extension(".ll");
}

void LLVM_Output::write_ir(const llvm::Module& module) const
{
    std::error_code error;
    llvm::ToolOutputFile file(ir_path.string(), error, llvm::sys::fs::OF_None);
    if (error)
    {
        throw std::system_error(error, ir_path.string());
    }

    auto& output = file.os();
    module.print(output, nullptr);
    output.close();

    if (output.has_error())
    {
        error = output.error();
        output.clear_error();
        throw std::system_error(error, ir_path.string());
    }
    file.keep();
}

void LLVM_Output::create_exe() const
{
    const auto clang = llvm::sys::findProgramByName("clang++-18");
    if (!clang)
    {
        throw std::system_error(clang.getError(), "Не удалось найти clang++-18");
    }

    const auto input = ir_path.string();
    const auto output = executable_path.string();
    const llvm::StringRef args[] = {*clang, input, "build/libparacl_runtime.a", "-o", output};
    std::string message_error;
    
    const int result = llvm::sys::ExecuteAndWait(*clang, args, std::nullopt, {}, 0, 0, &message_error);

    if (result != 0)
    {
        if (message_error.empty())
        {
            message_error = "код завершения " + std::to_string(result);
        }
        throw std::runtime_error("Не удалось создать исполняемый файл " + output + " (" + message_error + ")");
    }
}
