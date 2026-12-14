#pragma once

#include <thread>
#include <condition_variable>
#include <queue>
#include <stdexcept>

// Implement a fairly proper threadsafe queue...
template <typename T> class TSQueue {
    public:
        /**
         * Constructor
         */
        TSQueue(size_t size = 512, bool blocking = true) : m_blocking(blocking), m_shutdown(false), m_size(size) {};

        /**
         * Adds an item to the end of the queue.
         * This method is thread-safe and will notify one waiting thread
         * that an item has been added.
         *
         * @param item The item to be added to the queue.
         */
        void push(const T& item)
        {
            {
                std::lock_guard lock(mutex);

                if (queue.size() >= m_size)
                {
                    if (m_blocking)
                    {
                        // Wait until there is room
                        std::unique_lock wait_lock(mutex);
                        cond_var.wait(wait_lock, [&]{ return queue.size() < m_size; });
                    }
                    else
                    {
                        // Burn the front.  Throw it on the floor.  We're full and this isn't blocking.
                        queue.pop();
                    }
                }
                queue.push(item);
            }

            cond_var.notify_one();
        };

        /** 
            Allows an external caller to smack a loop caller to the queue to wake up
            and gives us an opportunity to bail out of a bigloop in a Thread...
            (It's, "threadsafe," except for this one thing.  It doesn't have a race,
             just an unexpected race condition...)
        */
        void notify_shutdown() 
        {
            {
                std::lock_guard lock(mutex);
                m_shutdown = true;
            }
            cond_var.notify_all();
        }

        /**
         * Returns the item at the front of the queue.
         * This method is thread-safe.
         *
         * @return The item at the front of the queue.
         */
        T& front()
        {
            std::unique_lock lock(mutex);
            cond_var.wait(lock, [&]{ return !queue.empty(); });
            // Check to see if we got woke from something being stuffed in or because we're shutting down.
             if(m_shutdown)
             {
                // Shutdown flagged.  BAIL.  (Do try to handle this in a try/catch block.)
                throw std::runtime_error("TSQueue shutdown");
             }
            return queue.front();
        };

        /**
         * Removes the item at the front of the queue.
         * This method is thread-safe.
         */
        void pop()
        {
            std::lock_guard lock(mutex);
            queue.pop();
            cond_var.notify_one();
        };

        /**
         * Checks if the queue is empty.
         * This method is thread-safe.
         *
         * @return True if the queue is empty, otherwise false.
         */
        bool empty()
        {
            return queue.empty();
        }

        /**
         * Returns the current size of the queue.
         * This method is thread-safe.
         *
         * @return The current size of the queue.
         */
        size_t size()
        {
            return queue.size();
        }

    private:
        bool m_blocking;
        bool m_shutdown;
        size_t m_size;
        std::mutex mutex;
        std::condition_variable cond_var;
        std::queue<T> queue;
};