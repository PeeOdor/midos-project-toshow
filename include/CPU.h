#pragma once
#include "MemMang.h"
#include "Instruction.h"
#include "OPcode.h"

class OS;

class CPU
{
public:
    CPU(MemMang& mmu, OS* os);

    void run();


    uint32_t registers[11]{}; //r1-r10
    uint32_t IP = 0;  // Instruction Pointer
    uint32_t SP = 0;  // Stack Pointer

    bool zeroFlag = false;
    bool signFlag = false;
    bool running = true;

    Instruction fetch();
    void execute(const Instruction& instr);
private:
    MemMang& mmu;
    OS* os;
};