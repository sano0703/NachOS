#include "DoubleIndirectTable.hh"
#include "raw_file_header.hh"
#include "lib/bitmap.hh"

DoubleIndirectTable::DoubleIndirectTable(Bitmap *freeMap, unsigned _num_one_indirect_table, unsigned numSectors) {
    sector = freeMap->Find();

    num_one_indirect_table = _num_one_indirect_table;

    unsigned numSectorsLeft = numSectors;

    unsigned numPointersPerSectors = SECTOR_SIZE / sizeof (int);

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        one_indirect_tables[i] = nullptr;
    }

    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        if (numSectorsLeft > numPointersPerSectors) {
            one_indirect_tables[i] = new OneIndirectTable(freeMap, numPointersPerSectors);
            numSectorsLeft -= numPointersPerSectors;
            continue;
        }

        if (numSectorsLeft <= numPointersPerSectors) {
            one_indirect_tables[i] = new OneIndirectTable(freeMap, numSectorsLeft);
            numSectorsLeft = 0;
        }
        
    }

}

DoubleIndirectTable::~DoubleIndirectTable() {
    unsigned numPointersPerSectors = SECTOR_SIZE / sizeof(int);

    for (unsigned i = 0; i < numPointersPerSectors; i++) {
        if (one_indirect_tables[i] != nullptr) {
            delete one_indirect_tables[i];
        }
    }
}

bool 
DoubleIndirectTable::DeallocateAllSectors(Bitmap *freeMap) {

    ASSERT(freeMap->Test(sector));

    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        one_indirect_tables[i]->DeallocateDataSectors(freeMap);
    }

    freeMap->Clear(sector);

    return true;

}

unsigned 
DoubleIndirectTable::ByteToSector(unsigned offset) {
    ASSERT(offset < MAX_FILE_SIZE);
    unsigned numPointersPerSectors = SECTOR_SIZE / sizeof (int);
    unsigned index_one_direct_table = (offset / SECTOR_SIZE) / numPointersPerSectors;
    return one_indirect_tables[index_one_direct_table]->ByteToSector(sector % numPointersPerSectors);
}

void 
DoubleIndirectTable::Print() {
    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        if (one_indirect_tables[i] != nullptr) {
            one_indirect_tables[i]->Print();
        }        
    }
}

void 
DoubleIndirectTable::PrintData(unsigned &k, unsigned numBytes, char *data) {
    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        if (one_indirect_tables[i] != nullptr) {
            one_indirect_tables[i]->PrintData(k, numBytes, data);
        }
    }
}

unsigned 
DoubleIndirectTable::GetSector() const{
    return sector;
}