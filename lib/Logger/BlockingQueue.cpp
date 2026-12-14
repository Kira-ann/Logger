#include "BlockingQueue.h"
#include <utility>

bool BlockingQueue::push(LogMessage curr_msg){
    bool pushed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_queue_);
        if (q.size() < capacity_ || capacity_ == 0){
            q.push(std::move(curr_msg));
            pushed = true;
        } else pushed = false;
    }
    if (pushed) cv_.notify_one();
    return pushed;
}

std::optional<LogMessage> BlockingQueue::pop(std::stop_token st){
    std::unique_lock<std::mutex> lock(mutex_queue_);
    bool has_data = cv_.wait(lock, st, [this] {return !q.empty(); }); //this - длязахвата поля класса
    // сначала проверяется предикат, после требование stop_token 
    if (!has_data){return std::nullopt;}
    LogMessage curr = std::move(q.front());
    q.pop();
    return curr;
}
