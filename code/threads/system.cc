/// Nachos initialization and cleanup routines.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "system.hh"

#ifdef USER_PROGRAM
#include "userprog/debugger.hh"
#include "userprog/exception.hh"
#include "userprog/synch_console.hh"

#endif
#include <cstdio>
#include "threads/lock.hh"
#include <stdlib.h>
#include <string.h>

#ifdef FILESYS_NEEDED
#include "filesys/file_system.hh"
#endif


/// This defines *all* of the global data structures used by Nachos.
///
/// These are all initialized and de-allocated by this file.

Thread *currentThread;        ///< The thread we are running now.
Thread *threadToBeDestroyed;  ///< The thread that just finished.
Scheduler *scheduler;         ///< The ready list.
Interrupt *interrupt;         ///< Interrupt status.
Statistics *stats;            ///< Performance metrics.
Timer *timer;                 ///< The hardware timer device, for invoking
                              ///< context switches.
unsigned numAliveThreads = 0;
unsigned nextThreadId = 0;
Lock *aliveThreadsLock;
Lock *nextThreadIdLock;

#ifdef FILESYS_NEEDED
FileSystem *fileSystem;
#endif

#ifdef FILESYS
SynchDisk *synchDisk;
#endif

#ifdef USER_PROGRAM  // Requires either *FILESYS* or *FILESYS_STUB*.
Machine *machine;  ///< User program memory and registers.
SynchConsole *synchConsole;
Lock *FreeMemoryMapLock;

#ifdef SWAP
CoreMap *freeMemoryMap;
#ifdef PRPOLICY_FIFO
int *framesQueue;
#elif PRPOLICY_OPTIMO
unsigned virtualPageIndex = 0;
unsigned *paginas_virtuales_usadas;
unsigned paginas_virtuales_usadas_length = 0;
#endif
#else
Bitmap *freeMemoryMap;
#endif

#endif

// External definition, to allow us to take a pointer to this function.
extern void Cleanup();

/// Interrupt handler for the timer device.
///
/// The timer device is set up to interrupt the CPU periodically (once every
/// `TimerTicks`).  This routine is called each time there is a timer
/// interrupt, with interrupts disabled.
///
/// Note that instead of calling `Yield` directly (which would suspend the
/// interrupt handler, not the interrupted thread which is what we wanted to
/// context switch), we set a flag so that once the interrupt handler is
/// done, it will appear as if the interrupted thread called Yield at the
/// point it is was interrupted.
///
/// * `dummy` is because every interrupt handler takes one argument, whether
///   it needs it or not.
static void
TimerInterruptHandler(void *dummy)
{
    if (interrupt->GetStatus() != IDLE_MODE) {
        interrupt->YieldOnReturn();
    }
}

static bool
ParseDebugOpts(char *s, DebugOpts *out)
{
    ASSERT(s != nullptr);
    ASSERT(out != nullptr);

    char *save_p;
    for (;; s = nullptr) {
        char *token = strtok_r(s, ",", &save_p);
        if (token == nullptr) {
            break;
        }

        if (strcmp(token, "location") == 0
              || strcmp(token, "l") == 0) {
            out->location = true;
        } else if (strcmp(token, "function") == 0
                     || strcmp(token, "f") == 0) {
            out->function = true;
        } else if (strcmp(token, "sleep") == 0
                     || strcmp(token, "s") == 0) {
            out->sleep = true;
        } else if (strcmp(token, "interactive") == 0
                     || strcmp(token, "i") == 0) {
            out->interactive = true;
        } else {
            return false;  // Invalid option.
        }
    }

    return true;
}

/// Initialize Nachos global data structures.
///
/// Interpret command line arguments in order to determine flags for the
/// initialization.
///
/// * `argc` is the number of command line arguments (including the name
///   of the command).  Example:
///       nachos -d +  ->  argc = 3
///
/// * `argv` is an array of strings, one for each command line argument.
///   Example:
///       nachos -d +  ->  argv = {"nachos", "-d", "+"}
void
Initialize(int argc, char **argv)
{
    ASSERT(argc == 0 || argv != nullptr);

    int argCount;
    const char *debugFlags = "";
    DebugOpts debugOpts;
    bool randomYield = false;

#ifdef USER_PROGRAM
    bool debugUserProg = false;  // Single step user program.
    int numPhysicalPages = DEFAULT_NUM_PHYS_PAGES;
#endif
#ifdef FILESYS_NEEDED
    bool format = false;  // Format disk.
#endif

    for (argc--, argv++; argc > 0; argc -= argCount, argv += argCount) {
        argCount = 1;
        if (!strcmp(*argv, "-d")) {
            if (argc == 1) {
                debugFlags = "+";  // Turn on all debug flags.
            } else {
                debugFlags = *(argv + 1);
                argCount = 2;
            }
        } else if (!strcmp(*argv, "-do")) {
            ASSERT(argc > 1);
            char *s = *(argv + 1);
            ASSERT(ParseDebugOpts(s, &debugOpts));
            argCount = 2;
        } else if (!strcmp(*argv, "-rs")) {
            ASSERT(argc > 1);
            SystemDep::RandomInit(atoi(*(argv + 1)));
              // Initialize pseudo-random number generator.
            randomYield = true;
            argCount = 2;
        }
#ifdef USER_PROGRAM
        if (!strcmp(*argv, "-s")) {
            debugUserProg = true;
        }
        if (!strcmp(*argv, "-m")) {
            ASSERT(argc > 1);
            numPhysicalPages = atoi(*(argv + 1));
            argCount = 2;
        }
#endif
#ifdef FILESYS_NEEDED
        if (!strcmp(*argv, "-f")) {
            format = true;
        }
#endif
    }

    debug.SetFlags(debugFlags);  // Initialize `DEBUG` messages.
    debug.SetOpts(debugOpts);    // Set debugging behavior.
    stats = new Statistics;      // Collect statistics.
    interrupt = new Interrupt;   // Start up interrupt handling.
    scheduler = new Scheduler;   // Initialize the ready queue.
    if (randomYield) {           // Start the timer (if needed).
        timer = new Timer(TimerInterruptHandler, 0, randomYield);
    }

    srand(41324);

    threadToBeDestroyed = nullptr;

    aliveThreadsLock = new Lock("numALiveThreads Lock");
    nextThreadIdLock = new Lock("nextThreadIdLock Lock");

    // We did not explicitly allocate the current thread we are running in.
    // But if it ever tries to give up the CPU, we better have a `Thread`
    // object to save its state.
    currentThread = new Thread("main", false);
    currentThread->SetStatus(RUNNING);
    numAliveThreads++;

    interrupt->Enable();
    SystemDep::CallOnUserAbort(Cleanup);  // If user hits ctl-C...

#ifdef USER_PROGRAM
    Debugger *d = debugUserProg ? new Debugger : nullptr;
    
    machine = new Machine(d, numPhysicalPages);  // This must come first.
    synchConsole = new SynchConsole();
    FreeMemoryMapLock = new Lock("FreeMemoryMap Lock");
    
    #ifdef SWAP
    freeMemoryMap = new CoreMap(numPhysicalPages);
    #ifdef PRPOLICY_FIFO
    framesQueue = new int[freeMemoryMap->GetnumFrames()];
    for (int i = 0; i < freeMemoryMap->GetnumFrames(); i++) {
        framesQueue[i] = 0;
    }
    #elif PRPOLICY_OPTIMO
    FILE* archivo = fopen("sort_traza.txt", "r"); // cambiar si se hace la traza de otro programa

    paginas_virtuales_usadas = new unsigned[130035731]; // poner el tamajo del txt generado (en bytes)

    while (fscanf(archivo, "%u", &paginas_virtuales_usadas[paginas_virtuales_usadas_length]) == 1) paginas_virtuales_usadas_length++;

    fclose(archivo);
    #endif
    #else
    freeMemoryMap = new Bitmap(numPhysicalPages);
    #endif
        
    SetExceptionHandlers();
#endif

#ifdef FILESYS
    synchDisk = new SynchDisk("DISK");
#endif

#ifdef FILESYS_NEEDED
    fileSystem = new FileSystem(format);
    fileSystem->CreateSwapDirectory();
#endif

#ifdef FILESYS_NEEDED
#ifdef FILESYS
    currentThread->SetCwd(fileSystem->OpenDirectory(1));
#endif
#endif


}

/// Nachos is halting.  De-allocate global data structures.
void
Cleanup()
{
    DEBUG('i', "Cleaning up...\n");

#ifdef USER_PROGRAM
    delete machine;
    delete synchConsole;
#endif

#ifdef FILESYS_NEEDED
    delete fileSystem;
#endif

#ifdef FILESYS
    delete synchDisk;
#endif

    delete timer;
    delete scheduler;
    delete interrupt;

    delete stats;

    //The thread destructor checks that currentThread != this
    delete aliveThreadsLock;
    aliveThreadsLock = nullptr;

    #ifdef USER_PROGRAM
    #ifdef SWAP
    delete FreeMemoryMapLock;
    delete freeMemoryMap;
    #ifdef PRPOLICY_FIFO
    delete [] framesQueue;
    #endif
    #else
    delete freeMemoryMap;
    #endif
#endif

    exit(0);
}
