#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <type_traits>

namespace marketlab {

// A bounded single-producer/single-consumer FIFO. Exactly one thread may call
// try_push and exactly one different thread may call try_pop.
template <typename T, std::size_t Capacity>
class SpscRing {
    static_assert(Capacity >= 2);
    static_assert(std::has_single_bit(Capacity), "Capacity must be a power of two");
    static_assert(std::is_default_constructible_v<T>);
    static_assert(std::is_trivially_copyable_v<T>, "Queue elements must be trivially copyable");

public:
    [[nodiscard]] bool try_push(const T& value) noexcept {
        const auto tail = tail_.value.load(std::memory_order_relaxed);
        const auto head = head_.value.load(std::memory_order_acquire);

        if (tail - head == Capacity) {
            return false;
        }

        slots_[tail & (Capacity - 1)] = value;
        tail_.value.store(tail + 1, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool try_pop(T& value) noexcept {
        const auto head = head_.value.load(std::memory_order_relaxed);
        const auto tail = tail_.value.load(std::memory_order_acquire);

        if (head == tail) {
            return false;
        }

        value = slots_[head & (Capacity - 1)];
        head_.value.store(head + 1, std::memory_order_release);
        return true;
    }

    [[nodiscard]] bool empty() const noexcept {
        const auto head = head_.value.load(std::memory_order_acquire);
        const auto tail = tail_.value.load(std::memory_order_acquire);
        return head == tail;
    }

private:
    struct alignas(64) Cursor {
        std::atomic<std::size_t> value{0};
    };

    // Separate cursors reduce false sharing on common 64-byte cache lines.
    Cursor head_;
    Cursor tail_;
    std::array<T, Capacity> slots_{};
};

}  // namespace marketlab
