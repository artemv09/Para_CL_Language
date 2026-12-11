#include "graphviz.hpp"
#include "interpreter.hpp"
#include "parser.hpp"
#include "semantic_analyzer.hpp"
#include "creat_llvm.hpp"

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

        //Interpreter interpreter(file_name);
        //interpreter.run_code(program.get());

        LLVM_Visitor llvm_vizor(file_name);
        llvm_vizor.creat_llvm(program.get());

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
