/// Routines to manage address spaces (memory for executing user programs).
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "address_space.hh"
#include "threads/system.hh"

#ifdef USE_TLB
#include "machine/mmu.hh"
#endif

#include <string.h>
#include <cstdio>
#include <cstdlib>


/// First, set up the translation from program memory to physical memory.
/// For now, this is really simple (1:1), since we are only uniprogramming,
/// and we have a single unsegmented page table.
AddressSpace::AddressSpace(const char *filename, Thread *_owner)
{
    ASSERT(filename != nullptr);

    ASSERT(_owner != nullptr);

    owner = _owner;
    owner_id = owner->GetThreadId();

    pageTableLock = new Lock("Page Table Lock");

    executable_file = fileSystem->Open(filename);

    ASSERT(executable_file != nullptr);

    exe = new Executable(executable_file);
    ASSERT(exe->CheckMagic());

    // How big is address space?

    unsigned size = exe->GetSize() + USER_STACK_SIZE;
      // We need to increase the size to leave room for the stack.
    numPages = DivRoundUp(size, PAGE_SIZE);
    size = numPages * PAGE_SIZE;

    #ifndef SWAP
    ASSERT(numPages <= freeMemoryMap->CountClear());
      // Check we are not trying to run anything too big -- at least until we
      // have virtual memory.
    #endif

    DEBUG('a', "Initializing address space, num pages %u, size %u\n",
          numPages, size);

    // First, set up the translation.

    pageTable = new TranslationEntry[numPages];

    #ifndef DEMAND_LOADING

    char *mainMemory = machine->mainMemory;

    for (unsigned i = 0; i < numPages; i++) {
        pageTable[i].virtualPage  = i;
        FreeMemoryMapLock->Acquire();
        pageTable[i].physicalPage = freeMemoryMap->Find();
        FreeMemoryMapLock->Release();
        // Zero out the entire address space, to zero the unitialized data
        // segment and the stack segment.
        memset(&mainMemory[pageTable[i].physicalPage * PAGE_SIZE], 0, PAGE_SIZE);
        pageTable[i].valid        = true;
        pageTable[i].use          = false;
        pageTable[i].dirty        = false;
        pageTable[i].readOnly     = false;
          // If the code segment was entirely on a separate page, we could
          // set its pages to be read-only.
    }

    // Then, copy in the code and data segments into memory.
    uint32_t codeSize = exe->GetCodeSize();
    uint32_t initDataSize = exe->GetInitDataSize();

    if (codeSize > 0) {
        uint32_t virtualAddr = exe->GetCodeAddr();
        DEBUG('a', "Initializing code segment, at 0x%X, size %u\n", virtualAddr, codeSize);
        uint32_t sizeLeft = codeSize;
        uint32_t exeOffset = 0;

        while (sizeLeft>0) {
            // Calculate the virtual page number, and offset within the page,
            // from the virtual address.
            unsigned vpn    = (unsigned) virtualAddr / PAGE_SIZE;
            unsigned offset = (unsigned) virtualAddr % PAGE_SIZE;
            uint32_t bytesToCopy = PAGE_SIZE - offset;
            if(sizeLeft < bytesToCopy) bytesToCopy = sizeLeft;
            exe->ReadCodeBlock(&mainMemory[(pageTable[vpn].physicalPage * PAGE_SIZE) + offset], bytesToCopy, exeOffset);
            virtualAddr += bytesToCopy;
            exeOffset += bytesToCopy;
            sizeLeft -= bytesToCopy;
        }
    }
        
    if (initDataSize > 0) {
        uint32_t virtualAddr = exe->GetInitDataAddr();
        DEBUG('a', "Initializing data segment, at 0x%X, size %u\n", virtualAddr, initDataSize);        
        uint32_t sizeLeft = initDataSize;
        uint32_t exeOffset = 0;

        while (sizeLeft>0) {
            // Calculate the virtual page number, and offset within the page,
            // from the virtual address.
            unsigned vpn    = (unsigned) virtualAddr / PAGE_SIZE;
            unsigned offset = (unsigned) virtualAddr % PAGE_SIZE;
            uint32_t bytesToCopy = PAGE_SIZE - offset;
            if(sizeLeft < bytesToCopy) bytesToCopy = sizeLeft;
            exe->ReadDataBlock(&mainMemory[(pageTable[vpn].physicalPage * PAGE_SIZE) + offset], bytesToCopy, exeOffset);
            virtualAddr += bytesToCopy;
            exeOffset += bytesToCopy;
            sizeLeft -= bytesToCopy;
        }
    }

    #else

    for (unsigned i = 0; i < numPages; i++) {
        pageTable[i].virtualPage  = i;
        pageTable[i].physicalPage = 0xFFFFFFFF;
        pageTable[i].valid        = false;
        pageTable[i].use          = false;
        pageTable[i].dirty        = false;
        pageTable[i].readOnly     = false;
    }

    #ifdef SWAP
    SwappedPages = new Bitmap(numPages);
    char fname[64];
    unsigned int owner_id_truncated = (long int)owner_id & 0xFFFF;
    sprintf(fname, SWAP_FILE_PATH, owner_id_truncated);
    if (!fileSystem->Create(fname, size)) { // No lo creamos con tamano 0 porque despues se escribe en cualquier posicion
                                            // (no arrancan escribiendo desde la pos 0)
        DEBUG('e', "No se pudo crear el archivo swap: %s\n", fname);
    }
    #endif

    #endif
}

/// Deallocate an address space.
///
/// Nothing for now!
AddressSpace::~AddressSpace()
{
    if (currentThread) FreeMemoryMapLock->Acquire();
    FreePhysPages();
    if (currentThread) FreeMemoryMapLock->Release();

    delete exe;
    delete executable_file;

    #ifdef SWAP
    delete SwappedPages;
    char filename[64];
    unsigned int owner_id_truncated = (long int)owner_id & 0xFFFF;
    sprintf(filename, SWAP_FILE_PATH, owner_id_truncated);
    fileSystem->Remove(filename);
    #endif
    
    delete pageTableLock;
    delete [] pageTable;
}

/// Set the initial values for the user-level register set.
///
/// We write these directly into the “machine” registers, so that we can
/// immediately jump to user code.  Note that these will be saved/restored
/// into the `currentThread->userRegisters` when this thread is context
/// switched out.
void
AddressSpace::InitRegisters()
{
    for (unsigned i = 0; i < NUM_TOTAL_REGS; i++) {
        machine->WriteRegister(i, 0);
    }

    // Initial program counter -- must be location of `Start`.
    machine->WriteRegister(PC_REG, 0);

    // Need to also tell MIPS where next instruction is, because of branch
    // delay possibility.
    machine->WriteRegister(NEXT_PC_REG, 4);

    // Set the stack register to the end of the address space, where we
    // allocated the stack; but subtract off a bit, to make sure we do not
    // accidentally reference off the end!
    machine->WriteRegister(STACK_REG, numPages * PAGE_SIZE - 16);
    DEBUG('a', "Initializing stack register to %u\n",
          numPages * PAGE_SIZE - 16);
}

/// On a context switch, save any machine state, specific to this address
/// space, that needs saving.
///
/// For now, nothing!
void
AddressSpace::SaveState()
{
    #ifdef USE_TLB
    for(unsigned int i=0; i<TLB_SIZE; i++) {
        TranslationEntry entryTemp = machine->GetMMU()->tlb[i];
        if (entryTemp.valid) {
            currentThread->space->pageTable[entryTemp.virtualPage].dirty = entryTemp.dirty;
            currentThread->space->pageTable[entryTemp.virtualPage].use = entryTemp.use;
            currentThread->space->pageTable[entryTemp.virtualPage].readOnly = entryTemp.readOnly;
        }
    }
    #endif
}

/// On a context switch, restore the machine state so that this address space
/// can run.
///
/// For now, tell the machine where to find the page table.
void
AddressSpace::RestoreState()
{
    #ifdef USE_TLB
    for(unsigned int i=0; i<TLB_SIZE; i++) {
        machine->GetMMU()->tlb[i].valid = false;
    }
    #else
    machine->GetMMU()->pageTable     = pageTable;
    machine->GetMMU()->pageTableSize = numPages;
    #endif
}

void
AddressSpace::FreePhysPages()
{
    for(unsigned i = 0; i < numPages; i++) {
        if (pageTable[i].valid) {
            freeMemoryMap->Clear(pageTable[i].physicalPage);
            #ifdef SWAP
            #ifdef PRPOLICY_FIFO
            framesQueue[pageTable[i].physicalPage] = 0;
            #endif
            #endif
        }
        
    }

}

Thread *
AddressSpace::GetOwner() const {
    return owner;
}

unsigned
AddressSpace::GetVpn(unsigned addr) const {
    return addr / PAGE_SIZE;
}

unsigned
AddressSpace::GetOffset(unsigned addr) const {
    return addr % PAGE_SIZE;
}

void 
AddressSpace::SavePageEntryState(unsigned virtualPage, bool dirty, bool use, bool readOnly) {
    ASSERT(virtualPage < numPages);
    //pageTableLock->Acquire();
    pageTable[virtualPage].dirty = dirty;
    pageTable[virtualPage].use = use;
    pageTable[virtualPage].readOnly = readOnly;
    //pageTableLock->Release();
}


TranslationEntry 
AddressSpace::GetPageEntry(unsigned virtualPage) {
    ASSERT(virtualPage < numPages);
    //pageTableLock->Acquire();
    TranslationEntry t = {};
    t.virtualPage = pageTable[virtualPage].virtualPage;
    t.physicalPage = pageTable[virtualPage].physicalPage;
    t.dirty = pageTable[virtualPage].dirty;
    t.use = pageTable[virtualPage].use;
    t.readOnly = pageTable[virtualPage].readOnly;
    t.valid = pageTable[virtualPage].valid;
    //pageTableLock->Release();
    return t;
}

void 
AddressSpace::SetPageEntry(TranslationEntry e) {
    ASSERT(e.virtualPage < numPages);
    //pageTableLock->Acquire();
    pageTable[e.virtualPage] = e;
    //pageTableLock->Release();
}

Executable *
AddressSpace::GetExe() const {
    return exe;
}

void
AddressSpace::SetAsSwapped(unsigned vpn) {
    //pageTableLock->Acquire();
    SwappedPages->Mark(vpn);
    //pageTableLock->Release();
}

bool
AddressSpace::IsSwapped(unsigned vpn) {
    //pageTableLock->Acquire();
    bool isSwapped = SwappedPages->Test(vpn);
    //pageTableLock->Release();
    return isSwapped;
}

unsigned 
AddressSpace::GetNumPages() const {
    return numPages;
}

unsigned
AddressSpace::GetOwnerId() const {
    return owner_id;
}