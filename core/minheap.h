#pragma once

#include "types.h"

class MinHeap
{
public:
    MinHeap();

    void clear();

    bool empty() const;
    int size() const;

    bool push(const HeapNode &node);
    HeapNode pop();
    HeapNode top() const;

private:
    static constexpr int MAX_HEAP_SIZE = 2000;

    HeapNode heap[MAX_HEAP_SIZE];
    int currentSize;

    void siftUp(int index);
    void siftDown(int index);
    void swapNode(int a, int b);
};
