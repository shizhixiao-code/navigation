#include "minheap.h"

#include <iostream>

int main()
{
    const double input[] = {8, 3, 10, 1, 6, 2};
    const double expected[] = {1, 2, 3, 6, 8, 10};

    MinHeap heap;

    for (int i = 0; i < 6; ++i) {
        if (!heap.push({i, input[i]})) {
            std::cerr << "Failed to push heap node\n";
            return 1;
        }
    }

    if (heap.size() != 6 || heap.empty() || heap.top().distance != 1) {
        std::cerr << "Heap state is invalid after insertion\n";
        return 1;
    }

    for (int i = 0; i < 6; ++i) {
        const HeapNode node = heap.pop();
        std::cout << node.distance;

        if (i < 5) {
            std::cout << ' ';
        }

        if (node.distance != expected[i]) {
            std::cerr << "\nUnexpected pop order\n";
            return 1;
        }
    }

    std::cout << '\n';

    if (!heap.empty() || heap.size() != 0) {
        std::cerr << "Heap should be empty\n";
        return 1;
    }

    std::cout << "HEAP_TEST_PASS\n";
    return 0;
}
