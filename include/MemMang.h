#pragma once
#include "PhyMem.h"
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <string>


struct PageEntry
{
    uint32_t physicalFrame = 0;    
    bool     isValid       = false; 
    bool     isDirty       = false; 
    uint64_t lastUsed      = 0;    
    int      processId     = -1;  
    uint32_t diskBlock     = 0;   
    bool     onDisk        = false; 
};

class MemMang
{
public:
    explicit MemMang(size_t physSize,
                     uint32_t numVirtualPages = 64,
                     uint32_t pageSize = 256);


    uint32_t readWord (uint32_t virtualAddr);
    void     writeWord(uint32_t virtualAddr, uint32_t value);

    void mapPage(uint32_t virtualPage, uint32_t physicalFrame,
                 int processId = -1);

    uint32_t allocatePage(int processId);

    void    writeByteVirtual(uint32_t addr, uint8_t value);
    uint8_t readByteVirtual (uint32_t addr);

    int currentProcessId = -1;

    uint64_t pageFaults   = 0;
    uint64_t diskWrites   = 0;
    uint64_t diskReads    = 0;
    uint64_t memoryAccesses = 0;

    PhyMem   phys;
    uint32_t pageSize;
    uint32_t numVirtualPages;

    std::unordered_map<uint32_t, PageEntry> pageTable;

    std::vector<bool> frameFree;
    uint32_t          numFrames;

    uint64_t tick = 0;
    std::string lastEvictMsg;

    std::vector<std::vector<uint8_t>> disk;

private:
    uint32_t translateAddress(uint32_t virtualAddr, bool isWrite);

    void pageFault(uint32_t virtualPage);

    uint32_t evictLRU();
    uint32_t getFreeFrame();
    
    void swapOut(uint32_t virtualPage);


    void swapIn(uint32_t virtualPage, uint32_t frame);
};