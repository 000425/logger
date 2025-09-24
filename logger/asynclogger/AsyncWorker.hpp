#pragma once
#include <iostream>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>

#include "AsyncBuffer.hpp"

namespace mylog
{
    // 这是限定作用域的枚举类型，枚举值被限定在枚举类型内部，访问时必须显式指定枚举类型名
    enum class AsyncType
    {
        ASYNC_SAFE,
        ASYNC_UNSAFE
    };

    using functor = std::function<void(Buffer&)>;
    class AsyncWorker
    {
    public:
        using ptr = std::shared_ptr<AsyncWorker>;
        AsyncWorker(const functor& cb, AsyncType async_type = AsyncType::ASYNC_SAFE)
            :async_type_(async_type),
            callback_(cb),
            stop_(false),
            thread_(std::thread(&AsyncWorker::ThreadEntry, this)) {
            std::cout << "[AsyncWorker ctor] this=" << this
                << " thread_id=" << thread_.get_id()
                << " async_type=" << (async_type_ == AsyncType::ASYNC_SAFE ? "SAFE" : "UNSAFE")
                << std::endl;
        }

        ~AsyncWorker()
        {
            Stop();
        }

        void Push(const char* data, size_t len)
        {
            {
                // 如果生产者队列不足以放下len长度的数据，并且缓冲区是固定大小的，那么就阻塞
                std::unique_lock<std::mutex> lock(mtx_);
                if (AsyncType::ASYNC_SAFE == async_type_)
                {
                    cond_productor_.wait(lock, [&] {return len <= buffer_productor_.WriteableSize();});
                }
                buffer_productor_.push(data, len);
            }
            cond_consumer_.notify_one();
        }

        void Stop()
        {
            stop_ = true;   //停止异步工作器
            cond_consumer_.notify_all();
            thread_.join();
        }


    private:
        void ThreadEntry()
        {

            while (!stop_) {
                {
                    std::unique_lock<std::mutex> lock(mtx_);

                    // 教科书写法：没有谓词，纯 while + wait
                    while (!stop_ && buffer_productor_.ReadableSize() == 0) {
                        // 增加超时安全阀，便于定位“漏通知”
                        if (cond_consumer_.wait_for(lock, std::chrono::milliseconds(100)) == std::cv_status::timeout) {
                            // 超时了再检查一次，顺便打点
                            // std::cout << "[ThreadEntry] timeout, readable=" << buffer_productor_.ReadableSize() << std::endl;
                        }
                    }

                    if (stop_ && buffer_productor_.ReadableSize() == 0) {
                        return;
                    }

                    // 醒来后立刻交换并尽快出锁
                    buffer_productor_.Swap(buffer_consumer_);
                    if (async_type_ == AsyncType::ASYNC_SAFE) {
                        cond_productor_.notify_one();
                    }
                } // 解锁

                // 出锁后做耗时操作
                std::cout << "3.Worker：调用 RealFlush" << std::endl;
                callback_(buffer_consumer_);
                buffer_consumer_.Reset();
            }
        }

        AsyncType async_type_;
        functor callback_; // 回调函数，告知工作器如何落地
        std::atomic<bool> stop_;  // 用于控制异步工作器的启动
        std::thread thread_;
        std::mutex mtx_;
        mylog::Buffer buffer_productor_;
        mylog::Buffer buffer_consumer_;
        std::condition_variable cond_productor_;
        std::condition_variable cond_consumer_;
    };
}