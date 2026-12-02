#include "CPU.h"
#include "OS.h"
#include <iostream>

static constexpr uint32_t STACK_BASE = 0xEFF0;

CPU::CPU(MemMang& mmu, OS* os) : mmu(mmu), os(os)
{
    SP = STACK_BASE;
}

Instruction CPU::fetch()
{
    Instruction instr;
    try
    {
        instr.opcode = mmu.readWord(IP);
        instr.op1    = mmu.readWord(IP + 4);
        instr.op2    = mmu.readWord(IP + 8);
    }
    catch (const std::runtime_error&)
    {
        instr.opcode = static_cast<uint32_t>(Opcode::EXIT);
        instr.op1 = instr.op2 = 0;
    }
    if (instr.opcode == 0x0)
    {
        instr.opcode = static_cast<uint32_t>(Opcode::EXIT);
        instr.op1 = instr.op2 = 0;
    }

    return instr;
}

void CPU::execute(const Instruction& i)
{
    bool advanceIP = true;

    switch (static_cast<Opcode>(i.opcode))
    {
        case Opcode::MOVi:
            registers[i.op1] = i.op2;
            break;

        case Opcode::MOVr:
            registers[i.op1] = registers[i.op2];
            break;

        case Opcode::MOVmr:  // rx = memory[ry]
        {
            uint32_t addr = registers[i.op2];
            uint32_t pg = addr / mmu.pageSize;
            if (mmu.pageTable.find(pg) == mmu.pageTable.end())
            {
                uint32_t got = mmu.allocatePage(os->memoryManager.currentProcessId);
                if (got != pg) { mmu.pageTable[pg] = mmu.pageTable[got]; mmu.pageTable.erase(got); }
            }
            registers[i.op1] = mmu.readWord(addr);
            break;
        }

        case Opcode::MOVrm:  // memory[rx] = ry
        {
            uint32_t addr = registers[i.op1];
            uint32_t pg = addr / mmu.pageSize;
            if (mmu.pageTable.find(pg) == mmu.pageTable.end())
            {
                uint32_t got = mmu.allocatePage(os->memoryManager.currentProcessId);
                if (got != pg) { mmu.pageTable[pg] = mmu.pageTable[got]; mmu.pageTable.erase(got); }
            }
            mmu.writeWord(addr, registers[i.op2]);
            break;
        }

        case Opcode::MOVmm:  // memory[rx] = memory[ry]
        {
            uint32_t src = registers[i.op2];
            uint32_t dst = registers[i.op1];
            for (uint32_t addr : {src, dst})
            {
                uint32_t pg = addr / mmu.pageSize;
                if (mmu.pageTable.find(pg) == mmu.pageTable.end())
                {
                    uint32_t got = mmu.allocatePage(os->memoryManager.currentProcessId);
                    if (got != pg) { mmu.pageTable[pg] = mmu.pageTable[got]; mmu.pageTable.erase(got); }
                }
            }
            mmu.writeWord(dst, mmu.readWord(src));
            break;
        }

        case Opcode::INCR:
            registers[i.op1]++;
            break;

        case Opcode::DECR:
            registers[i.op1]--;
            break;

        case Opcode::ADDI:
            registers[i.op1] += i.op2;
            break;

        case Opcode::ADDR:
            registers[i.op1] += registers[i.op2];
            break;

        case Opcode::CMPi:
        {
            int32_t res = (int32_t)registers[i.op1] - (int32_t)i.op2;
            zeroFlag = (res == 0);
            signFlag = (res < 0);
            break;
        }

        case Opcode::CMPr:
        {
            int32_t res = (int32_t)registers[i.op1] - (int32_t)registers[i.op2];
            zeroFlag = (res == 0);
            signFlag = (res < 0);
            break;
        }

        case Opcode::JMP:
            IP = IP + (int32_t)i.op1 * 3;
            advanceIP = false;
            break;

        case Opcode::JLT:
            if (signFlag && !zeroFlag)
            {
                int32_t off = (int32_t)i.op1;
                IP = (off < 0) ? (IP + off * 3) : (IP + 12 + off * 3);
                advanceIP = false;
            }
            break;

        case Opcode::JGT:
            if (!signFlag && !zeroFlag)
            {
                int32_t off = (int32_t)i.op1;
                IP = (off < 0) ? (IP + off * 3) : (IP + 12 + off * 3);
                advanceIP = false;
            }
            break;

        case Opcode::JE:
            if (zeroFlag)
            {
                int32_t off = (int32_t)i.op1;
                IP = (off < 0) ? (IP + off * 3) : (IP + 12 + off * 3);
                advanceIP = false;
            }
            break;

        case Opcode::PUSHr:
            SP -= 4;
            mmu.writeWord(SP, registers[i.op1]);
            break;

        case Opcode::PUSHi:
            SP -= 4;
            mmu.writeWord(SP, i.op1);
            break;

        case Opcode::POPr:
            registers[i.op1] = mmu.readWord(SP);
            SP += 4;
            break;

        case Opcode::CALL:
        {
            uint32_t returnAddr = IP + 12;
            SP -= 4;
            mmu.writeWord(SP, returnAddr);

            int32_t offset = (i.op2 == 1)
                ? (int32_t)registers[i.op1]
                : (int32_t)i.op1;

            IP = IP + offset * 3;  
            advanceIP = false;
            break;
        }

        case Opcode::RET:
            IP = mmu.readWord(SP);
            SP += 4;
            advanceIP = false;
            break;

        case Opcode::PRINT:
            std::cout << "Register " << i.op1 << ": " << registers[i.op1] << "\n";
            break;

        case Opcode::PRINTC:
            std::cout << (char)(registers[i.op1] & 0xFF) << "\n";
            break;

        case Opcode::SignalEvent:
            os->signalEvent((int)registers[i.op1]);
            break;

        case Opcode::WaitEvent:
            os->waitEvent((int)registers[i.op1]);
            advanceIP = false;
            break;

        case Opcode::SignalEventI:
            os->signalEvent((int)i.op1);
            break;

        case Opcode::WaitEventI:
            os->waitEvent((int)i.op1);
            advanceIP = false;
            break;

        case Opcode::MapSharedMem:
            registers[i.op2] = os->mapSharedMem((int)registers[i.op1]);
            break;

        case Opcode::AcquireLock:
            os->acquireLock((int)registers[i.op1]);
            advanceIP = false; 
            break;

        case Opcode::AcquireLockI:
            os->acquireLock((int)i.op1);
            advanceIP = false;
            break;

        case Opcode::ReleaseLock:
            os->releaseLock((int)registers[i.op1]);
            break;

        case Opcode::ReleaseLockI:
            os->releaseLock((int)i.op1);
            break;

        case Opcode::PRINTm:   // print integer at memory[rx]
        {
            uint32_t addr = registers[i.op1];
            std::cout << "Memory[" << addr << "]: " << mmu.readWord(addr) << "\n";
            break;
        }
        case Opcode::PRINTCm:  // print char at memory[rx]
        {
            uint32_t addr = registers[i.op1];
            std::cout << (char)(mmu.readWord(addr) & 0xFF) << "\n";
            break;
        }

        case Opcode::POPm:     // pop into [rx]
        {
            uint32_t val = mmu.readWord(SP);
            SP += 4;
            mmu.writeWord(registers[i.op1], val);
            break;
        }

        case Opcode::JMPi:
            IP = IP + (int32_t)i.op1 * 3;
            advanceIP = false;
            break;

        case Opcode::JLTi:
            if (signFlag && !zeroFlag)
            { IP = IP + (int32_t)i.op1 * 3; advanceIP = false; }
            break;

        case Opcode::JGTi:
            if (!signFlag && !zeroFlag)
            { IP = IP + (int32_t)i.op1 * 3; advanceIP = false; }
            break;

        case Opcode::JEi:
            if (zeroFlag)
            { IP = IP + (int32_t)i.op1 * 3; advanceIP = false; }
            break;

        case Opcode::JMPa:
            IP = i.op1;
            advanceIP = false;
            break;

        case Opcode::JLTa:
            if (signFlag && !zeroFlag) { IP = i.op1; advanceIP = false; }
            break;

        case Opcode::JGTa:
            if (!signFlag && !zeroFlag) { IP = i.op1; advanceIP = false; }
            break;

        case Opcode::JEa:
            if (zeroFlag) { IP = i.op1; advanceIP = false; }
            break;

        case Opcode::CALLm:
        {
            uint32_t offset = mmu.readWord(registers[i.op1]);
            uint32_t returnAddr = IP + 12;
            SP -= 4;
            mmu.writeWord(SP, returnAddr);
            IP = IP + (int32_t)offset * 3;
            advanceIP = false;
            break;
        }

        case Opcode::Sleep:
            os->sleep((int)registers[i.op1]);
            advanceIP = false;
            break;

        case Opcode::SleepI:
            os->sleep((int)i.op1);
            advanceIP = false;
            break;

        case Opcode::Input:
            registers[i.op1] = os->inputInt();
            break;

        case Opcode::InputC:
            registers[i.op1] = os->inputChar();
            break;

        case Opcode::SetPriority:
            os->setPriority((int)registers[i.op1]);
            break;

        case Opcode::SetPriorityI:
            os->setPriority((int)i.op1);
            break;

        case Opcode::Alloc:
        {
            uint32_t size = registers[i.op1];
            int pid = os->currentProcessId();
            uint32_t addr = os->heapAlloc(pid, size);
            registers[i.op2] = addr;   // 0 if allocation failed
            break;
        }

        case Opcode::FreeMemory:
        {
            uint32_t addr = registers[i.op1];
            int pid = os->currentProcessId();
            os->heapFree(pid, addr);
            break;
        }

        case Opcode::EXIT:
            advanceIP = false;
            break;

        default:
            std::cerr << "[CPU] Unknown opcode: 0x" << std::hex << i.opcode
                      << std::dec << "\n";
            advanceIP = false;
            running = false;
            break;
    }

    if (advanceIP) IP += 12;
}

void CPU::run()
{
    while (running)
    {
        Instruction instr = fetch();
        execute(instr);
    }
}