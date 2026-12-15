# ParaCL

ParaCL — компилятор языка с целыми числами, переменными, арифметикой и сравнениями. Он поддерживает ветвления `if / else if / else`, циклы `while` и блоки со своей областью видимости. Оператор `?` читает число, а `print` выводит значение выражения.

Нужны CMake 3.16 или новее, компилятор C++20, LLVM 23.1 с заголовочными файлами, Clang 23 и Graphviz. Команды для обоих режимов выполняйте из корня проекта.

Для Ubuntu 24.04 пакеты `llvm-23-dev` и `clang-23` доступны в [репозитории LLVM](https://apt.llvm.org/). Для нестандартной установки при конфигурации можно передать `-DLLVM_DIR=/путь/к/lib/cmake/llvm`.

## Запуск программы

Соберите компилятор в каталоге `build`.

```sh
cmake -S . -B build -DBUILD_RUN_PROGRAM=ON -DBUILD_TESTING=OFF
cmake --build build --parallel
```

Сохраните эту программу в файл `example.pcl`.

```text
x = ?;
print x * x;
```

```sh
./build/paracl example.pcl
./example
```

Введите `7` и нажмите Enter — программа выведет `49`. Компилятор сохраняет дерево в `graphviz/example.dot`, а LLVM IR в `example.ll`.

## Запуск всех тестов

Из корня проекта выполните три команды по порядку.

```sh
# Включить сборку тестов и компилятора
cmake -S . -B build/tests -DBUILD_TESTING=ON -DBUILD_RUN_PROGRAM=ON

# Собрать их в каталоге build/tests
cmake --build build/tests --parallel

# Запустить все тесты и показать подробности ошибок
(cd build/tests && ctest --output-on-failure)
```

Тесты проверяют лексер, парсер, семантический анализатор и интерпретатор. Сквозные тесты запускают собранный `paracl` на программах из `tests/e2e/` и проверяют вывод. При первой сборке тестов CMake загружает GoogleTest v1.18.0 через Git. Для этого нужен SSH-доступ к GitHub.
