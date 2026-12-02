# MidOS: Simulated Operating System in C++

MidOS is a small operating system and virtual CPU written from scratch in C++17. It loads programs written in a custom assembly language, assembles them into bytecode, and runs several processes at once. Scheduling, paged virtual memory, synchronization and heap allocation are all done in software.

I built it in stages over the semester for CSCI 480 (Principles of Operating Systems) at Northern Illinois University, Spring 2026.

## Features

**Virtual CPU and assembler**
- 11 general-purpose registers, an instruction pointer, a stack pointer, and zero/sign flags
- Fixed 12-byte instructions (opcode plus two operands) read in a fetch-decode-execute loop
- An assembler that turns a text file of assembly programs into bytecode and loads each program as its own process
- Instructions for arithmetic, register and memory moves, stack push/pop, compares, conditional jumps, subroutine calls, and console output

**Process management and scheduling**
- A process control block (PCB) for each process that saves its registers, flags, priority and statistics
- Preemptive priority scheduling with a 25-cycle time quantum and full context switching
- Process states: New, Ready, Running, WaitingSleep, WaitingLock, WaitingEvent and Terminated
- A summary table at the end of each run with clock cycles and context switches per process

**Virtual memory**
- Paged virtual memory: a 64 KB virtual address space (256 pages × 256 bytes) on 2 KB of physical RAM
- A page table with valid and dirty bits, and on-demand page-fault handling
- LRU page replacement that swaps dirty pages out to a simulated disk and back in when needed
- A count of memory accesses, page faults, disk reads and writes, and the page-fault rate

**Synchronization and shared memory**
- 10 mutex locks with wait queues; when a process exits, the OS releases any locks it still holds
- 10 events that processes can signal and wait on
- Shared memory regions that several processes can map into their address space

**Heap allocation**
- A heap for each process that grows a page at a time on demand (up to 8 pages)
- `alloc` and `freememory` instructions, with adjacent free blocks merged to cut down fragmentation
- The whole heap is freed automatically when the process exits

## Building and running

You need g++ with C++17 support.

```bash
make                         # build ./midos
./midos                      # run the default program file (CombinedSamples.txt)
./midos HeapSamples.txt      # run another program file
make clean
```

## Writing programs

A program file holds one or more programs. Each one starts with a `Sample N: <name>` header and becomes its own process. Comments start with `;`, immediate values use `#`, and character literals use `@`.

```asm
Sample 1: Simple Arithmetic
assembly; Add two numbers and print result
movi r1, #10        ; r1 = 10
movi r2, #20        ; r2 = 20
addr r1, r2         ; r1 = r1 + r2
printr r1           ; prints 30
exit
```

**Supported instructions**

| Category | Instructions |
|---|---|
| Arithmetic | `incr`, `decr`, `addi`, `addr` |
| Data movement | `movi`, `movr`, `movmr`, `movrm`, `movmm` |
| Stack | `pushr`, `pushi`, `popr` |
| Compare and jump | `cmpi`, `cmpr`, `jmp`, `jlt`, `jgt`, `je`, `jmpi`, `jlti`, `jgti`, `jei` |
| Subroutines | `call`, `ret` |
| Output | `printr`, `printcr` |
| Synchronization | `acquirelock`, `acquirelocki`, `releaselock`, `releaselocki`, `signalevent`, `signaleventi`, `waitevent`, `waiteventi` |
| Memory | `mapsharedmem`, `alloc`, `freememory` |
| Control | `exit` |

## Sample output

```
[MMU] Physical RAM : 2048 bytes (8 frames of 256 bytes)
[MMU] Virtual space: 65536 bytes (256 pages)
[OS] Shared memory: 2 pages reserved (physical frames 0-1).
[Loader] Process 1 loaded: addr 0x200 - 0x218
[Loader] Process 2 loaded: addr 0x224 - 0x254
Register 1: 42
Register 1: 30

=== Process Statistics ===
PID State       Priority    ClockCycles   CtxSwitches
----------------------------------------------------------
1   Terminated  1           3             1
2   Terminated  1           5             1

=== Virtual Memory Statistics ===
  Total memory accesses : 48
  Page faults           : 0
  Page fault rate       : 0%
```

## Project structure

```
include/   header files
  CPU.h          virtual CPU (registers, fetch/execute)
  OS.h           scheduler, locks, events, shared memory
  PCB.h          process control block and process states
  MemMang.h      paged virtual memory, page table, LRU swapping
  PhyMem.h       physical memory (byte array)
  HeapManager.h  per-process heap allocator
  OPcode.h       instruction set encoding
src/       implementations, plus Program.cpp (assembler and loader) and main.cpp
CombinedSamples.txt   example programs
HeapSamples.txt       heap allocation examples
makefile
```

## Author

Piotr Olechno
