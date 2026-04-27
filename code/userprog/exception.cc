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

#include <stdio.h>

void
launchProcess(void *space) {

    ((AddressSpace*)space)->InitRegisters();  // Set the initial register values.
    ((AddressSpace*)space)->RestoreState();   // Load page table register.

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

            char filename[FILE_NAME_MAX_LEN + 1];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, sizeof filename)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes).\n",
                      FILE_NAME_MAX_LEN);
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

            char filename[FILE_NAME_MAX_LEN + 1];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, sizeof filename)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes).\n",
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
            }
            else if (!currentThread->GetFdTable()->HasKey(fid))
            {
                DEBUG('e', "Error: file descriptor %d not in the table.\n",fid);
            }
            else
            {
                OpenFile *fileToClose = currentThread->GetFdTable()->Remove(fid);
                delete fileToClose;
                DEBUG('e', "Succed in closing file descriptor %d.\n", fid);
            }
            break;
        }

        case SC_OPEN: {
            int filenameAddr = machine->ReadRegister(4);
            if (filenameAddr == 0) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char filename[FILE_NAME_MAX_LEN + 1];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, sizeof filename)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes).\n",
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

            int fid = currentThread->GetFdTable()->Add(fileToOpen);
            if (fid < 0) {
                DEBUG('e', "Error: file descriptor table is full.\n");
                delete fileToOpen; 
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
            int openFileId = machine->ReadRegister(6);

            if (!size) {
                machine->WriteRegister(2, 0);
                break;
            }
            
            OpenFile *openFile = currentThread->GetFdTable()->Get(openFileId);

            if (!openFile) {
                DEBUG('e', "Error: invalid openFileId in syscall read\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char temp_buffer[size]; // es peligroso crear este buffer en el stack? si size es muy grande que pasa?

            int n_bytes = openFile->Read(temp_buffer, size);

            if (!n_bytes) {
                machine->WriteRegister(2, 0);
                break; // ver si hacer esto esta bien
            }

            WriteBufferToUser(temp_buffer, userAddress, n_bytes);

            machine->WriteRegister(2, n_bytes); // falta verificar si hay que pasarlo a little o big endian a n_bytes?

            break;
        }

        case SC_WRITE: {
            int userAddress = machine->ReadRegister(4);
            int size = machine->ReadRegister(5);
            int openFileId = machine->ReadRegister(6);

            if (!size) {
                machine->WriteRegister(2, 0);
                break;
            }

            OpenFile *openFile = currentThread->GetFdTable()->Get(openFileId);

            if (!openFile) {
                DEBUG('e', "Error: invalid openFileId in syscall write\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char temp_buffer[size]; // ver si esta bien hacer esto

            ReadBufferFromUser(userAddress, temp_buffer, size);

            int n_bytes = openFile->Write(temp_buffer, size);

            machine->WriteRegister(2, n_bytes); // falta verificar si hay que pasarlo a little o big endian a n_bytes?

            break;
        }

        case SC_EXIT: {
            int s = machine->ReadRegister(4);
            currentThread->space->FreePhysPages();
            currentThread->Finish();
            break;
        }
        
        case SC_EXEC: {
            int filenameAddr = machine->ReadRegister(4);
            if (filenameAddr == 0) {
                DEBUG('e', "Error: address to filename string is null.\n");
                machine->WriteRegister(2, -1);
                break;
            }

            char *filename = new char[FILE_NAME_MAX_LEN + 1];
            if (!ReadStringFromUser(filenameAddr,
                                    filename, sizeof filename)) {
                DEBUG('e', "Error: filename string too long (maximum is %u bytes).\n",
                      FILE_NAME_MAX_LEN);
                machine->WriteRegister(2, -1);
                break;
            }            

            Thread *child_process = new Thread("", true); // ver si le ponemos la prioridad del padre

            OpenFile *executable = fileSystem->Open(filename);
            if (executable == nullptr) {
                DEBUG('e', "Unable to open file %s in EXEC syscall\n",
                      filename);
                machine->WriteRegister(2, -1);
                break;
            }

            delete [] filename;

            delete executable;

            AddressSpace *space = new AddressSpace(executable);
            child_process->space = space;

            child_process->Fork(launchProcess, space);

            machine->WriteRegister(2, (int)space);

            break;
        }

        default:
            fprintf(stderr, "Unexpected system call: id %d.\n", scid);
            ASSERT(false);

    }

    IncrementPC();
}


/// By default, only system calls have their own handler.  All other
/// exception types are assigned the default handler.
void
SetExceptionHandlers()
{
    machine->SetHandler(NO_EXCEPTION,            &DefaultHandler);
    machine->SetHandler(SYSCALL_EXCEPTION,       &SyscallHandler);
    machine->SetHandler(PAGE_FAULT_EXCEPTION,    &DefaultHandler);
    machine->SetHandler(READ_ONLY_EXCEPTION,     &DefaultHandler);
    machine->SetHandler(BUS_ERROR_EXCEPTION,     &DefaultHandler);
    machine->SetHandler(ADDRESS_ERROR_EXCEPTION, &DefaultHandler);
    machine->SetHandler(OVERFLOW_EXCEPTION,      &DefaultHandler);
    machine->SetHandler(ILLEGAL_INSTR_EXCEPTION, &DefaultHandler);
}
