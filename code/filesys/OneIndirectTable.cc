#include "OneIndirectTable.hh"
#include "threads/system.hh"
#include <ctype.h>
#include <cstdio>
#include "lib/bitmap.hh"

OneIndirectTable::OneIndirectTable(Bitmap *freeMap, unsigned _numDataSectors) {
    sector = freeMap->Find();

    numDataSectors = _numDataSectors;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        dataSectors[i] = 0; //TODO:: revisar si 0 o -1
    }

    for (unsigned i = 0; i < numDataSectors; i++) {
        dataSectors[i] = freeMap->Find();
    } 
}

OneIndirectTable::~OneIndirectTable() {
    // TODO: deberia hacer algo?
}

bool
OneIndirectTable::DeallocateDataSectors(Bitmap *freeMap) {
    ASSERT(freeMap->Test(sector));

    for (unsigned i = 0; i < numDataSectors; i++) {
        ASSERT(freeMap->Test(dataSectors[i]));
        freeMap->Clear(dataSectors[i]);
    }

    freeMap->Clear(sector);

    return true;
}

unsigned 
OneIndirectTable::ByteToSector(unsigned offset) {
    return dataSectors[offset];
}

void 
OneIndirectTable::Print() {
    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        printf("%u ", dataSectors[i]);
    }
}

void 
OneIndirectTable::PrintData(unsigned &k, unsigned numBytes, char *data) {
    for (unsigned i = 0; i < numDataSectors; i++) {
        if (k >= numBytes) return; 

        printf("    contents of block %u:\n", dataSectors[i]);
        
        synchDisk->ReadSector(dataSectors[i], data);
        
        for (unsigned j = 0; j < SECTOR_SIZE && k < numBytes; j++, k++) {
            if (isprint(data[j])) {
                printf("%c", data[j]);
            } else {
                printf("\\%X", (unsigned char) data[j]);
            }
        }
        printf("\n");
    }
}