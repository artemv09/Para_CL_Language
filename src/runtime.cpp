#include <cstdint>
#include <cstdlib>
#include <iostream>

extern "C" std::int64_t read_value_consol()
{
    std::int64_t value;
    if (!(std::cin >> value))
    {
        std::cerr << "ошибка ввода целого числа\n";
        std::exit(EXIT_FAILURE);
    }
    return value;
}

extern "C" void out_console(std::int64_t value)
{
    std::cout << value << '\n';
}