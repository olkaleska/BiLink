// Кільцевий буфер

#ifndef LOCKFREERINGBUFFER_H
#define LOCKFREERINGBUFFER_H

#include <array>
#include <atomic>
#include <cstddef>
#include <optional>

template <typename T, size_t Size>
class LockFreeRingBuffer {
    static_assert(Size >= 2, "Buffer size must be at least 2");
    static_assert((Size & (Size - 1)) == 0, "Buffer size must be a power of 2");

public:
    LockFreeRingBuffer() = default;

    // Викликається виключно потоком-виробником (Producer / ISR)
    bool push(const T& item) {
        const size_t current_head = head_.load(std::memory_order_relaxed);
        const size_t next_head = (current_head + 1) & MASK;

        if (next_head == tail_.load(std::memory_order_acquire)) {
            return false; // Буфер заповнений
        }

        buffer_[current_head] = item;
        head_.store(next_head, std::memory_order_release);
        return true;
    }

    // Викликається виключно потоком-споживачем (Consumer / Flight Loop)
    std::optional<T> pop() {
        const size_t current_tail = tail_.load(std::memory_order_relaxed);

        if (current_tail == head_.load(std::memory_order_acquire)) {
            return std::nullopt; // Буфер порожній
        }

        T item = buffer_[current_tail];
        const size_t next_tail = (current_tail + 1) & MASK;
        tail_.store(next_tail, std::memory_order_release);
        return item;
    }

    bool isEmpty() const {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    bool isFull() const {
        const size_t next_head = (head_.load(std::memory_order_acquire) + 1) & MASK;
        return next_head == tail_.load(std::memory_order_acquire);
    }

    static constexpr size_t capacity() {
        return Size - 1;
    }

private:
    static constexpr size_t MASK = Size - 1;

    std::array<T, Size> buffer_{};
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};

#endif // LOCKFREERINGBUFFER_H