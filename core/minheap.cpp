#include "minheap.h"

#include <limits>

namespace
{
HeapNode invalidHeapNode()
{
    return {-1, std::numeric_limits<double>::infinity()};
}
}

MinHeap::MinHeap()
{
    clear();
}

void MinHeap::clear()
{
    currentSize = 0;
}

bool MinHeap::empty() const
{
    return currentSize == 0;
}

int MinHeap::size() const
{
    return currentSize;
}

bool MinHeap::push(const HeapNode &node)
{
    if (currentSize >= MAX_HEAP_SIZE) {
        return false;
    }

    heap[currentSize] = node;
    siftUp(currentSize);
    ++currentSize;
    return true;
}

HeapNode MinHeap::pop()
{
    if (empty()) {
        return invalidHeapNode();
    }

    const HeapNode minimumNode = heap[0];
    --currentSize;

    if (currentSize > 0) {
        heap[0] = heap[currentSize];
        siftDown(0);
    }

    return minimumNode;
}

HeapNode MinHeap::top() const
{
    if (empty()) {
        return invalidHeapNode();
    }

    return heap[0];
}

void MinHeap::siftUp(int index)
{
    while (index > 0) {
        const int parent = (index - 1) / 2;

        if (heap[parent].distance <= heap[index].distance) {
            break;
        }

        swapNode(parent, index);
        index = parent;
    }
}

void MinHeap::siftDown(int index)
{
    while (true) {
        const int left = index * 2 + 1;
        const int right = index * 2 + 2;
        int smallest = index;

        if (left < currentSize
            && heap[left].distance < heap[smallest].distance) {
            smallest = left;
        }

        if (right < currentSize
            && heap[right].distance < heap[smallest].distance) {
            smallest = right;
        }

        if (smallest == index) {
            break;
        }

        swapNode(index, smallest);
        index = smallest;
    }
}

void MinHeap::swapNode(int a, int b)
{
    const HeapNode temporary = heap[a];
    heap[a] = heap[b];
    heap[b] = temporary;
}
