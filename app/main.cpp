#include <string>
#include <iostream>
#include <optional>
#include <charconv>
#include <string_view>

#include "LogLevel.h"
#include "../lib/Logger/Logger.h"

bool parse_size_t(std::string_view str, std::size_t& out) {
    if (str.empty()) {
        return false;
    }
    
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), out);
    return ec == std::errc() && ptr == str.data() + str.size();
}


int main(int argc, char *argv[]) { // тип всех аргументов - строки [filename level mode queue_capacity flush_threshold]
    if (argc != 6) {
        std::cerr << "Usage: app <file> <level> <append|truncate> <queue_capacity> <flush_threshold>\n";
        return 1;
    }

    auto level = toLevel(argv[2]);
    if (!level){
        std::cerr << "Invalid log level: " << argv[2] << ". Expected DEBUG, INFO, WARN, ERROR.\n";
        return 1;
    } 

    bool append = false;
    if (std::string(argv[3]) == "truncate") {append = 0;} 
    else if (std::string(argv[3]) == "append") {append = 1;} 
    else {
        std::cerr << "Invalid mode: " << argv[3] << ". Expected 'append' or 'truncate'\n";
        return 1;
    }

    std::size_t queue_capacity, flush_threshold;
    if (!parse_size_t(argv[4], queue_capacity)) {
        std::cerr << "Invalid queue_capacity: " << argv[4] << ". Expected a non-negative integer\n";
        return 1;
    }

    if (!parse_size_t(argv[5], flush_threshold)) {
        std::cerr << "Invalid flush_threshold: " << argv[5] << ". Expected a non-negative integer\n";
        return 1;
    }
    
    LoggerConfig currentConfig(level.value(), argv[1], append, queue_capacity, flush_threshold);

    Logger now(currentConfig);
    if (!now.is_valid()){
        std::cerr << "Failed to open " << argv[1] << std::endl;
        return 1;}
    std::string current_str;
    while(std::getline(std::cin, current_str)){
        if (current_str.empty()){continue;}

        size_t pos = current_str.find(" ");
        auto parsed = toLevel(current_str.substr(0, pos));

        if (pos == std::string::npos || !parsed){ // для случаев: "text" || "text text"
            now.log(current_str, std::nullopt);
        } else {
            now.log(current_str.substr(pos + 1), parsed);
        }
    }
    return 0;
}

// Способ задачи уровня логирования:
// 1) Явное указание уровня в начале строки через пробел с текстом
//    пример: "INFO file is open"
// 2) Неявное указание уровня, присутствует только сообщение - в таком случае используется дефолтный уровень
//    пример: "File is open"

//Запуск в командной строке : 
// .\main.exe [полное имя файла или путь] [уровень логирования] [режим перезаписи или добавления логов] [емкость очереди] [порог сбрасывания]
// пример для добавления логов в конец файла:           .\main.exe example.txt ERROR append 20 5
// пример для добавления логов в перезаписанный файл:   .\main.exe example.txt ERROR truncate 40 2

