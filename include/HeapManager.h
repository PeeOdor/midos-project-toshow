#pragma once
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <string>
 
struct HeapBlock
{
    uint32_t addr   = 0;      // virtual start address of this block
    uint32_t size   = 0;      // total bytes in this block (header + usable)
    bool     isFree = true;   // available for allocation?
};
 

struct ProcessHeap
{
    uint32_t baseVPage  = 0;  // first virtual page reserved for this heap
    uint32_t nextVPage  = 0;  // next unallocated virtual page in heap region
    uint32_t maxVPages  = 8;  // maximum pages this heap may grow to
    std::vector<HeapBlock> blocks; 
};
 
class MemMang;
 
class HeapManager
{
public:
    explicit HeapManager(MemMang& mmu, uint32_t pageSize);
    void initProcessHeap(int processId, uint32_t heapBaseVPage, uint32_t maxPages = 8);
    uint32_t alloc(int processId, uint32_t size);

    void freeMemory(int processId, uint32_t addr);

    void freeAll(int processId);

    void dump(int processId) const;

    std::unordered_map<int, ProcessHeap> heaps;
 
private:
    MemMang&  mmu;
    uint32_t  pageSize;
 
    bool growHeap(int processId);
 
    void compact(int processId);
};