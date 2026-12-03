#include "Logger.h"

bool Logger::is_valid() const {return valid_;}

Logger::Logger(LoggerConfig config) : mes_queue_(config.queue_capacity), curr_log_level_(config.default_level), flush_threshold_(config.flush_threshold) {
    if (config.append){
        file_.open(config.filename, std::ios::app);
    } 
    else {file_.open(config.filename);}
    if (!file_.is_open()){valid_ = false; return;}
    
    writer = std::jthread([this]() { 
        std::size_t pending = 0;
        while(true){
            auto result = mes_queue_.pop(token_);
            if (result){
                auto time = std::format("{:%Y-%m-%d %H:%M:%S}", 
                std::chrono::floor<std::chrono::seconds>(result.value().time));
                auto level = result.value().level;
                auto text = result.value().text;
                file_ << "[" << time << "] [" << toString(level)  << "] " << text << '\n';
                pending++;
                if (pending >= flush_threshold_ || level == LogLevel::ERROR){
                    file_.flush();
                    pending = 0;
                }
            }
            else {break;}
        } 
        file_.flush(); // сброс в самом конце = всегда
    });
}

Logger::~Logger(){
    source_.request_stop(); 
}

void Logger::set_default_level(LogLevel input_level){
    std::lock_guard<std::mutex> lock(mutex_logger_);
    curr_log_level_ = input_level;
}

void Logger::log(const std::string& text, std::optional<LogLevel> level){
    if (!valid_) return;
    LogLevel curr_level;
    {   
        std::lock_guard<std::mutex> lock(mutex_logger_);
        curr_level = curr_log_level_;
    }
    LogLevel msg_level;
    if (level){msg_level = level.value();}
    else {msg_level = curr_level;}
    if (msg_level >= curr_level){
        bool result_push = mes_queue_.push({
            .time = std::chrono::system_clock::now(),
            .text = text,
            .level = msg_level
        });
        if (!result_push) {dropped_messages_++;}
    }
}

std::size_t Logger::get_dropped_messages () const {
    return dropped_messages_;
}
