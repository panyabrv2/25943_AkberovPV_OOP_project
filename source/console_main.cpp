#include "report.h"
#include "storage.h"
#include "text.h"

#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace tournament;

int main(int argc, char** argv) try {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::filesystem::path database;
    std::filesystem::path output;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--db" && i + 1 < argc) {
            database = argv[++i];
            if (!std::filesystem::is_regular_file(database)) throw StorageError(L"Файл базы не найден.");
        } else if (option == "--html" && i + 1 < argc) {
            output = argv[++i];
            if (output.extension() != ".html" || std::filesystem::exists(output)) {
                throw StorageError(L"Укажите новое имя файла с расширением .html.");
            }
        } else {
            std::cerr << "tournament_demo [--db tournament.sqlite3] [--html report.html]\n";
            return 2;
        }
    }
    const auto cup = database.empty() ? demo() : load(database);
    TextReportBuilder builder;
    std::cout << buildReport(cup, builder);
    if (!output.empty()) exportHtml(cup, output);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
