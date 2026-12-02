#pragma once
#include <vector>
#include <cstdint>
//This turns physical memory int a byte array to be passed into the Memeory Manager. 
class PhyMem
{
public:
    explicit PhyMem(size_t size);

    uint8_t readByte(uint32_t addr) const;
    void writeByte(uint32_t addr, uint8_t value);

    std::vector<uint8_t> memory;
private:
    
};