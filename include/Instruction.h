#pragma once

#include <cstdint>
struct Instruction
{
    uint32_t opcode;
    uint32_t op1;
    uint32_t op2;
};