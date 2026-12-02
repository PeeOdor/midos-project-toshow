#include "HeapManager.h"
#include "MemMang.h"
#include <iostream>
#include <algorithm>
#include <stdexcept>

HeapManager::HeapManager(MemMang& mmu_, uint32_t pageSize_)
    : mmu(mmu_), pageSize(pageSize_) {}


void HeapManager::initProcessHeap(int processId, uint32_t heapBaseVPage,
                                   uint32_t maxPages)
{
    ProcessHeap h;
    h.baseVPage = heapBaseVPage;
    h.nextVPage = heapBaseVPage; 
    h.maxVPages = maxPages;
    heaps[processId] = h;

    std::cout << "[Heap] Process " << processId
              << ": heap initialised at virtual page " << heapBaseVPage
              << " (max " << maxPages << " pages = "
              << maxPages * pageSize << " bytes)\n";
}


bool HeapManager::growHeap(int processId)
{
    ProcessHeap& h = heaps[processId];

    uint32_t usedPages = h.nextVPage - h.baseVPage;
    if (usedPages >= h.maxVPages)
    {
        std::cout << "[Heap] Process " << processId
                  << ": heap exhausted (max " << h.maxVPages << " pages)\n";
        return false;
    }

    uint32_t newVPage = h.nextVPage;

    // Ask the virtual memory system for a frame for this page
    uint32_t got = mmu.allocatePage(processId);
    if (got != newVPage)
    {
        // Move the page-table entry to the virtual page we actually want
        mmu.pageTable[newVPage] = mmu.pageTable[got];
        mmu.pageTable[newVPage].diskBlock = newVPage;
        mmu.pageTable.erase(got);
    }

    h.nextVPage++;

    // Add a free block covering the entire new page
    uint32_t blockAddr = newVPage * pageSize;
    HeapBlock blk;
    blk.addr   = blockAddr;
    blk.size   = pageSize;
    blk.isFree = true;
    h.blocks.push_back(blk);

    std::cout << "[Heap] Process " << processId
              << ": grew heap by 1 page (vpage " << newVPage
              << ", addr 0x" << std::hex << blockAddr << std::dec << ")\n";

    return true;
}

void HeapManager::compact(int processId)
{
    ProcessHeap& h = heaps[processId];

    // Sort by address 
    std::sort(h.blocks.begin(), h.blocks.end(),
              [](const HeapBlock& a, const HeapBlock& b){ return a.addr < b.addr; });

    bool merged = true;
    while (merged)
    {
        merged = false;
        for (size_t i = 0; i + 1 < h.blocks.size(); ++i)
        {
            HeapBlock& cur  = h.blocks[i];
            HeapBlock& next = h.blocks[i + 1];

            if (cur.isFree && next.isFree &&
                cur.addr + cur.size == next.addr)
            {
                // Merge
                cur.size += next.size;
                h.blocks.erase(h.blocks.begin() + (long)(i + 1));
                merged = true;
                break;   // restart scan after modification
            }
        }
    }
}

uint32_t HeapManager::alloc(int processId, uint32_t size)
{
    if (size == 0) return 0;

    size = (size + 3) & ~3u;

    auto it = heaps.find(processId);
    if (it == heaps.end())
    {
        std::cerr << "[Heap] alloc: unknown process " << processId << "\n";
        return 0;
    }
    ProcessHeap& h = it->second;

    while (true)
    {
        for (HeapBlock& blk : h.blocks)
        {
            if (!blk.isFree || blk.size < size) continue;

            uint32_t allocAddr = blk.addr;
            if (blk.size >= size + 8)
            {
                HeapBlock remainder;
                remainder.addr   = blk.addr + size;
                remainder.size   = blk.size - size;
                remainder.isFree = true;

                blk.size   = size;
                blk.isFree = false;

                auto pos = std::find_if(h.blocks.begin(), h.blocks.end(),
                    [&](const HeapBlock& b){ return b.addr == allocAddr; });
                ++pos;
                h.blocks.insert(pos, remainder);
            }
            else
            {
                blk.isFree = false;
            }

            std::cout << "[Heap] Process " << processId
                      << ": alloc " << size << " bytes"
                      << " @ 0x" << std::hex << allocAddr << std::dec << "\n";
            return allocAddr;
        }

        if (!growHeap(processId))
        {
            compact(processId);

            for (HeapBlock& blk : h.blocks)
            {
                if (!blk.isFree || blk.size < size) continue;
                uint32_t allocAddr = blk.addr;
                blk.isFree = false;
                std::cout << "[Heap] Process " << processId
                          << ": alloc " << size << " bytes (after compact)"
                          << " @ 0x" << std::hex << allocAddr << std::dec << "\n";
                return allocAddr;
            }

            std::cout << "[Heap] Process " << processId
                      << ": alloc FAILED (no contiguous space for "
                      << size << " bytes)\n";
            return 0;
        }
    }
}


void HeapManager::freeMemory(int processId, uint32_t addr)
{
    auto it = heaps.find(processId);
    if (it == heaps.end())
    {
        std::cerr << "[Heap] free: unknown process " << processId << "\n";
        return;
    }
    ProcessHeap& h = it->second;

    for (HeapBlock& blk : h.blocks)
    {
        if (blk.addr == addr)
        {
            if (blk.isFree)
            {
                std::cout << "[Heap] Process " << processId
                          << ": double-free @ 0x" << std::hex << addr
                          << std::dec << " (ignored)\n";
                return;
            }
            blk.isFree = true;
            std::cout << "[Heap] Process " << processId
                      << ": freed " << blk.size << " bytes"
                      << " @ 0x" << std::hex << addr << std::dec << "\n";
            compact(processId);
            return;
        }
    }

    std::cout << "[Heap] Process " << processId
              << ": free of unknown addr 0x" << std::hex << addr
              << std::dec << " (ignored)\n";
}


void HeapManager::freeAll(int processId)
{
    auto it = heaps.find(processId);
    if (it == heaps.end()) return;

    ProcessHeap& h = it->second;
    for (HeapBlock& blk : h.blocks)
        blk.isFree = true;

    compact(processId);
    std::cout << "[Heap] Process " << processId << ": heap released on exit\n";
}


void HeapManager::dump(int processId) const
{
    auto it = heaps.find(processId);
    if (it == heaps.end()) return;

    const ProcessHeap& h = it->second;
    std::cout << "[Heap] Process " << processId << " dump ("
              << h.blocks.size() << " blocks):\n";
    for (const HeapBlock& blk : h.blocks)
    {
        std::cout << "  addr=0x" << std::hex << blk.addr
                  << " size=" << std::dec << blk.size
                  << " " << (blk.isFree ? "FREE" : "USED") << "\n";
    }
}