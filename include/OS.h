#pragma once
#include "MemMang.h"
#include "HeapManager.h"
#include "CPU.h"
#include "PCB.h"
#include <vector>
#include <string>
#include <queue>

static constexpr int NUM_LOCKS  = 10;
static constexpr int NUM_EVENTS = 10;
static constexpr int NUM_SHARED_PAGES = 2; 

class OS
{
public:
    OS(size_t physSize = 2048, uint32_t numVirtPages = 64, uint32_t pageSize = 256)
        : memoryManager(physSize, numVirtPages, pageSize),
          cpu(memoryManager, this),
          heapManager(memoryManager, pageSize),
          currentProcessIndex(-1)
    {
        initSharedMemory();
        initLocks();
    }

    void run();
    void addProcess(const PCB& process);

    void signalEvent(int eventId);
    void waitEvent(int eventId);

    void acquireLock(int lockId);
    void releaseLock(int lockId);

    uint32_t heapAlloc(int processId, uint32_t size);
    void     heapFree (int processId, uint32_t addr);

    int currentProcessId() const
    {
        if (currentProcessIndex < 0) return -1;
        return processTable[currentProcessIndex].processId;
    }

    uint32_t mapSharedMem(int regionId);

    void sleep(int cycles);         
    uint32_t inputInt();             
    uint32_t inputChar();         
    void setPriority(int priority);   

    MemMang  memoryManager;
    uint32_t sharedMemStartPage = 0;

private:
    CPU         cpu;
    HeapManager heapManager;
    std::vector<PCB> processTable;
    int currentProcessIndex = -1;

    void contextSwitch();
    void initSharedMemory();
    void initLocks();
    void releaseLocksForProcess(int procIndex);

    struct Event
    {
        bool signaled = false;
        std::vector<int> waitingProcesses;
    };
    std::vector<Event> events = std::vector<Event>(NUM_EVENTS);

    struct Lock
    {
        bool held = false;
        int ownerProcessIndex = -1;          
        std::vector<int> waitingProcesses;
    };
    std::vector<Lock> locks = std::vector<Lock>(NUM_LOCKS);
    
};
