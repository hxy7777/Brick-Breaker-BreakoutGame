#ifndef ASYNC_LOADER_H
#define ASYNC_LOADER_H

#include <future>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <unordered_map>
#include <memory>
#include <iostream>

/**
 * 异步资源加载器模板类
 * 支持在后台线程加载资源，主线程不卡顿
 */
template<typename T>
class AsyncResourceLoader {
private:
    struct LoadTask {
        std::string key;
        std::function<T()> loader;
        std::promise<T> promise;
    };

    std::queue<LoadTask> taskQueue;
    std::mutex queueMutex;
    std::condition_variable cv;
    std::thread workerThread;
    std::atomic<bool> running;
    
    // 资源缓存
    std::unordered_map<std::string, T> cache;
    std::mutex cacheMutex;

    void WorkerFunc() {
        while (running) {
            std::unique_lock<std::mutex> lock(queueMutex);
            cv.wait(lock, [this] { return !taskQueue.empty() || !running; });
            
            if (!running && taskQueue.empty()) break;
            
            LoadTask task = std::move(taskQueue.front());
            taskQueue.pop();
            lock.unlock();

            try {
                // 在后台线程执行加载
                T result = task.loader();
                
                // 存入缓存
                {
                    std::lock_guard<std::mutex> cacheLock(cacheMutex);
                    cache[task.key] = result;
                }
                
                task.promise.set_value(result);
            } catch (const std::exception& e) {
                task.promise.set_exception(std::current_exception());
            }
        }
    }

public:
    AsyncResourceLoader() : running(true) {
        workerThread = std::thread(&AsyncResourceLoader::WorkerFunc, this);
    }

    ~AsyncResourceLoader() {
        running = false;
        cv.notify_all();
        if (workerThread.joinable()) {
            workerThread.join();
        }
        // 清理缓存
        ClearCache();
    }

    /**
     * 异步加载资源
     * @param key 资源唯一标识
     * @param loader 加载函数
     * @return future对象，用于获取结果
     */
    std::future<T> LoadAsync(const std::string& key, std::function<T()> loader) {
        // 先检查缓存
        {
            std::lock_guard<std::mutex> cacheLock(cacheMutex);
            auto it = cache.find(key);
            if (it != cache.end()) {
                std::promise<T> promise;
                promise.set_value(it->second);
                return promise.get_future();
            }
        }

        // 加入加载队列
        LoadTask task;
        task.key = key;
        task.loader = loader;
        std::future<T> future = task.promise.get_future();

        {
            std::lock_guard<std::mutex> lock(queueMutex);
            taskQueue.push(std::move(task));
        }
        cv.notify_one();

        return future;
    }

    /**
     * 检查future是否就绪
     */
    bool IsReady(const std::future<T>& future) const {
        return future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    }

    /**
     * 从缓存获取资源（如果已加载）
     * @return 返回指针，如果不存在返回nullptr
     */
    T* GetFromCache(const std::string& key) {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = cache.find(key);
        if (it != cache.end()) {
            return &it->second;
        }
        return nullptr;
    }

    /**
     * 清空缓存
     */
    void ClearCache() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        cache.clear();
    }

    /**
     * 获取缓存大小
     */
    size_t CacheSize() const {
        std::lock_guard<std::mutex> lock(cacheMutex);
        return cache.size();
    }
};

#endif // ASYNC_LOADER_H