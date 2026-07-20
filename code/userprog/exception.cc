/// Entry points into the Nachos kernel from user programs.
///
/// There are two kinds of things that can cause control to transfer back to
/// here from user code:
///
/// * System calls: the user code explicitly requests to call a procedure in
///   the Nachos kernel.  Right now, the only function we support is `Halt`.
///
/// * Exceptions: the user code does something that the CPU cannot handle.
///   For instance, accessing memory that does not exist, arithmetic errors,
///   etc.
///
/// Interrupts (which can also cause control to transfer from user code into
/// the Nachos kernel) are handled elsewhere.
///
/// For now, this only handles the `Halt` system call.  Everything else core-
/// dumps.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "transfer.hh"
#include "syscall.h"
#include "filesys/directory_entry.hh"
#include "threads/system.hh"
#include "filesys/file_system.hh"
#include "filesys/directory.hh"
#include "args.hh"
#include "executable.hh"
#include <string.h>
#include "stdlib.h"
#include <cstdio>

#define MAX_COMMAND_SIZE 256


#ifdef SWAP
int
PickVictim() {
    #ifdef PRPOLICY_FIFO
    int max_index = 0;
    for (unsigned i = 1; i < freeMemoryMap->GetnumFrames(); i++) {
        if (framesQueue[max_index] < framesQueue[i]) {
            max_index = i;
        }
    }
    return max_index;

    #elif PRPOLICY_CLOCK

    static unsigned nextVictim = 0; 
    unsigned numFrames = freeMemoryMap->GetnumFrames();

    #ifdef USE_TLB
    for (unsigned int i = 0; i < TLB_SIZE; i++) {
        if (machine->GetMMU()->tlb[i].valid) {
            unsigned vpn = machine->GetMMU()->tlb[i].virtualPage;
            
            TranslationEntry t = currentThread->space->GetPageEntry(vpn);

            t.dirty = t.dirty || machine->GetMMU()->tlb[i].dirty;
            t.use   = t.use   || machine->GetMMU()->tlb[i].use;
            
            currentThread->space->SetPageEntry(t);

            machine->GetMMU()->tlb[i].use = false; // hace falta??
        }
    }
    #endif

    // en la primer iteracion busco aquellos con el use=0, luego marco el use como 0 y se ejecuta la segunda iteracion.
    for (int j = 0; j < 2; j++) {
        
        //use=0, dirty=0
        for (unsigned i = 0; i < numFrames; i++) {
            unsigned frame = (nextVictim + i) % numFrames;
            
            AddressSpace *owner = freeMemoryMap->GetOwner(frame);
            unsigned vpn = freeMemoryMap->GetVpn(frame);
            TranslationEntry t = owner->GetPageEntry(vpn);

            if (!t.use && !t.dirty) {
                nextVictim = (frame + 1) % numFrames; 
                return frame;
            }
        }

        //use=0, dirty=1
        for (unsigned i = 0; i < numFrames; i++) {
            unsigned frame = (nextVictim + i) % numFrames;
            
            AddressSpace *owner = freeMemoryMap->GetOwner(frame);
            unsigned vpn = freeMemoryMap->GetVpn(frame);
            TranslationEntry t = owner->GetPageEntry(vpn);

            if (!t.use && t.dirty) {
                nextVictim = (frame + 1) % numFrames; 
                return frame;
            }
            
            // aqui es donde ocurre la segunda oportunidad, si estaba encendido el bit de use lo apago
            if (t.use) {
                t.use = false;
                owner->SetPageEntry(t);
            }
        }
    }
    ASSERT(false);
    #elif PRPOLICY_OPTIMO
    unsigned maxima_distancia_de_uso = 0;
    unsigned marco_con_maxima_distancia_de_uso = 0xFFFFFFFF;
    for (unsigned i = 0; i < currentThread->space->GetNumPages(); i++) {
        TranslationEntry t = currentThread->space->GetPageEntry(i);
        if (!t.valid) continue;
        unsigned pagina = t.virtualPage;
        unsigned marco = t.physicalPage;
        bool se_vuelve_a_usar = false;
        unsigned distancia_de_uso = 0;
        for (unsigned j = virtualPageIndex + 1; j < paginas_virtuales_usadas_length; j++) {
            if (paginas_virtuales_usadas[j] == pagina) {
                se_vuelve_a_usar = true;
                distancia_de_uso = j;
                break;
            }
        }
        if (!se_vuelve_a_usar) return marco;
        if (maxima_distancia_de_uso < distancia_de_uso) {
            maxima_distancia_de_uso = distancia_de_uso;
            marco_con_maxima_distancia_de_uso = marco;
        }
    }
    ASSERT(marco_con_maxima_distancia_de_uso != 0xFFFFFFFF);
    return marco_con_maxima_distancia_de_uso;
    #else
    return (rand() % (freeMemoryMap->GetnumFrames()));
    #endif
}

#ifdef PRPOLICY_FIFO

void sumOneToAllAssignedFrames() {
    for (unsigned i = 0; i < freeMemoryMap->GetnumFrames(); i++) {
        if (framesQueue[i] != 0) framesQueue[i]++;
    }
}

#endif

#endif

#ifdef SWAP
void
SendPageToSwap(int victim) {
    AddressSpace *victimSpace = freeMemoryMap->GetOwner(victim);
    ASSERT(victimSpace != nullptr);
    unsigned vpnVictim = freeMemoryMap->GetVpn(victim);
    char filename[64];
    unsigned int owner_id_truncated = (long int)victimSpace->GetOwnerId() & 0xFFFF;
    sprintf(filename, SWAP_FILE_PATH, owner_id_truncated);
    char *mainMemory = machine->mainMemory;
    TranslationEntry t = victimSpace->GetPageEntry(vpnVictim);

    #ifdef USE_TLB
    if (victimSpace == currentThread->space) {
        for (unsigned i = 0; i < TLB_SIZE; i++) {
            if (machine->GetMMU()->tlb[i].valid && machine->GetMMU()->tlb[i].virtualPage == vpnVictim) {
                t.dirty = t.dirty || machine->GetMMU()->tlb[i].dirty;
                t.use = t.use || machine->GetMMU()->tlb[i].use;
                machine->GetMMU()->tlb[i].valid = false;
            }
        }
    }
    #endif

    if (t.dirty) {
        t.valid = false;
        t.dirty = false;
	    t.use = false;
        victimSpace->SetPageEntry(t);
        OpenFile* swapFile = fileSystem->Open(filename);
        ASSERT(swapFile != nullptr);
        swapFile->WriteAt(&mainMemory[victim * PAGE_SIZE], PAGE_SIZE, vpnVictim * PAGE_SIZE); stats->numDiskWrites++;
        victimSpace->SetAsSwapped(vpnVictim);
        delete swapFile;
        return;
    }
    
    if (!victimSpace->IsSwapped(vpnVictim)) t.physicalPage = 0xFFFFFFFF;

    t.valid = false;
    t.dirty = false;
    t.use = false;
    victimSpace->SetPageEntry(t);
}

#endif


unsigned nextTLBindexToUse = 0;

#include <stdio.h>

void
launchProcess(void *args) {

    currentThread->space->InitRegisters();  // Set the initial register values.
    currentThread->space->RestoreState();   // Load page table register.

    if ((char**)args) {

        unsigned c = WriteArgs((char**)args);

        int sp = machine->ReadRegister(STACK_REG);

        machine->WriteRegister(4, c);
        machine->WriteRegister(5, sp);

        machine->WriteRegister(STACK_REG, sp - 24);

    }

    machine->Run();  // Jump to the user progam.
    ASSERT(false);   // `machine->Run` never returns; the address space
}


static void
IncrementPC()
{
    unsigned pc;

    pc = machine->ReadRegister(PC_REG);
    machine->WriteRegister(PREV_PC_REG, pc);
    pc = machine->ReadRegister(NEXT_PC_REG);
    machine->WriteRegister(PC_REG, pc);
    pc += 4;
    machine->WriteRegister(NEXT_PC_REG, pc);
}

/// Do some default behavior for an unexpected exception.
///
/// NOTE: this function is meant specifically for unexpected exceptions.  If
/// you implement a new behavior for some exception, do not extend this
/// function: assign a new handler instead.
///
/// * `et` is the kind of exception.  The list of possible exceptions is in
///   `machine/exception_type.hh`.
static void
DefaultHandler(ExceptionType et)
{
    int exceptionArg = machine->ReadRegister(2);

    fprintf(stderr, "Unexpected user mode exception: %s, arg %d.\n",
            ExceptionTypeToString(et), exceptionArg);
    ASSERT(false);
}

/// Handle a system call exception.
///
/// * `et` is the kind of exception.  The list of possible exceptions is in
///   `machine/exception_type.hh`.
///
/// The calling convention is the following:
///
/// * system call identifier in `r2`;
/// * 1st argument in `r4`;
/// * 2nd argument in `r5`;
/// * 3rd argument in `r6`;
/// * 4th argument in `r7`;
/// * the result of the system call, if any, must be put back into `r2`.
///
/// And do not forget to increment the program counter before returning. (Or
/// else you will loop making the same system call forever!)
static void
SyscallHandler(ExceptionType _et)
{
    int scid = machine->ReadRegister(2);

    switch (scid) {

        case SC_HALT:
            DEBUG('e', "Shutdown, initiated by user program.\n");
            interrupt->Halt();
            break;

        case SC_CREATE: {
            int filenameAddr = machine->ReadRegister(4);
            if (filenameAddr == 0) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char filename[MAX_COMMAND_SIZE];
            if (!ReadStringFromUser(filenameAddr, filename, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes) in CREATE syscall.\n", FILE_NAME_MAX_LEN);
                machine->WriteRegister(2, -1);
                break;
            }

            DEBUG('e', "`Create` requested for file `%s`.\n", filename);

            if (!fileSystem->Create(filename, 0)) {
                DEBUG('e', "Error: filesystem returned error while file creation\n");
                machine->WriteRegister(2, -1);
                break;
            }

            machine->WriteRegister(2, 1);

            break;
        }

        case SC_REMOVE: {
            int filenameAddr = machine->ReadRegister(4);
            if (filenameAddr == 0) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char filename[MAX_COMMAND_SIZE];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes) in REMOVE syscall.\n",
                      FILE_NAME_MAX_LEN);
                machine->WriteRegister(2, -1);
                break;
            }

            DEBUG('e', "`Remove` requested for file `%s`.\n", filename);

            if (!fileSystem->Remove(filename)) {
                DEBUG('e', "Error: filesystem returned error while removing a file\n");
                machine->WriteRegister(2, -1);
                break;
            }

            machine->WriteRegister(2, 1);

            break;
        }

        case SC_CLOSE: {
            int fid = machine->ReadRegister(4);
            DEBUG('e', "`Close` requested for id %d.\n", fid);
            if (fid<0)
            {
                DEBUG('e', "Error: invalid file descriptor %d.\n",fid);
                machine->WriteRegister(2, -1);
                break;
            }
            else if (!currentThread->GetFdTable()->HasKey(fid))
            {
                DEBUG('e', "Error: file descriptor %d not in the table.\n",fid);
                machine->WriteRegister(2, -1);
                break;
            }
            else
            {
                #ifdef FILESYS_STUB
                FdTableEntry *fd_table_entry = currentThread->GetFdTable()->Remove(fid);
                delete [] fd_table_entry->file_name;
                delete fd_table_entry->open_file;
                delete fd_table_entry;
                DEBUG('e', "Succed in closing file descriptor %d.\n", fid);
                machine->WriteRegister(2, 0);
                break;
                #else
                FdTableEntry *fd_table_entry = currentThread->GetFdTable()->Remove(fid);
                delete fd_table_entry->open_file;
                delete [] fd_table_entry->file_name;
                delete fd_table_entry;
                DEBUG('e', "Succed in closing file descriptor %d.\n", fid);
                #endif
            }
            machine->WriteRegister(2, 0);
            break;
        }

        case SC_OPEN: {
            int filenameAddr = machine->ReadRegister(4);
            if (filenameAddr == 0) {
                DEBUG('e', "Error: address to filenameAddr is nullptr.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char filename[MAX_COMMAND_SIZE];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes) in OPEN syscall.\n",
                      FILE_NAME_MAX_LEN);
                machine->WriteRegister(2, -1);
                break;
            }
            DEBUG('e', "`Open` requested for file `%s`.\n", filename);
            OpenFile *fileToOpen = fileSystem->Open(filename);
            if (fileToOpen==nullptr) {
                DEBUG('e', "Error: filesystem returned error while opening the file.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            FdTableEntry *fd_table_entry = new FdTableEntry;
            fd_table_entry->open_file = fileToOpen;
            fd_table_entry->file_name = new char[strlen(filename)+1];
            sprintf(fd_table_entry->file_name, "%s", filename);
            int fid = currentThread->GetFdTable()->Add(fd_table_entry);
            if (fid < 0) {
                DEBUG('e', "Error: file descriptor table is full.\n");
                delete fileToOpen; 
                delete [] fd_table_entry->file_name;
                delete fd_table_entry;
                machine->WriteRegister(2, -1);
                break;
            }

            DEBUG('e', "File %s opened with file descriptor %d.\n", filename, fid);
            machine->WriteRegister(2, fid);
            
            break;
        }

        case SC_READ: {
            int userAddress = machine->ReadRegister(4);
            int size = machine->ReadRegister(5);
            OpenFileId openFileId = machine->ReadRegister(6);

            if(!userAddress) {
                DEBUG('e', "Error: address to userAddres is nullptr.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if (!size) {
                machine->WriteRegister(2, 0);
                break;
            }

            if (size<0) {
                DEBUG('e', "Error: invalid size.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if (!currentThread->GetFdTable()->HasKey(openFileId)) {
                DEBUG('e', "Error: file descriptor %d not in the table.\n",openFileId);
                machine->WriteRegister(2, -1);
                break;
            }

            if (openFileId == CONSOLE_OUTPUT) {
                DEBUG('e', "Error: file descriptor %d tried to read from stdout. \n", openFileId);
                machine->WriteRegister(2,-1);
                break;
            }
            
            char *buffer = new char[size];
            int charRead = 0;

            if (openFileId == CONSOLE_INPUT) {
                for(int i=0; i<size; i++) {
                    buffer[i] = synchConsole->Read();
                    charRead++;
                }
            } else {
                FdTableEntry *fd_table_entry = currentThread->GetFdTable()->Get(openFileId);
                charRead = fd_table_entry->open_file->Read(buffer, size);
            }

            if (charRead < 0) {
                DEBUG('e', "Error: Read failed.\n");
                machine->WriteRegister(2,-1);
                delete [] buffer;
                break;
            }

            if (charRead > 0) {
                WriteBufferToUser(buffer, userAddress, charRead);
            }

            delete [] buffer;
            machine->WriteRegister(2, charRead);
            break;
        }

        case SC_WRITE: {
            int userAddress = machine->ReadRegister(4);
            int size = machine->ReadRegister(5);
            OpenFileId openFileId = machine->ReadRegister(6);

            if(!userAddress) {
                DEBUG('e', "Error: address to userAddres is nullptr.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if (!size) {
                machine->WriteRegister(2, 0);
                break;
            }

            if (size<0) {
                DEBUG('e', "Error: invalid size.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if (!currentThread->GetFdTable()->HasKey(openFileId)) {
                DEBUG('e', "Error: file descriptor %d not in the table.\n",openFileId);
                machine->WriteRegister(2, -1);
                break;
            }

            if (openFileId == CONSOLE_INPUT) {
                DEBUG('e', "Error: file descriptor %d tried to write im stdin.\n", openFileId);
                machine->WriteRegister(2,-1);
                break;
            }
            
            char *buffer = new char[size];
            ReadBufferFromUser(userAddress, buffer, size);
            int charWrite = 0;

            if (openFileId == CONSOLE_OUTPUT) {
                for(int i=0; i<size; i++) {
                    synchConsole->Write(buffer[i]);
                    charWrite++;
                }
            } else {
                FdTableEntry *fd_table_entry = currentThread->GetFdTable()->Get(openFileId);
                charWrite = fd_table_entry->open_file->Write(buffer, size);
            }

            if (charWrite < 0) {
                DEBUG('e', "Error: Write failed.\n");
                machine->WriteRegister(2,-1);
                delete [] buffer;
                break;
            }

            delete [] buffer;
            machine->WriteRegister(2, charWrite);
            break;
        }

        case SC_EXIT: {
            int s = machine->ReadRegister(4);
            currentThread->SetExitStatus(s);
            currentThread->Finish();
            break;
        }
        
        case SC_EXEC: {
            int filenameAddr = machine->ReadRegister(4);

            if (!filenameAddr) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char *filename = new char[MAX_COMMAND_SIZE];
            if (!ReadStringFromUser(filenameAddr, filename, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes) in EXEC syscall.\n", FILE_NAME_MAX_LEN);
                delete [] filename;
                machine->WriteRegister(2, -1);
                break;
            }            

            OpenFile *executable = fileSystem->Open(filename); // Nos aseguramos que el archivo existe
            if (!executable) {
                DEBUG('e', "Unable to open file %s in EXEC syscall\n", filename);
                delete [] filename;
                machine->WriteRegister(2, -1);
                break;
            }

            delete executable;

            Thread *child_process = new Thread("", true, currentThread->GetPriority()); // ver si le ponemos la prioridad del padre
            #ifdef FILESYS_NEEDED
            #ifdef FILESYS
            OpenFile *child_cwd = fileSystem->OpenDirectory(currentThread->GetCwd()->GetFileTableEntry()->sector);
            if (!child_cwd) {
                delete [] filename;
                delete child_process;
                DEBUG('e', "No es posible abrir el cwd del proceso padre en la syscall EXEC\n");
                machine->WriteRegister(2, -1);
                break;
            }
            child_process->SetCwd(child_cwd);
            #endif
            #endif

            AddressSpace *space = new AddressSpace(filename, child_process);
            child_process->space = space;

            delete [] filename;
            
            int pid = currentThread->GetChildProcessTable()->Add(child_process);
            child_process->Fork(launchProcess, nullptr);

            machine->WriteRegister(2, pid);

            break;
        }

        case SC_EXEC2: {
            int filenameAddr = machine->ReadRegister(4);
            int argvAddress = machine->ReadRegister(5);

            if (!filenameAddr) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char *filename = new char[MAX_COMMAND_SIZE];
            if (!ReadStringFromUser(filenameAddr, filename, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes) in EXEC2 syscall.\n", FILE_NAME_MAX_LEN);
                delete [] filename;
                machine->WriteRegister(2, -1);
                break;
            }            

            OpenFile *executable = fileSystem->Open(filename); // Nos aseguramos que el archivo existe
            if (!executable) {
                DEBUG('e', "Unable to open file %s in EXEC2 syscall\n", filename);
                delete [] filename;
                machine->WriteRegister(2, -1);
                break;
            }

            delete executable;

            Thread *child_process = new Thread("", true, currentThread->GetPriority()); // ver si le ponemos la prioridad del padre
            #ifdef FILESYS_NEEDED
            #ifdef FILESYS
            OpenFile *child_cwd = fileSystem->OpenDirectory(currentThread->GetCwd()->GetFileTableEntry()->sector);
            if (!child_cwd) {
                delete [] filename;
                delete child_process;
                DEBUG('e', "No es posible abrir el cwd del proceso padre en la syscall EXEC2\n");
                machine->WriteRegister(2, -1);
                break;
            }
            child_process->SetCwd(child_cwd);
            #endif
            #endif

            AddressSpace *space = new AddressSpace(filename, child_process);
            child_process->space = space;

            delete [] filename;

            char **args = nullptr;
            if (argvAddress) args = SaveArgs(argvAddress);
            
            int pid = currentThread->GetChildProcessTable()->Add(child_process);
            child_process->Fork(launchProcess, args);

            machine->WriteRegister(2, pid);

            break;
        }

        case SC_JOIN: {
            int pid = machine->ReadRegister(4);

            Thread *child = currentThread->GetChildProcessTable()->Get(pid);

            if (!child) {
                DEBUG('e', "Invalid spaceId in syscall JOIN\n");
                machine->WriteRegister(2, 0);
                break;
            }

            int exit_status = child->Join();
            currentThread->GetChildProcessTable()->Remove(pid);
            machine->WriteRegister(2, exit_status);

            break;
        }

        #ifdef FILESYS_NEEDED
        #ifdef FILESYS
        case SC_CHDIR: {
            int pathAddress = machine->ReadRegister(4);
            
            char* path = nullptr;

            if (pathAddress) {
                path = new char[MAX_COMMAND_SIZE];
                if (!ReadStringFromUser(pathAddress, path, MAX_COMMAND_SIZE)) {
                    DEBUG('e', "Error: invalid pathAddress.\n");
                    delete [] path;
                    machine->WriteRegister(2, -1);
                    break;
                }
            } else {
                path = new char[2]; path[0] = '/'; path[1] = '\0';
            }

            OpenFile* newDirectory = fileSystem->TranslatePath(path, true);

            if (newDirectory != nullptr) {
                if (currentThread->GetCwd() != nullptr) {
                    delete currentThread->GetCwd();
                }
                currentThread->SetCwd(newDirectory);
                delete [] path;
                machine->WriteRegister(2, 0);
                break;

            } else {
                DEBUG('e', "Error: path does not exist.\n");
                delete [] path;
                machine->WriteRegister(2, -1); 
                break;
            }
        }

        case SC_MKDIR: {
            int pathAddress = machine->ReadRegister(4);
            
            if (!pathAddress) {
                DEBUG('e', "Error: address to path string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            } else {
                char* path = new char[MAX_COMMAND_SIZE];
                if (!ReadStringFromUser(pathAddress, path, MAX_COMMAND_SIZE)) {
                    DEBUG('e', "Error: invalid pathAddress.\n");
                    delete [] path;
                    machine->WriteRegister(2, -1);
                    break;
                }

                int success = fileSystem->MakeDirectory(path);

                if (success) {
                    delete [] path;
                    machine->WriteRegister(2, 0); 
                    break;
                } else {
                    DEBUG('e', "Error: failed at making new directory.\n");
                    delete [] path;
                    machine->WriteRegister(2, -1); 
                    break;
                }
            }

            break;
        }

        case SC_LS: {
            int pathAddress = machine->ReadRegister(4);
            char* path = new char[MAX_COMMAND_SIZE];
            
            if (!ReadStringFromUser(pathAddress, path, MAX_COMMAND_SIZE)) {
                DEBUG('e', "Error: invalid pathAddress.\n");
                delete [] path;
                machine->WriteRegister(2, -1);
                break;
            }

            OpenFile *dirFile = fileSystem->TranslatePath(path, true);

            if (dirFile == nullptr) {
                DEBUG('e', "Error: translation path failed '%s'.\n", path);
                delete [] path;
                machine->WriteRegister(2, -1);
            } else {
                dirFile->GetFileTableEntry()->metadata_lock->Acquire();

                Directory *dir = new Directory();
                dir->FetchFrom(dirFile);
                dir->ListConsole(synchConsole);

                dirFile->GetFileTableEntry()->metadata_lock->Release();

                delete [] path;
                delete dir;
                delete dirFile;
            }
            machine->WriteRegister(2, 0);
            break;
        }

        case SC_CWD: {
            int userAddress = machine->ReadRegister(4);
            int size = machine->ReadRegister(5);

            if(!userAddress) {
                DEBUG('e', "Error: address to userAddres is nullptr.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if (!size) {
                machine->WriteRegister(2, 0);
                break;
            }

            if (size<0) {
                DEBUG('e', "Error: invalid size.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char *absolutePath = fileSystem->DirectorySectorToAbsolutePath(currentThread->GetCwd()->GetFileTableEntry()->sector);

            if (!absolutePath) {
                DEBUG('e', "Error: No se pudo obtener la ruta absoluta del cwd\n");
                machine->WriteRegister(2, -1);
                break;
            }

            if ((int)strlen(absolutePath) >= size) {
                DEBUG('e', "Error: La longitud del absolutePath del cwd es mayor al size del buffer del usuario\n");
                machine->WriteRegister(2, -1);
                delete [] absolutePath;
                break;
            }

            WriteBufferToUser(absolutePath, userAddress, strlen(absolutePath) + 1);

            delete [] absolutePath;

            machine->WriteRegister(2, 0);

            break;

        }
        #endif
        #endif    

        default:
            fprintf(stderr, "Unexpected system call: id %d.\n", scid);
            ASSERT(false);

    }

    IncrementPC();
}

static void
PageFaultHandler(ExceptionType _et) {
    #ifdef DEMAND_LOADING
    FreeMemoryMapLock->Acquire();
    int badAddr = machine->ReadRegister(BAD_VADDR_REG);
    unsigned vpn = currentThread->space->GetVpn((unsigned)badAddr);
    #ifdef USE_TLB
    TranslationEntry entryTemp = machine->GetMMU()->tlb[nextTLBindexToUse];
    if(entryTemp.valid) {
	// aca ya me pudieron haber invalidado toda la tlb y puede pasar cualquier cosa (si no tengo lock)
        currentThread->space->SavePageEntryState(entryTemp.virtualPage, entryTemp.dirty, entryTemp.use, entryTemp.readOnly);
    }
    #endif

    TranslationEntry t = currentThread->space->GetPageEntry(vpn);

    // ya despues de esta linea me pudieron haber mandado la pagina a swap y no me entere, porque solo tengo una copia de la entrada (si no tengo lock)

    char *mainMemory = machine->mainMemory;

    if (t.physicalPage == 0xFFFFFFFF) {

        t.physicalPage = freeMemoryMap->Find();        //chuequear que devolvio != de 0xFFFFFFFF o menor que 0 

        #ifdef SWAP
        if(t.physicalPage == 0xFFFFFFFF) {
            int victim = PickVictim();
            SendPageToSwap(victim);
            t.physicalPage = victim;
        }
	    freeMemoryMap->NewOwner(t.physicalPage, currentThread->space, t.virtualPage);
        #ifdef PRPOLICY_FIFO
        sumOneToAllAssignedFrames();
        framesQueue[t.physicalPage] = 1;
        #endif
        #endif

        memset(&mainMemory[t.physicalPage * PAGE_SIZE], 0, PAGE_SIZE);
        unsigned bytesWrited = 0;
        Executable *exe = currentThread->space->GetExe();
        uint32_t codeSize = exe->GetCodeSize();
        uint32_t initDataSize = exe->GetInitDataSize();
        uint32_t initDataAddr = exe->GetInitDataAddr();
        uint32_t initDataOffset = currentThread->space->GetOffset(initDataAddr);
        uint32_t beginnig_of_page = vpn * PAGE_SIZE;

        if (beginnig_of_page < codeSize) {
            // en esta pagina virtual (vpn) hay al menos un byte del segmento de codigo que tengo que escribir
            uint32_t sizeLeft = codeSize - beginnig_of_page; // a codeSize le resto los bytes de las paginas anteriores
                                                            // con esto ya contemplo los bytes del segmento de codigo que ya están antes. 

            ASSERT(sizeLeft > 0);

            uint32_t bytesToCopy = sizeLeft;
            if(bytesToCopy > PAGE_SIZE) bytesToCopy = PAGE_SIZE;
            exe->ReadCodeBlock(&mainMemory[(t.physicalPage * PAGE_SIZE)], bytesToCopy, beginnig_of_page); stats->numDiskReads++;

            bytesWrited += bytesToCopy;

            // Si bytesWrited < PAGE_SIZE, entonces ya escribi el ultimo bloque del segmento de codigo
            // y entonces tengo que escribir en lo que resta de la pagina el comienzo del segmento de datos.
            if (bytesWrited < PAGE_SIZE && (vpn + 1) * PAGE_SIZE - initDataAddr > 0) {
                ASSERT(currentThread->space->GetVpn(initDataAddr) == vpn);
                bytesToCopy = initDataSize;
                if (bytesToCopy > (PAGE_SIZE - initDataOffset)) bytesToCopy = PAGE_SIZE - initDataOffset;
                exe->ReadDataBlock(&mainMemory[(t.physicalPage * PAGE_SIZE) + initDataOffset], bytesToCopy, 0); stats->numDiskReads++;
                bytesWrited += bytesToCopy;
            }

        }
        if (beginnig_of_page >= initDataAddr && beginnig_of_page < initDataAddr + initDataSize) {
            // en esta pagina virtual (vpn) hay al menos un byte del segmento de datos inicializados que tengo que escribir
            uint32_t sizeLeft = initDataSize - (beginnig_of_page - initDataAddr); // a initDataSize le resto los bytes de las paginas anteriores que corresponden al segmento de datos
                                                                             // con esto ya contemplo los bytes del segmento de datos que ya están antes.
            ASSERT(sizeLeft > 0);
            uint32_t bytesToCopy = sizeLeft;
            if(bytesToCopy > PAGE_SIZE) bytesToCopy = PAGE_SIZE;
            exe->ReadDataBlock(&mainMemory[(t.physicalPage * PAGE_SIZE)], bytesToCopy, (beginnig_of_page - initDataAddr)); // beginnig_of_page me da la cantidad de bytes que acumulan todas las paginas anteriores. Si le resto initDataAddr, los bytes restantes son del segmento de datos
            stats->numDiskReads++;
            bytesWrited += bytesToCopy;
        }
        if (beginnig_of_page >= codeSize + initDataSize) {
            // segmento de stack
            // ya reclame el marco y lo inicialice en 0, solo falta asignarlo a la tabla de paginas y a la tlb.
            // no hay que hacer nada mas
        }

        t.valid = true;
        t.dirty = false;
	    t.use = true;
        currentThread->space->SetPageEntry(t);
        #ifdef USE_TLB
	    machine->GetMMU()->tlb[nextTLBindexToUse] = t; // proteger
    	nextTLBindexToUse = (nextTLBindexToUse + 1) % TLB_SIZE; // proteger
        #endif
        FreeMemoryMapLock->Release();
	    return;
    }
    #ifdef SWAP
    if(t.physicalPage != 0xFFFFFFFF && !t.valid) {
        t.physicalPage = freeMemoryMap->Find();
        if(t.physicalPage == 0xFFFFFFFF) {
            int victim = PickVictim();
            SendPageToSwap(victim);
            t.physicalPage = victim;
        }
        freeMemoryMap->NewOwner(t.physicalPage, currentThread->space, t.virtualPage);
        #ifdef SWAP
        #ifdef PRPOLICY_FIFO
        sumOneToAllAssignedFrames();
        framesQueue[t.physicalPage] = 1;
        #endif
        #endif

        //memset(&mainMemory[t.physicalPage * PAGE_SIZE], 0, PAGE_SIZE);

        char filename[64];
        unsigned int owner_id_truncated = (long int)currentThread->GetThreadId() & 0xFFFF;
        sprintf(filename, SWAP_FILE_PATH, owner_id_truncated);
        OpenFile* swapFile = fileSystem->Open(filename);
        swapFile->ReadAt(&mainMemory[t.physicalPage * PAGE_SIZE], PAGE_SIZE, t.virtualPage * PAGE_SIZE); stats->numDiskReads++;
        t.valid = true;
        t.dirty = false;
	    t.use = true;
        delete swapFile;
        currentThread->space->SetPageEntry(t);
        #ifdef USE_TLB
	    machine->GetMMU()->tlb[nextTLBindexToUse] = t; // proteger
    	nextTLBindexToUse = (nextTLBindexToUse + 1) % TLB_SIZE; // proteger
        #endif
        FreeMemoryMapLock->Release();
	    return;
    }
    #endif

    // Si llegue aca es porque la pagina esta en memoria pero no esta la traduccion en la tlb

    //  FreeMemoryMapLock->Acquire(); // Una vez que tome este lock, nadie puede mandar la entrada que vaya a poner en la tlb a swap
    t.use = true;
    currentThread->space->SetPageEntry(t);
    #ifdef USE_TLB
    machine->GetMMU()->tlb[nextTLBindexToUse] = t; // proteger
    nextTLBindexToUse = (nextTLBindexToUse + 1) % TLB_SIZE; // proteger
    #endif
    FreeMemoryMapLock->Release();
    #else
    DefaultHandler(_et);
    #endif
}


/// By default, only system calls have their own handler.  All other
/// exception types are assigned the default handler.
void
SetExceptionHandlers()
{
    machine->SetHandler(NO_EXCEPTION,            &DefaultHandler);
    machine->SetHandler(SYSCALL_EXCEPTION,       &SyscallHandler);
    machine->SetHandler(PAGE_FAULT_EXCEPTION,    &PageFaultHandler);
    machine->SetHandler(READ_ONLY_EXCEPTION,     &DefaultHandler);
    machine->SetHandler(BUS_ERROR_EXCEPTION,     &DefaultHandler);
    machine->SetHandler(ADDRESS_ERROR_EXCEPTION, &DefaultHandler);
    machine->SetHandler(OVERFLOW_EXCEPTION,      &DefaultHandler);
    machine->SetHandler(ILLEGAL_INSTR_EXCEPTION, &DefaultHandler);
}

