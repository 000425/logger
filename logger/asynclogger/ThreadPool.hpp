#pragma once
#include <vector>
#include <queue>
#include <memory>
#include <thread>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <future>

/*
    该函数用于启动指定数量的线程，对于每个线程，隐式地调用std::thread创建一个新线程，并将
一个lambda函数作为新线程的执行体。在lambda函数中，线程会进入一个无限循环，不断尝试从任务队
列中获取任务。

*/
class ThreadPool
{
public:
    ThreadPool(size_t threads) :stop(false)
    {
        for (size_t i = 0;i < threads;i++)
        {
            // emplace_back()是C++11引入的成员函数，用于在vector的末尾直接构造新元素（而非先构造再拷贝/移动），从而提升性能
            // 这个emplace_back()里面直接是一个lambda表达式，相当于将一个lambda表达式隐式转换为了一个thread对象
            workers.emplace_back(
                // 这个lambda函数就是新线程的执行体
                [this]
                {
                    for (;;)
                    {
                        std::function<void()> task;
                        {
                            std::unique_lock<std::mutex> lock(tasks_mutex);
                            // 线程进入等待状态，等待线程池停止（stop为true）或者任务对列不为空
                            condition.wait(lock,
                                [this] {return stop || !tasks.empty();});
                            // 如果线程池停止并且任务队列为空则线程退出循环
                            if (stop && tasks.empty())
                                return;
                            // 取出任务
                            task = std::move(tasks.front());
                            tasks.pop();
                        }  //锁的作用域结束了

                        //执行任务
                        task();
                    }
                }
            );
        }
    }

    template<class F, class... Args>
    auto enqueue(F&& f, Args&&... args)
        -> std::future<typename std::result_of<F(Args...)>::type>
        // std::result_of是一个模板类，它的核心作用是在编译时推断函数调用的返回类型
        // std::future<T>是一个模板类，T表示异步任务的返回类型
    {
        using return_type = typename std::result_of<F(Args...)>::type;

        // std::packaged_task的核心价值在于将函数的执行和结果的获取分离，从而支持更灵活的异步编程
        // std::packaged_task是一个模板类，用于将可调用对象包装成一个异步任务，并与std::future关联，以便在将来获取任务的返回值或异常
        /*
            为什么要把packaged_task封装成智能指针，而不是直接放入任务队列呢？
                1.任务队列 tasks是 std::queue<std::function<void()>>，而 std::function要求存储的可调用对象：
                在 C++11 中，必须 ​​可拷贝​​（C++14 后放宽为可调用即可），但std::packaged_task
                是一个​只能移动（move-only）的对象。
        */
        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...));

        // get_future会返回一个和任务结果绑定的std::future对象
        std::future<return_type> res = task->get_future();

        {
            std::unique_lock<std::mutex> lock(tasks_mutex);
            // 如果线程池已经停止了就抛出一个异常
            if (stop)
            {
                throw std::runtime_error("enqueue on stopped ThreadPool");
            }

            //将任务添加到任务队列
            //lambda中进行值捕获同样会使得引用计数的值加1
            tasks.emplace(
                [task]() {(*task)();}
            );
        }// 锁的作用域结束

        condition.notify_one();
        return res;
    }


    /*
        我在看这个析构函数代码的时候非常奇怪，我们先把stop这个结束标志设置为true了，再调用
    condition.notify_all()唤醒所有正在condition.wait()的线程，这些被唤醒的线程一检查发现
    stop=true就会直接自行return，那我们还用一个for循环去遍历所有的workers中的线程这不是bug了吗？
    人家都return了，还join()什么？
        但经过查阅资料，子线程调用join()后，确实会阻塞主线程(调用子线程的线程)，但子线程自己return只是
    子线程函数的逻辑结束，但操作系统还未回收子线程占用的资源(比如线程栈、内核对象等),而join()完成后，才
    表示操作系统已经完全回收了线程的所有资源，只有这时，std::thread对象才会真正接触与该线程的联系
    */
    ~ThreadPool()
    {
        {
            std::unique_lock<std::mutex> lock(tasks_mutex);
            stop = true;
        }
        // 唤醒所有因condition.wait()而阻塞的线程，让它们立即再睁大眼睛看看，stop已经是true了，线程池已经关闭了
        condition.notify_all();
        for (auto& worker : workers)
        {
            /*
                这里为什么使用的是join()而不是detach()呢？因为将线程与 std::thread对象分离​​，使其变
            为“后台线程”。分离的线程会​独立运行​​，即使td::thread对象被析构，线程也不会终止。如果分离线
            程，析构时无法保证线程是否仍在访问ThreadPool的成员（如 tasks、condition），可能导致​悬空引用​​。
            */
            worker.join();
        }
    }



private:
    std::vector<std::thread> workers;           // 线程们
    /*
        线程池需要支持任意类型的任务（如普通函数、Lambda、成员函数等）std::function<void()>表示一个
        ​无参数、无返回值的可调用对象。这样设计是为了统一接口，让线程池不关心任务的具体参数和返回值，只
        关注"执行"这一行为
    */
    std::queue<std::function<void()>> tasks;    // 任务队列
    std::mutex tasks_mutex;                     // 任务队列的互斥锁
    std::condition_variable condition;          // 条件变量，用于任务队列的同步
    bool stop;
};