#include "OneIndirectTable.hh"
#include <cstdio>

OneIndirectTable::OneIndirectTable(Bitmap *freeMap, unsigned _numDataSectors) {
    sector = freeMap->Find();

    numDataSectors = _numDataSectors;

    for (int i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        dataSectors[i] = 0; //TODO:: revisar si 0 o -1
    }

    for (int i = 0; i < numDataSectors; i++) {
        dataSectors[i] = freeMap->Find();
    } 
}

OneIndirectTable::~OneIndirectTable() {
    // TODO:
}

bool
OneIndirectTable::DeallocateDataSectors(Bitmap *freeMap) {
    ASSERT(freeMap->Test(sector));

    for (int i = 0; i < numDataSectors; i++) {
        ASSERT(freeMap->Test(dataSectors[i]));
        freeMap->Clear(dataSectors[i]);
    }

    freeMap->Clear(sector);
}

unsigned 
OneIndirectTable::ByteToSector(unsigned offset) {
    return dataSectors[offset];
}

void 
OneIndirectTable::Print() {
    for (int i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        printf("%u ", dataSectors[i]);
    }
}