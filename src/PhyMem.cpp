#include "PhyMem.h"

PhyMem::PhyMem(size_t size) : memory(size, 0) {} 

uint8_t PhyMem::readByte(uint32_t addr) const 
{
    return memory.at(addr); 
}

void PhyMem::writeByte(uint32_t addr, uint8_t value) 
{
    memory.at(addr) = value;
}