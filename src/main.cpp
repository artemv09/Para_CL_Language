#include "graphviz.hpp"
#include "parser.hpp"
#include "semantic_analyzer.hpp"
#include "creat_llvm.hpp"
#include "llvm_output.hpp"

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    if (argc != 2) //boost;;program_option
    {
        std::cerr << "ошибка в колличестве переданных аргументов\n";
        return 1;
    }

    try
    {
        const std::string file_name = argv[1];
        Lexer lexer(file_name);
        Parser parser(lexer, file_name);
        const auto program = parser.parse_program();

        Segmantic_Analiz analyzer(file_name);
        analyzer.segmantic_check(program.get());

        dump_graphviz(program.get(), file_name);

        LLVM_Visitor visitor(file_name);
        visitor.generate(*program);

        const LLVM_Output output(file_name);
        output.write_ir(visitor.get_module());
        output.create_exe();

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
