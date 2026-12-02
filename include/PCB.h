#pragma once
#include <cstdint>
#include <vector>
#include <string>

enum class ProcessState
{
    New,
    Ready,
    Running,
    WaitingSleep,   
    WaitingLock,  
    WaitingEvent,    
    Terminated
};

inline std::string stateName(ProcessState s)
{
    switch (s)
    {
        case ProcessState::New:          return "New";
        case ProcessState::Ready:        return "Ready";
        case ProcessState::Running:      return "Running";
        case ProcessState::WaitingSleep: return "WaitingSleep";
        case ProcessState::WaitingLock:  return "WaitingLock";
        case ProcessState::WaitingEvent: return "WaitingEvent";
        case ProcessState::Terminated:   return "Terminated";
    }
    return "Unknown";
}

struct PCB
{

    int      processId   = 0;
    std::string name     = "";       

    uint32_t registers[11]{};
    bool     zeroFlag            = false;
    bool     signFlag            = false;
    uint32_t instructionPointer  = 0;
    uint32_t stackPointer        = 0;

    ProcessState state = ProcessState::Ready;

    int priority        = 1;   
    int timeQuantum     = 25;  

    int clockCycles     = 0;  
    int contextSwitches = 0;  
    int sleepCounter    = 0;  

    uint32_t startAddr      = 0;   
    uint32_t codeSize       = 0;  
    uint32_t dataSize       = 256; 
    uint32_t heapStart      = 0;   
    uint32_t heapEnd        = 0;  
    uint32_t stackSize      = 256; 
    uint32_t processMemSize = 0;   

    int waitingEvent = -1;   

    std::vector<uint32_t> workingSetPages;

    std::vector<int> heldLocks;
};