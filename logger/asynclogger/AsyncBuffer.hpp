/*
    在这个文件中我说一下什么是同步的日志系统：多个线程竞争同一个文件写入锁，谁抢到锁谁就向文件中写入日志，其他线程就阻塞在这里
等当前线程完成它的写入。所有线程都是日志生产者，没有专门的日志写入线程。
优点：实现简单，日志顺序严格按照时间排列，每条日志都能立即写入磁盘，确保不会丢失。
缺点：性能低，所有线程都可能被磁盘IO阻塞，锁竞争严重，高并发时，现成会频繁争抢锁
*/

#pragma once
#include "Util.hpp"
#include <vector>
#include <string>
#include <cassert>

extern mylog::Util::JsonData* g_conf_data;

namespace mylog
{
    class Buffer
    {
    public:
        Buffer() :write_pos_(0), read_pos_(0)
        {
            buffer_.resize(g_conf_data->buffer_size);
        }
        // 写入
        void push(const char* data, size_t len)
        {
            ToBeEnough(len);
            // 开始写入
            // std::copy有三个参数，分别是输入范围的起始和结束迭代器（左闭右开），以及目标范围的起始迭代器
            std::copy(data, data + len, &buffer_[write_pos_]);
            write_pos_ += len;
            cout << "2.BUffer的第33行：日志真的被放进来了吗？" << endl;
        }

        char* ReadBegin(int len)
        {
            // assert是调试时断言检查的宏，如果表达式为false，立即终止程序并打印错误信息
            assert(len <= ReadableSize());
            return &buffer_[read_pos_];
        }

        bool IsEmpty()
        {
            return read_pos_ == write_pos_;
        }

        void Swap(Buffer& buf)
        {
            // vector自带的swap操作，在O(1)时间内交换两个vector的所有内容（元素、容量、大小等）。
            buffer_.swap(buf.buffer_);
            std::swap(read_pos_, buf.read_pos_);
            std::swap(write_pos_, buf.write_pos_);
        }

        size_t WriteableSize()
        {
            // 这个函数用来描述写空间剩余容量
            return buffer_.size() - write_pos_;
        }

        size_t ReadableSize()
        {
            // 这个函数用来描述读空间剩余容量
            return write_pos_ - read_pos_;
        }

        const char* Begin()
        {
            return &buffer_[read_pos_];
        }

        void MoveWritePos(int len)
        {
            assert(len < WriteableSize());
            write_pos_ += len;
        }

        void MoveReadPos(int len)
        {
            assert(len < ReadableSize());
            read_pos_ += len;
        }

        void Reset()
        {
            // 重置缓冲区
            write_pos_ = 0;
            read_pos_ = 0;
        }



    protected:
        void ToBeEnough(size_t len)
        {
            int buffersize = buffer_.size();
            if (len >= WriteableSize())
            {
                if (buffer_.size() < g_conf_data->threshold)
                {
                    buffer_.resize(2 * buffer_.size() + buffersize); // 不知道为什么这里要加上一个buffersize初始值
                }
                else
                {
                    buffer_.resize(g_conf_data->linear_growth + buffersize);
                }
            }
        }

        std::vector<char> buffer_;  // 缓冲区
        size_t write_pos_;          // 生产者此时的位置
        size_t read_pos_;           // 消费者此时的位置
    };
}