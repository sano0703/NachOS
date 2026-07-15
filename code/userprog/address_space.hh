/// Data structures to keep track of executing user programs (address
/// spaces).
///
/// For now, we do not keep any information about address spaces.  The user
/// level CPU state is saved and restored in the thread executing the user
/// program (see `thread.hh`).
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.

#ifndef NACHOS_USERPROG_ADDRESSSPACE__HH
#define NACHOS_USERPROG_ADDRESSSPACE__HH


#include "filesys/file_system.hh"
#include "machine/translation_entry.hh"
#include "executable.hh"
#include "lib/bitmap.hh"

class Lock;
class Thread;

const unsigned USER_STACK_SIZE = 1024;  ///< Increase this as necessary!


class AddressSpace {
public:

    /// Create an address space to run a user program.
    ///
    /// The address space is initialized from an already opened file.
    /// The program contained in the file is loaded into memory and
    /// everything is set up so that user instructions can start to be
    /// executed.
    ///
    /// Parameters:
    /// * `executable_file` is the open file that corresponds to the
    ///   program; it contains the object code to load into memory.
    AddressSpace(const char *filename, Thread *owner);

    /// De-allocate an address space.
    ~AddressSpace();

    /// Initialize user-level CPU registers, before jumping to user code.
    void InitRegisters();

    /// Save/restore address space-specific info on a context switch.

    void SaveState();
    void RestoreState();
    void FreePhysPages();
    Thread *GetOwner() const;
    unsigned GetOwnerId() const;
    unsigned GetVpn(unsigned addr) const;
    unsigned GetOffset(unsigned addr) const;
    void SavePageEntryState(unsigned virtualPage, bool dirty, bool use, bool readOnly);
    TranslationEntry GetPageEntry(unsigned virtualPage);
    void SetPageEntry(TranslationEntry e);
    Executable *GetExe() const;
    void SetAsSwapped(unsigned vpn);
    bool IsSwapped(unsigned vpn);
    unsigned GetNumPages() const;

private:

    Thread *owner;
    unsigned owner_id;

    Executable *exe;
    OpenFile *executable_file;

    /// Assume linear page table translation for now!
    TranslationEntry *pageTable;

    /// Number of pages in the virtual address space.
    unsigned numPages;
    Bitmap* SwappedPages;
    Lock *pageTableLock;
};


#endif
