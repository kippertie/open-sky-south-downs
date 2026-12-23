#pragma once
#include "Outlook.hpp"
#include "Convection.hpp"
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

// Keep one independent copy of the warmed atmosphere while the planner is
// open. No simulated time passes in the aircraft. Only the last pending
// request matters if the pilot quickly changes layer or forecast horizon.
namespace planning::outlook {
class Worker {
    std::mutex mutex;
    std::condition_variable ready;
    std::function<void()> job;
    bool stop=false;
    std::thread thread;
public:
    Worker():thread([this,initial=std::make_unique<soaring::convection::World>(
                            soaring::convection::localWorld())]()mutable{
        soaring::convection::localWorld()=std::move(*initial);
        initial.reset();
        for(;;){
            std::function<void()> work;
            {
                std::unique_lock<std::mutex> guard(mutex);
                ready.wait(guard,[this]{return stop||bool(job);});
                if(stop)return;
                work.swap(job);
            }
            work();
        }
    }){}
    void submit(std::function<void()> next){
        {std::lock_guard<std::mutex> guard(mutex);job=std::move(next);}
        ready.notify_one();
    }
    ~Worker(){
        {std::lock_guard<std::mutex> guard(mutex);stop=true;}
        ready.notify_one();
        thread.join();
    }
};
} // namespace planning::outlook
