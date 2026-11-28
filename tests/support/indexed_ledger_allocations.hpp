#pragma once

// Single-threaded test instrumentation; never linked into a runtime library.
namespace indexed_ledger_allocations {
inline bool enabled = false;
inline std::size_t calls = 0;

inline void* allocate(std::size_t size, std::size_t alignment) {
    if (enabled) {
        ++calls;
    }
    void* pointer = nullptr;
    if (alignment <= alignof(std::max_align_t)) {
        pointer = std::malloc(size ? size : 1);
    } else if (posix_memalign(&pointer, alignment, size ? size : 1) != 0) {
        pointer = nullptr;
    }
    if (!pointer) {
        throw std::bad_alloc();
    }
    return pointer;
}

struct Measurement {
    Measurement() {
        calls = 0;
        enabled = true;
    }

    ~Measurement() {
        enabled = false;
    }
};
}

void* operator new(std::size_t size) {
    return indexed_ledger_allocations::allocate(size, alignof(std::max_align_t));
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void* operator new(std::size_t size, std::align_val_t alignment) {
    return indexed_ledger_allocations::allocate(size, static_cast<std::size_t>(alignment));
}

void* operator new[](std::size_t size, std::align_val_t alignment) {
    return ::operator new(size, alignment);
}

void operator delete(void* pointer) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::align_val_t) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::align_val_t) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept {
    std::free(pointer);
}
