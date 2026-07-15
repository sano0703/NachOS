    /// All global variables used in Nachos are defined here.
    ///
    /// Copyright (c) 1992-1993 The Regents of the University of California.
    ///               2016-2021 Docentes de la Universidad Nacional de Rosario.
    /// All rights reserved.  See `copyright.h` for copyright notice and
    /// limitation of liability and disclaimer of warranty provisions.

    #ifndef NACHOS_THREADS_SYSTEM__HH
    #define NACHOS_THREADS_SYSTEM__HH


    #include "thread.hh"
    #include "scheduler.hh"
    #include "lib/utility.hh"
    #include "machine/interrupt.hh"
    #include "machine/statistics.hh"
    #include "machine/timer.hh"
    #include "threads/lock.hh"



    /// Initialization and cleanup routines.

    // Initialization, called before anything else.
    extern void Initialize(int argc, char **argv);

    // Cleanup, called when Nachos is done.
    extern void Cleanup();


    extern Thread *currentThread;        ///< The thread holding the CPU.
    extern Thread *threadToBeDestroyed;  ///< The thread that just finished.
    extern Scheduler *scheduler;         ///< The ready list.
    extern Interrupt *interrupt;         ///< Interrupt status.
    extern Statistics *stats;            ///< Performance metrics.
    extern Timer *timer;                 ///< The hardware alarm clock.
    extern unsigned numAliveThreads;
    extern unsigned nextThreadId;
    extern Lock *aliveThreadsLock;
    extern Lock *nextThreadIdLock;

    #ifdef USER_PROGRAM
    #include "machine/machine.hh"
    extern Machine *machine;  // User program memory and registers.
    extern SynchConsole *synchConsole;
    extern Lock *FreeMemoryMapLock;

    #ifdef SWAP
    #include "userprog/coremap.hh"
    extern CoreMap *freeMemoryMap;
    #ifdef PRPOLICY_FIFO
    extern int *framesQueue;
    #elif PRPOLICY_OPTIMO
    extern unsigned virtualPageIndex;
    extern unsigned *paginas_virtuales_usadas;
    extern unsigned paginas_virtuales_usadas_length;
    #endif
    #else
    #include "lib/bitmap.hh"
    extern Bitmap *freeMemoryMap;
    #endif

    #endif

    #ifdef FILESYS_NEEDED  // *FILESYS* or *FILESYS_STUB*.
    #include "filesys/file_system.hh"
    extern FileSystem *fileSystem;
    #endif

    #ifdef FILESYS
    #include "filesys/synch_disk.hh"
    extern SynchDisk *synchDisk;
    #endif

    #endif
