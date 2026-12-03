#pragma once
#include <mutex>
#include <fstream>
#include <thread>
#include <string>
#include <optional>
#include <atomic>
#include "LogLevel.h"
#include "BlockingQueue.h"

struct LoggerConfig {
    LogLevel default_level = LogLevel::INFO; 
    std::string filename = "";
    bool append = true;
    std::size_t queue_capacity = 0; // емкость очереди в логгере, 0 - нет ограничений
    std::size_t flush_threshold = 1; // это количество сообщений до сброса
};

// по умолчанию емкость очереди = 0, тогда бесконечная очередь
// flush_threshold по умолчанию 1, то есть каждый лог. 0 даёт тот же эффект, что при 1.
// При логе уровня ERROR сразу идет запись в файл.


class Logger {
    BlockingQueue mes_queue_;
    LogLevel curr_log_level_;
    std::ofstream file_;
    std::mutex mutex_logger_;
    bool valid_ = true;
    std::atomic<std::size_t> dropped_messages_{0};
    const std::size_t flush_threshold_; // Если 0 - буфера нет, значит записываем каждое сообщение сразу

    //для потоков
    std::stop_source source_; // создание сигнализатора, что потоку - обработчику пока прекращать работу
    std::stop_token token_ = source_.get_token();
    std::jthread writer;

    public:
    bool is_valid() const;

    Logger(LoggerConfig config);

    ~Logger();

    void set_default_level(LogLevel input_level);

    void log(const std::string& text, std::optional<LogLevel> level);

    std::size_t get_dropped_messages () const;
};