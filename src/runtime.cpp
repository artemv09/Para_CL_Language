#include <cstdint>
#include <cstdlib>
#include <iostream>

extern "C" void report_runtime_error(const char* message)
{
    std::cerr << message << '\n';
}

extern "C" std::int64_t read_value_consol(const char* error_message)
{
    std::int64_t value;
    if (!(std::cin >> value))
    {
        report_runtime_error(error_message);
        std::exit(EXIT_FAILURE);
    }
    return value;
}

extern "C" void out_console(std::int64_t value)
{
    std::cout << value << '\n';
}
