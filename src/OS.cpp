#include "OS.h"
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <climits>


static bool allTerminated(const std::vector<PCB>& table)
{
    for (const auto& p : table)
        if (p.state != ProcessState::Terminated)
            return false;
    return true;
}


static bool allBlocked(const std::vector<PCB>& table)
{
    for (const auto& p : table)
        if (p.state == ProcessState::Ready || p.state == ProcessState::Running)
            return false;
    return true;
}


void OS::initSharedMemory()
{
    sharedMemStartPage = 0;

    for (uint32_t pg = 0; pg < (uint32_t)NUM_SHARED_PAGES; ++pg)
    {
        memoryManager.mapPage(pg, pg, -1); 

      
        uint32_t base = pg * memoryManager.pageSize;
        for (uint32_t b = 0; b < memoryManager.pageSize; ++b)
            memoryManager.phys.writeByte(base + b, 0);
    }

    std::cout << "[OS] Shared memory: " << NUM_SHARED_PAGES
              << " pages reserved (physical frames 0-"
              << NUM_SHARED_PAGES - 1 << ").\n";
}

void OS::initLocks()
{
    
}

void OS::addProcess(const PCB& process)
{
    processTable.push_back(process);

    uint32_t heapBaseVPage = 32 + (uint32_t)((process.processId - 1) * 8);
    heapManager.initProcessHeap(process.processId, heapBaseVPage, 8);
}



uint32_t OS::mapSharedMem(int regionId)
{
    if (regionId < 0 || regionId >= NUM_SHARED_PAGES)
    {
        std::cerr << "[OS] MapSharedMem: invalid region " << regionId << "\n";
        return 0;
    }

    if (currentProcessIndex < 0) return 0;
    uint32_t virtualPage = 0xF000 + (uint32_t)regionId;

    uint32_t physicalPage = sharedMemStartPage + (uint32_t)regionId;

    memoryManager.mapPage(virtualPage, physicalPage);

    PCB& proc = processTable[currentProcessIndex];
    bool alreadyMapped = false;
    for (auto pg : proc.workingSetPages)
        if (pg == virtualPage) { alreadyMapped = true; break; }
    if (!alreadyMapped)
        proc.workingSetPages.push_back(virtualPage);

    uint32_t virtualAddr = virtualPage * memoryManager.pageSize;

    std::cout << "[OS] Process " << proc.processId
              << " mapped shared region " << regionId
              << " -> virtual addr 0x" << std::hex << virtualAddr
              << std::dec << "\n";

    return virtualAddr;
}



void OS::acquireLock(int lockId)
{
    if (lockId < 0 || lockId >= NUM_LOCKS) return; 

    Lock& lk = locks[lockId];

    if (!lk.held)
    {
        lk.held = true;
        lk.ownerProcessIndex = currentProcessIndex;

        PCB& proc = processTable[currentProcessIndex];
        proc.heldLocks.push_back(lockId);

        std::cout << "[OS] Process " << proc.processId
                  << " acquired lock " << lockId << "\n";
    }
    else if (lk.ownerProcessIndex == currentProcessIndex)
    {
    }
    else
    {
        PCB& proc = processTable[currentProcessIndex];
        proc.state = ProcessState::WaitingLock;
        lk.waitingProcesses.push_back(currentProcessIndex);

        std::cout << "[OS] Process " << proc.processId
                  << " blocked waiting for lock " << lockId << "\n";

        contextSwitch();
    }
}

void OS::releaseLock(int lockId)
{
    if (lockId < 0 || lockId >= NUM_LOCKS) return;

    Lock& lk = locks[lockId];


    if (!lk.held || lk.ownerProcessIndex != currentProcessIndex) return;

    PCB& owner = processTable[currentProcessIndex];
    auto& hl = owner.heldLocks;
    hl.erase(std::remove(hl.begin(), hl.end(), lockId), hl.end());

    std::cout << "[OS] Process " << owner.processId
              << " released lock " << lockId << "\n";

    if (!lk.waitingProcesses.empty())
    {
        int nextIdx = lk.waitingProcesses.front();
        lk.waitingProcesses.erase(lk.waitingProcesses.begin());

        lk.ownerProcessIndex = nextIdx;
        PCB& next = processTable[nextIdx];
        next.state = ProcessState::Ready;   
        next.heldLocks.push_back(lockId);

        std::cout << "[OS] Lock " << lockId
                  << " handed to process " << next.processId << "\n";
    }
    else
    {
        lk.held = false;
        lk.ownerProcessIndex = -1;
    }
}

void OS::releaseLocksForProcess(int procIndex)
{
    PCB& proc = processTable[procIndex];
    std::vector<int> held = proc.heldLocks;
    for (int lockId : held)
    {
        int saved = currentProcessIndex;
        currentProcessIndex = procIndex;
        releaseLock(lockId);
        currentProcessIndex = saved;
    }
}

void OS::signalEvent(int eventId)
{
    if (eventId < 0 || eventId >= NUM_EVENTS) return;

    Event& e = events[eventId];
    e.signaled = true;

    for (int idx : e.waitingProcesses)
    {
        PCB& p = processTable[idx];
        if (p.state == ProcessState::WaitingEvent)
        {
            p.state = ProcessState::Ready;
            p.waitingEvent = -1;
        }
    }
    e.waitingProcesses.clear();

    contextSwitch();
}

void OS::waitEvent(int eventId)
{
    if (eventId < 0 || eventId >= NUM_EVENTS) return;

    Event& e = events[eventId];
    PCB& current = processTable[currentProcessIndex];

    if (!e.signaled)
    {
        current.state = ProcessState::WaitingEvent;
        current.waitingEvent = eventId;
        e.waitingProcesses.push_back(currentProcessIndex);
        contextSwitch();
    }
    else
    {
        e.signaled = false;
    }
}

uint32_t OS::heapAlloc(int processId, uint32_t size)
{
    return heapManager.alloc(processId, size);
}

void OS::heapFree(int processId, uint32_t addr)
{
    heapManager.freeMemory(processId, addr);
}


void OS::sleep(int cycles)
{
    if (currentProcessIndex < 0) return;
    PCB& cur = processTable[currentProcessIndex];
    cur.sleepCounter = (cycles <= 0) ? INT32_MAX : cycles;
    cur.state = ProcessState::WaitingSleep;
    std::cout << "[OS] Process " << cur.processId
              << " sleeping for " << cycles << " cycles\n";
    contextSwitch();
}

uint32_t OS::inputInt()
{
    uint32_t val = 0;
    std::cout << "[Input] Enter integer: ";
    std::cin >> val;
    return val;
}

uint32_t OS::inputChar()
{
    char c = 0;
    std::cout << "[Input] Enter character: ";
    std::cin >> c;
    return (uint32_t)(unsigned char)c;
}

void OS::setPriority(int priority)
{
    if (currentProcessIndex < 0) return;
    int clamped = std::max(1, std::min(32, priority));
    PCB& cur = processTable[currentProcessIndex];
    std::cout << "[OS] Process " << cur.processId
              << " priority: " << cur.priority << " -> " << clamped << "\n";
    cur.priority = clamped;
}

void OS::contextSwitch()
{

    if (currentProcessIndex >= 0)
    {
        PCB& cur = processTable[currentProcessIndex];
        for (int i = 0; i < 11; i++)
            cur.registers[i] = cpu.registers[i];
        cur.instructionPointer = cpu.IP;
        cur.stackPointer       = cpu.SP;
        cur.zeroFlag           = cpu.zeroFlag;
        cur.signFlag           = cpu.signFlag;

        if (cur.state == ProcessState::Running)
            cur.state = ProcessState::Ready;

        cur.contextSwitches++;
    }

    int  best      = -1;
    int  bestPrio  = -1;
    int  count     = (int)processTable.size();

    for (int i = 1; i <= count; i++)
    {
        int idx = (currentProcessIndex + i) % count;
        const PCB& p = processTable[idx];
        if (p.state != ProcessState::Ready) continue;
        if (p.priority > bestPrio)
        {
            bestPrio = p.priority;
            best     = idx;
        }
    }

    if (best < 0)
    {
        cpu.running = false;
        return;
    }

    currentProcessIndex = best;
    PCB& next = processTable[currentProcessIndex];

    for (int i = 0; i < 11; i++)
        cpu.registers[i] = next.registers[i];

    cpu.IP       = next.instructionPointer ? next.instructionPointer : next.startAddr;
    cpu.SP       = next.stackPointer ? next.stackPointer : cpu.SP;
    cpu.zeroFlag = next.zeroFlag;
    cpu.signFlag = next.signFlag;
    next.state   = ProcessState::Running;

    memoryManager.currentProcessId = next.processId;
}
void OS::run()
{
    if (processTable.empty()) return;

    const int QUANTUM            = 25;  
    const int MAX_PROCESS_CYCLES = 500;
    int instrCount = 0;
    int globalTick = 0;         

    cpu.running = true;
    contextSwitch();

    while (cpu.running)
    {
        if (allTerminated(processTable))
        {
            cpu.running = false;
            break;
        }
        globalTick++;
        for (auto& p : processTable)
        {
            if (p.state != ProcessState::WaitingSleep) continue;
            if (p.sleepCounter == INT32_MAX) continue;  
            p.sleepCounter--;
            if (p.sleepCounter <= 0)
            {
                p.sleepCounter = 0;
                p.state = ProcessState::Ready;
                std::cout << "[OS] Process " << p.processId << " woke up\n";
            }
        }

        if (allBlocked(processTable))
        {
            int minSleep = INT32_MAX;
            for (const auto& p : processTable)
                if (p.state == ProcessState::WaitingSleep && p.sleepCounter < minSleep)
                    minSleep = p.sleepCounter;

            if (minSleep == INT32_MAX)
            {
                std::cout << "[OS] All processes permanently blocked — deadlock.\n";
                cpu.running = false;
                break;
            }
            for (auto& p : processTable)
                if (p.state == ProcessState::WaitingSleep)
                {
                    p.sleepCounter -= minSleep;
                    if (p.sleepCounter <= 0) { p.sleepCounter = 0; p.state = ProcessState::Ready; }
                }
            globalTick += minSleep;
            contextSwitch();
            continue;
        }

        Instruction instr = cpu.fetch();
        cpu.execute(instr);
        instrCount++;

        PCB& current = processTable[currentProcessIndex];
        current.clockCycles++;

        if (current.clockCycles >= MAX_PROCESS_CYCLES)
        {
            std::cout << "[OS] Process " << current.processId
                      << " exceeded cycle limit — terminating.\n";
            releaseLocksForProcess(currentProcessIndex);
            heapManager.freeAll(current.processId);
            current.state = ProcessState::Terminated;
            current.instructionPointer = 0;
            instrCount = 0;
            contextSwitch();
            continue;
        }

        if (instr.opcode == static_cast<uint32_t>(Opcode::EXIT))
        {
            releaseLocksForProcess(currentProcessIndex);
            heapManager.freeAll(current.processId);
            current.state = ProcessState::Terminated;
            current.instructionPointer = 0;
            instrCount = 0;
            contextSwitch();
            continue;
        }

        if (instrCount >= QUANTUM)
        {
            instrCount = 0;
            contextSwitch();
        }
    }

    std::cout << "\nNO READY PROCESSES REMAINING.\n";

    std::cout << "\n=== Process Statistics ===\n";
    std::cout << std::left
              << std::setw(4)  << "PID"
              << std::setw(12) << "State"
              << std::setw(12) << "Priority"
              << std::setw(14) << "ClockCycles"
              << std::setw(16) << "CtxSwitches"
              << "\n";
    std::cout << std::string(58, '-') << "\n";
    int totalCycles = 0, totalSwitches = 0;
    for (const auto& p : processTable)
    {
        std::cout << std::setw(4)  << p.processId
                  << std::setw(12) << stateName(p.state)
                  << std::setw(12) << p.priority
                  << std::setw(14) << p.clockCycles
                  << std::setw(16) << p.contextSwitches
                  << "\n";
        totalCycles   += p.clockCycles;
        totalSwitches += p.contextSwitches;
    }
    std::cout << std::string(58, '-') << "\n";
    std::cout << std::setw(16) << "TOTAL"
              << std::setw(12) << ""
              << std::setw(14) << totalCycles
              << std::setw(16) << totalSwitches << "\n";
    std::cout << "==========================\n";

    std::cout << "\n=== Virtual Memory Statistics ===\n";
    std::cout << "  Total memory accesses : " << memoryManager.memoryAccesses << "\n";
    std::cout << "  Page faults           : " << memoryManager.pageFaults     << "\n";
    std::cout << "  Disk writes (evictions): " << memoryManager.diskWrites    << "\n";
    std::cout << "  Disk reads  (swap-ins) : " << memoryManager.diskReads     << "\n";
    if (memoryManager.memoryAccesses > 0)
    {
        double faultRate = 100.0 * memoryManager.pageFaults / memoryManager.memoryAccesses;
        std::cout << "  Page fault rate       : " << faultRate << "%\n";
    }
    std::cout << "=================================\n";
}