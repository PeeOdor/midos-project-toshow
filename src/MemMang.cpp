#include "MemMang.h"
#include <stdexcept>
#include <string>
#include <iostream>
#include <algorithm>
#include <limits>

MemMang::MemMang(size_t physSize, uint32_t numVirtualPages_, uint32_t pageSize_)
    : phys(physSize),
      pageSize(pageSize_),
      numVirtualPages(numVirtualPages_)
{
    numFrames = static_cast<uint32_t>(physSize / pageSize);
    frameFree.assign(numFrames, true);

    // Pre-allocate disk store: one slot per virtual page, each pageSize bytes.
    disk.assign(numVirtualPages, std::vector<uint8_t>(pageSize, 0));

    std::cout << "[MMU] Physical RAM : " << physSize << " bytes ("
              << numFrames << " frames of " << pageSize << " bytes)\n";
    std::cout << "[MMU] Virtual space: " << numVirtualPages * pageSize
              << " bytes (" << numVirtualPages << " pages)\n";
}

uint32_t MemMang::getFreeFrame()
{
    for (uint32_t f = 0; f < numFrames; ++f)
        if (frameFree[f]) { frameFree[f] = false; return f; }

    return evictLRU();
}

uint32_t MemMang::evictLRU()
{
    uint32_t victim     = 0;
    uint64_t oldest     = std::numeric_limits<uint64_t>::max();
    bool     foundAny   = false;

    for (auto& [vpage, entry] : pageTable)
    {
        if (!entry.isValid) continue;


        if (entry.physicalFrame < 2) continue;

        if (entry.lastUsed < oldest)
        {
            oldest   = entry.lastUsed;
            victim   = vpage;
            foundAny = true;
        }
    }

    if (!foundAny)
        throw std::runtime_error("[MMU] No evictable page found — out of memory");

    PageEntry& e = pageTable[victim];
    uint32_t   frame = e.physicalFrame;

    if (e.isDirty)
    {
        swapOut(victim);
        diskWrites++;
        lastEvictMsg = "[MMU] Evict (dirty) vpage " + std::to_string(victim)
                     + " from frame " + std::to_string(frame)
                     + " -> disk block " + std::to_string(e.diskBlock);
    }
    else
    {
        lastEvictMsg = "[MMU] Evict (clean) vpage " + std::to_string(victim)
                     + " from frame " + std::to_string(frame)
                     + " (no disk write needed)";
    }

    e.isValid = false;
    e.isDirty = false;
    frameFree[frame] = false;
    return frame;
}

void MemMang::swapOut(uint32_t virtualPage)
{
    PageEntry& e = pageTable[virtualPage];
    uint32_t physBase = e.physicalFrame * pageSize;
    for (uint32_t b = 0; b < pageSize; ++b)
        disk[e.diskBlock][b] = phys.readByte(physBase + b);
    e.onDisk = true;
}


void MemMang::swapIn(uint32_t virtualPage, uint32_t frame)
{
    PageEntry& e = pageTable[virtualPage];
    uint32_t physBase = frame * pageSize;
    if (e.onDisk)
    {
        for (uint32_t b = 0; b < pageSize; ++b)
            phys.writeByte(physBase + b, disk[e.diskBlock][b]);
        diskReads++;
    }
    else
    {
        for (uint32_t b = 0; b < pageSize; ++b)
            phys.writeByte(physBase + b, 0);
    }
    e.physicalFrame = frame;
    e.isValid       = true;
    e.isDirty       = false;
}


void MemMang::pageFault(uint32_t virtualPage)
{
    pageFaults++;
    lastEvictMsg.clear();

    uint32_t frame = getFreeFrame();  
    swapIn(virtualPage, frame);

    std::cout << "\n";
    if (!lastEvictMsg.empty())
        std::cout << lastEvictMsg << "\n";
    std::cout << "[MMU] Page fault: vpage " << virtualPage
              << " -> loaded into frame " << frame << "\n" << std::flush;

    PageEntry& e = pageTable[virtualPage];
    e.lastUsed = ++tick;
}


uint32_t MemMang::translateAddress(uint32_t virtualAddr, bool isWrite)
{
    uint32_t vpage  = virtualAddr / pageSize;
    uint32_t offset = virtualAddr % pageSize;

    auto it = pageTable.find(vpage);
    if (it == pageTable.end())
        throw std::runtime_error("[MMU] Unmapped virtual page: " +
                                 std::to_string(vpage) +
                                 " (addr " + std::to_string(virtualAddr) + ")");

    PageEntry& e = it->second;

    if (!e.isValid)
        pageFault(vpage);


    e.lastUsed = ++tick;
    memoryAccesses++;

    if (isWrite)
        e.isDirty = true;

    return e.physicalFrame * pageSize + offset;
}


uint32_t MemMang::readWord(uint32_t addr)
{
    uint32_t physAddr = translateAddress(addr, false);
    uint32_t val = 0;
    for (int i = 0; i < 4; ++i)
        val = (val << 8) | phys.readByte(physAddr + i);
    return val;
}

void MemMang::writeWord(uint32_t addr, uint32_t value)
{
    uint32_t physAddr = translateAddress(addr, true);
    for (int i = 3; i >= 0; --i)
    {
        phys.writeByte(physAddr + i, value & 0xFF);
        value >>= 8;
    }
}

void MemMang::mapPage(uint32_t virtualPage, uint32_t physicalFrame, int processId)
{
    if (physicalFrame >= numFrames)
    {
        uint32_t got = allocatePage(processId);
        if (got != virtualPage)
        {
            pageTable[virtualPage] = pageTable[got];
            pageTable.erase(got);
        }
        pageTable[virtualPage].processId = processId;
        return;
    }

    frameFree[physicalFrame] = false;

    PageEntry& e    = pageTable[virtualPage];
    e.physicalFrame = physicalFrame;
    e.isValid       = true;
    e.isDirty       = false;
    e.lastUsed      = ++tick;
    e.processId     = processId;
    e.diskBlock     = virtualPage;
    e.onDisk        = false;
}


uint32_t MemMang::allocatePage(int processId)
{

    uint32_t vpage = 0;
    for (vpage = 0; vpage < numVirtualPages; ++vpage)
        if (pageTable.find(vpage) == pageTable.end()) break;

    if (vpage >= numVirtualPages)
        throw std::runtime_error("[MMU] Virtual address space exhausted");

    uint32_t frame = getFreeFrame();

    PageEntry e;
    e.physicalFrame = frame;
    e.isValid       = true;
    e.isDirty       = false;
    e.lastUsed      = ++tick;
    e.processId     = processId;
    e.diskBlock     = vpage;  
    e.onDisk        = false;
    pageTable[vpage] = e;

  
    uint32_t physBase = frame * pageSize;
    for (uint32_t b = 0; b < pageSize; ++b)
        phys.writeByte(physBase + b, 0);

    frameFree[frame] = false;
    return vpage;
}

void MemMang::writeByteVirtual(uint32_t addr, uint8_t value)
{
    uint32_t physAddr = translateAddress(addr, true);
    phys.writeByte(physAddr, value);
}

uint8_t MemMang::readByteVirtual(uint32_t addr)
{
    uint32_t physAddr = translateAddress(addr, false);
    return phys.readByte(physAddr);
}