#include <sstream>
#include <fstream>
#include <iostream>
#include <string>
#include <algorithm>
#include <vector>
#include "MemMang.h"
#include "OS.h"
#include "OPcode.h"
#include "Program.h"


static std::string trim(std::string s)
{
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    auto last = s.find_last_not_of(" \t\r\n");
    if (last != std::string::npos) s.erase(last + 1);
    else s.clear();
    return s;
}

static std::string stripComma(std::string s)
{
    s.erase(std::remove(s.begin(), s.end(), ','), s.end());
    return trim(s);
}

static std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}



static int parseReg(const std::string& raw)
{
    std::string s = stripComma(raw);
    if (s.size() >= 2 && (s[0] == 'r' || s[0] == 'R'))
        return s[1] - '0';
    return 0;
}


static int32_t parseImm(const std::string& raw)
{
    std::string s = stripComma(raw);
    if (s.empty()) return 0;
    if (s[0] == '#') return std::stoi(s.substr(1));
    if (s[0] == '@' && s.size() >= 2) return (int32_t)(unsigned char)s[1];
    return std::stoi(s);
}


static bool isPageMapped(MemMang& mmu, uint32_t vpage)
{
    return mmu.pageTable.count(vpage) > 0;
}

static void ensureMapped(OS& os, uint32_t addr, int processId = -1)
{
    uint32_t vpage = addr / os.memoryManager.pageSize;
    if (isPageMapped(os.memoryManager, vpage)) return;

    uint32_t got = os.memoryManager.allocatePage(processId);
    if (got != vpage)
    {
        os.memoryManager.pageTable[vpage] = os.memoryManager.pageTable[got];
        os.memoryManager.pageTable[vpage].diskBlock = vpage; 
        os.memoryManager.pageTable.erase(got);
    }
}


static void writeInstr(OS& os, uint32_t addr, uint32_t opcode, uint32_t op1, uint32_t op2)
{

    ensureMapped(os, addr);
    ensureMapped(os, addr + 8);
    os.memoryManager.writeWord(addr,     opcode);
    os.memoryManager.writeWord(addr + 4, op1);
    os.memoryManager.writeWord(addr + 8, op2);
}


static bool isSampleHeader(const std::string& line)
{
    if (line.size() < 6) return false;
    return toLower(line).substr(0, 6) == "sample";
}

static bool isMetaLine(const std::string& line)
{
    if (line.empty()) return true;
    if (line[0] == ';') return true;                        // full-line comment
    if (isSampleHeader(line)) return true;                  // "Sample N: ..."
    if (toLower(line).substr(0, 8) == "assembly") return true; // "assembly; ..."
    return false;
}

static bool encodeLine(OS& os, const std::string& rawLine, uint32_t addr, int processId = -1)
{
    std::string line = rawLine;
    size_t semi = line.find(';');
    if (semi != std::string::npos) line = line.substr(0, semi);
    line = trim(line);
    if (line.empty()) return false;

    if (isMetaLine(line)) return false;

    std::stringstream ss(line);
    std::string op;
    ss >> op;
    std::string opL = toLower(op);

    auto nextTok = [&]() -> std::string { std::string t; ss >> t; return t; };

    if (opL == "movi")
    {
        auto r = nextTok(); auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MOVi, parseReg(r), (uint32_t)parseImm(v));
    }
    else if (opL == "movr")
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MOVr, parseReg(r1), parseReg(r2));
    }
    else if (opL == "movrm")    // memory[rx] = ry
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MOVrm, parseReg(r1), parseReg(r2));
    }
    else if (opL == "movmr")    // rx = memory[ry]
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MOVmr, parseReg(r1), parseReg(r2));
    }
    else if (opL == "movmm")    // memory[rx] = memory[ry]
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MOVmm, parseReg(r1), parseReg(r2));
    }

    else if (opL == "incr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::INCR, parseReg(r), 0);
    }
    else if (opL == "decr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::DECR, parseReg(r), 0);
    }
    else if (opL == "addi")
    {
        auto r = nextTok(); auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::ADDI, parseReg(r), (uint32_t)parseImm(v));
    }
    else if (opL == "addr")
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::ADDR, parseReg(r1), parseReg(r2));
    }

    else if (opL == "printr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::PRINT, parseReg(r), 0);
    }
    else if (opL == "printcr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::PRINTC, parseReg(r), 0);
    }

    else if (opL == "pushr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::PUSHr, parseReg(r), 0);
    }
    else if (opL == "pushi")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::PUSHi, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "popr")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::POPr, parseReg(r), 0);
    }

    else if (opL == "cmpi")
    {
        auto r = nextTok(); auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::CMPi, parseReg(r), (uint32_t)parseImm(v));
    }
    else if (opL == "cmpr")
    {
        auto r1 = nextTok(); auto r2 = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::CMPr, parseReg(r1), parseReg(r2));
    }

    else if (opL == "jmp" || opL == "jmpi")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::JMP, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "jlt" || opL == "jlti")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::JLT, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "jgt" || opL == "jgti")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::JGT, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "je" || opL == "jei")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::JE, (uint32_t)parseImm(v), 0);
    }

    else if (opL == "call")
    {
        auto tok = stripComma(nextTok());
        if (!tok.empty() && (tok[0] == 'r' || tok[0] == 'R'))
            writeInstr(os, addr, (uint32_t)Opcode::CALL, parseReg(tok), 1);
        else
            writeInstr(os, addr, (uint32_t)Opcode::CALL, (uint32_t)parseImm(tok), 0);
    }
    else if (opL == "ret")
    {
        writeInstr(os, addr, (uint32_t)Opcode::RET, 0, 0);
    }

    else if (opL == "signaleventi")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::SignalEventI, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "waiteventi")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::WaitEventI, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "signalevent")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::SignalEvent, parseReg(r), 0);
    }
    else if (opL == "waitevent")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::WaitEvent, parseReg(r), 0);
    }

    else if (opL == "mapsharedmem")
    {
        auto rx = nextTok(); auto ry = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::MapSharedMem, parseReg(rx), parseReg(ry));
    }

    else if (opL == "acquirelocki")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::AcquireLockI, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "acquirelock")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::AcquireLock, parseReg(r), 0);
    }
    else if (opL == "releaselocki")
    {
        auto v = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::ReleaseLockI, (uint32_t)parseImm(v), 0);
    }
    else if (opL == "releaselock")
    {
        auto r = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::ReleaseLock, parseReg(r), 0);
    }

    else if (opL == "alloc")
    {
        auto rx = nextTok(); auto ry = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::Alloc, parseReg(rx), parseReg(ry));
    }
    else if (opL == "freememory")
    {
        auto rx = nextTok();
        writeInstr(os, addr, (uint32_t)Opcode::FreeMemory, parseReg(rx), 0);
    }

    else if (opL == "exit")
    {
        writeInstr(os, addr, (uint32_t)Opcode::EXIT, 0, 0);
    }

    else
    {
        std::cerr << "[Program] Unknown instruction ignored: \"" << op << "\"\n";
        return false;
    }

    return true;
}


static void finalizeProcess(OS& os, const std::vector<std::string>& lines,
                             uint32_t& baseAddr, int processId)
{
    uint32_t addr = baseAddr;

    for (const auto& raw : lines)
    {
        std::string line = raw;
        size_t semi = line.find(';');
        if (semi != std::string::npos) line = line.substr(0, semi);
        line = trim(line);
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string op; ss >> op;
        std::string opL = toLower(op);

        if (opL == "movrm" || opL == "movmr" || opL == "movmm")
        {
            (void)opL;
        }

        if (opL == "movi")
        {
            std::string regTok, valTok;
            ss >> regTok >> valTok;
            valTok = stripComma(valTok);
            if (!valTok.empty() && valTok[0] == '#')
            {
                int32_t val = std::stoi(valTok.substr(1));
                if (val >= (int32_t)os.memoryManager.pageSize)
                {
                    uint32_t dataPage = (uint32_t)val / os.memoryManager.pageSize;
                    if (!isPageMapped(os.memoryManager, dataPage))
                    {

                        uint32_t got = os.memoryManager.allocatePage(processId);
                        if (got != dataPage)
                        {
                            os.memoryManager.pageTable[dataPage] =
                                os.memoryManager.pageTable[got];
                            os.memoryManager.pageTable.erase(got);
                        }
                    }
                }
            }
        }
    }

    for (const auto& line : lines)
        if (encodeLine(os, line, addr, processId))
            addr += 12;

    PCB p;
    p.processId = processId;
    p.startAddr  = baseAddr;
    os.addProcess(p);

    std::cout << "[Loader] Process " << processId
              << " loaded: addr 0x" << std::hex << baseAddr
              << " - 0x" << (addr > 0 ? addr - 12 : 0) << std::dec << "\n";

    baseAddr = addr;
}

void loadProgram(OS& os, const std::string& filename)
{
    std::ifstream file(filename);
    if (!file)
    {
        std::cerr << "Cannot open program file: " << filename << "\n";
        return;
    }

  
    uint32_t baseAddr = NUM_SHARED_PAGES * os.memoryManager.pageSize;

    std::vector<std::string> currentBlock;
    int processId = 1;
    std::string line;

    auto flushSubroutine = [&]()
    {
        if (currentBlock.empty()) return;
        uint32_t addr = baseAddr;
        int written = 0;
        for (const auto& l : currentBlock)
            if (encodeLine(os, l, addr, -1)) { addr += 12; written++; }
        if (written > 0)
            std::cout << "[Loader] Subroutine block (" << written
                      << " instrs) written at 0x" << std::hex << baseAddr
                      << std::dec << " (not a separate process)\n";
        baseAddr = addr;  
        currentBlock.clear();
    };

    while (std::getline(file, line))
    {
        line = trim(line);
        if (line.empty()) continue;
        if (isSampleHeader(line))
        {
            if (!currentBlock.empty())
                flushSubroutine();
            continue;
        }

        // Skip other meta lines (pure comments, "assembly" tags)
        if (isMetaLine(line)) continue;

        currentBlock.push_back(line);

        // Detect end of process: instruction token (before comment) is "exit"
        std::string check = line;
        size_t semi = check.find(';');
        if (semi != std::string::npos) check = check.substr(0, semi);
        check = trim(check);

        if (toLower(check) == "exit")
        {
            finalizeProcess(os, currentBlock, baseAddr, processId++);
            currentBlock.clear();

        }
    }

    // Flush any remaining subroutine block at EOF
    if (!currentBlock.empty())
        flushSubroutine();
}