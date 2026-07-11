#include "OneIndirectTable.hh"
#include "threads/system.hh"
#include <ctype.h>
#include <cstdio>
#include "lib/bitmap.hh"

OneIndirectTable::OneIndirectTable() {
    sector = 0;
    numDataSectors = 0;
    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        dataSectors[i] = 0; //TODO:: revisar si 0 o -1
    }
}

OneIndirectTable::~OneIndirectTable() {

}

unsigned OneIndirectTable::Allocate(Bitmap *freeMap, unsigned _numDataSectors) {
    sector = freeMap->Find();

    ASSERT(sector != (unsigned)-1);

    numDataSectors = 0;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        dataSectors[i] = 0; //TODO:: revisar si 0 o -1
    }

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        if (_numDataSectors == 0) break;
        int new_sector = freeMap->Find();
        if (new_sector == -1) break;
        dataSectors[i] = new_sector;
        _numDataSectors--;
        numDataSectors++;
    }
    
    return numDataSectors;
}

void
OneIndirectTable::Deallocate(Bitmap *freeMap) {
    ASSERT(freeMap->Test(sector));

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        if (dataSectors[i] > 0) {
            ASSERT(freeMap->Test(dataSectors[i]));
            freeMap->Clear(dataSectors[i]);
        }
    }

    freeMap->Clear(sector);
}

unsigned 
OneIndirectTable::ByteToSector(unsigned offset) {
    return dataSectors[offset];
}

void 
OneIndirectTable::Print() {
    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        if (dataSectors[i] != 0) printf("%u ", dataSectors[i]);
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

unsigned
OneIndirectTable::GetSector() const {
    return sector;
}

void 
OneIndirectTable::WriteBack() const {

    RawOneIndirectTable *raw = new RawOneIndirectTable;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        raw->dataSectors[i] = 0; // TODO:: ver si esto esta bien
        if (dataSectors[i] > 0) {
            raw->dataSectors[i] = dataSectors[i];
        }
    }

    synchDisk->WriteSector(sector, (char *)raw);
    delete raw;

}

void 
OneIndirectTable::FetchFrom(unsigned _sector) {

    sector = _sector;
    numDataSectors = 0;

    RawOneIndirectTable *raw = new RawOneIndirectTable;

    synchDisk->ReadSector(sector, (char *)raw);

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        dataSectors[i] = raw->dataSectors[i]; 
        if (dataSectors[i] > 0) numDataSectors++;
    }
    
    delete raw;

}

unsigned 
OneIndirectTable::AddSectors(Bitmap *freeMap, unsigned numSectors) {

    unsigned numSectorsLeft = numSectors;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {

        if (numSectorsLeft == 0) break;

        if (dataSectors[i] == 0) {
            int new_sector = freeMap->Find();
            if (new_sector == -1) break;
            dataSectors[i] = new_sector;
            numDataSectors++;
            numSectorsLeft--;
        }
        
    }

    return numSectors - numSectorsLeft;
}


bool OneIndirectTable::CheckSectors(Bitmap *shadowMap, bool (*check)(unsigned, Bitmap*)) {
    bool error = false;
    error |= check(sector, shadowMap);

    for (unsigned i = 0; i < numDataSectors; i++) {
        if (dataSectors[i] > 0) {
            error |= check(dataSectors[i], shadowMap);
        }
    }
    return error;
}