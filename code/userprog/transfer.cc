/// Copyright (c) 2019-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "transfer.hh"
#include "lib/utility.hh"
#include "threads/system.hh"

#define MAX_ATTEMPTS 5


bool SafeWriteMem(unsigned addr, unsigned size, int value){
    bool succed = false;
    for(int i=0; i<MAX_ATTEMPTS; i++){
        if(machine->WriteMem(addr, size, value)) {
            succed = true;
            break;
        }
    }
    return succed;
}

bool SafeReadMem(unsigned addr, unsigned size, int *value){
    bool succed = false;
    for(int i=0; i<MAX_ATTEMPTS; i++){
        if(machine->ReadMem(addr, size, value)) {
            succed = true;
            break;
        }
    }
    return succed;
}

void ReadBufferFromUser(int userAddress, char *outBuffer,
                        unsigned byteCount)
{
    ASSERT(userAddress != 0);
    ASSERT(outBuffer != nullptr);
    ASSERT(byteCount != 0);

    for (unsigned i = 0; i < byteCount; i++) {
        int temp;
        ASSERT(SafeReadMem(userAddress++, 1, &temp));
        *outBuffer++ = (unsigned char) temp;
    }
}

bool ReadStringFromUser(int userAddress, char *outString,
                        unsigned maxByteCount)
{
    ASSERT(userAddress != 0);
    ASSERT(outString != nullptr);
    ASSERT(maxByteCount != 0);

    unsigned count = 0;
    do {
        int temp;
        count++;
        ASSERT(SafeReadMem(userAddress++, 1, &temp));
        *outString = (unsigned char) temp;
    } while (*outString++ != '\0' && count < maxByteCount);

    return *(outString - 1) == '\0';
}

void WriteBufferToUser(const char *buffer, int userAddress,
                       unsigned byteCount)
{
    ASSERT(userAddress != 0);
    ASSERT(buffer != nullptr);
    ASSERT(byteCount != 0);   

    for (unsigned i = 0; i < byteCount; i++) {
        int temp = buffer[i];
        ASSERT(SafeWriteMem(userAddress++, 1, temp));
    }
}

void WriteStringToUser(const char *string, int userAddress)
{
    ASSERT(userAddress != 0);
    ASSERT(string != nullptr);

    int i = 0;
    do {
        int temp = string[i];
        ASSERT(SafeWriteMem(userAddress++, 1, temp));
        i++;
    } while (string[i] != '\0');
    ASSERT(SafeWriteMem(userAddress, 1, string[i]));
}
