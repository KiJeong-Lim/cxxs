// The allocation functions of cover_test, which can be told to fail. They have a file of
// their own so that the compiler does not mix them up with the usual ones.

#include <cstdlib>
#include <new>

long int allocations_left = -1; // before the one that fails; negative: none does

void *operator new(const std::size_t size)
{
    void *const res = (allocations_left >= 0 && allocations_left-- == 0 ? nullptr : std::malloc(size > 0 ? size : 1));

    if (res == nullptr)
        throw std::bad_alloc{ };
    return res;
}

void operator delete(void *const memory) noexcept
{
    std::free(memory);
}

void operator delete(void *const memory, std::size_t) noexcept
{
    std::free(memory);
}
