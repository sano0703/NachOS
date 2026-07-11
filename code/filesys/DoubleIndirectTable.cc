#include "DoubleIndirectTable.hh"
#include "raw_file_header.hh"
#include "lib/bitmap.hh"
#include "threads/system.hh"

DoubleIndirectTable::DoubleIndirectTable() {
    sector = 0;
    num_one_indirect_table = 0;
    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        one_indirect_tables[i] = nullptr;
    }
}

DoubleIndirectTable::~DoubleIndirectTable() {
    
}

bool DoubleIndirectTable::Allocate(Bitmap *freeMap, unsigned _num_one_indirect_table, unsigned numSectors) {
    sector = freeMap->Find();

    ASSERT(sector != (unsigned)-1);

    num_one_indirect_table = _num_one_indirect_table;

    unsigned numSectorsLeft = numSectors;

    unsigned numPointersPerSectors = SECTOR_SIZE / sizeof (int);

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        one_indirect_tables[i] = nullptr;
    }

    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        if (numSectorsLeft > numPointersPerSectors) {
            one_indirect_tables[i] = new OneIndirectTable();
            one_indirect_tables[i]->Allocate(freeMap, numPointersPerSectors);
            numSectorsLeft -= numPointersPerSectors;
            continue;
        }

        if (numSectorsLeft > 0 && numSectorsLeft <= numPointersPerSectors) {
            one_indirect_tables[i] = new OneIndirectTable();
            one_indirect_tables[i]->Allocate(freeMap, numSectorsLeft);
            break;
        }

        break;
        
    }

    return true;

}

void
DoubleIndirectTable::Deallocate(Bitmap *freeMap) {

    ASSERT(freeMap->Test(sector));

    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        one_indirect_tables[i]->Deallocate(freeMap);
        delete one_indirect_tables[i];
    }

    freeMap->Clear(sector);

}

unsigned 
DoubleIndirectTable::ByteToSector(unsigned offset) {
    ASSERT(offset < MAX_FILE_SIZE);
    unsigned numPointersPerSectors = SECTOR_SIZE / sizeof (int);
    unsigned index_one_direct_table = (offset / SECTOR_SIZE) / numPointersPerSectors;
    return one_indirect_tables[index_one_direct_table]->ByteToSector((offset / SECTOR_SIZE) % numPointersPerSectors);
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
DoubleIndirectTable::GetSector() const {
    return sector;
}

void 
DoubleIndirectTable::WriteBack() const {

    RawDoubleIndirectTable *raw = new RawDoubleIndirectTable;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {
        raw->one_indirect_tables[i] = 0; // TODO:: ver si esto esta bien
        if (one_indirect_tables[i] != nullptr) {
            raw->one_indirect_tables[i] = one_indirect_tables[i]->GetSector();
            one_indirect_tables[i]->WriteBack(); // TODO:: idealmente no hacer flush de todas las tablas, solo de las necesarias
        }
    }

    synchDisk->WriteSector(sector, (char *)raw);
    delete raw;
}

void 
DoubleIndirectTable::FetchFrom(unsigned _sector) {
    sector = _sector;
    num_one_indirect_table = 0;
    RawDoubleIndirectTable *raw = new RawDoubleIndirectTable;
    synchDisk->ReadSector(sector, (char *)raw);

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {

        one_indirect_tables[i] = nullptr;

        if (raw->one_indirect_tables[i] > 0) {
            one_indirect_tables[i] = new OneIndirectTable;
            one_indirect_tables[i]->FetchFrom(raw->one_indirect_tables[i]);
            num_one_indirect_table++;
        }
    }

    delete raw;

}

unsigned
DoubleIndirectTable::AddSectors(Bitmap *freeMap, unsigned numSectors) {

    unsigned numSectorsLeft = numSectors;

    for (unsigned i = 0; i < SECTOR_SIZE / sizeof (int); i++) {

        if (numSectorsLeft == 0) break;

        if (one_indirect_tables[i] == nullptr) {
            if (!freeMap->CountClear()) break;
            one_indirect_tables[i] = new OneIndirectTable;
            num_one_indirect_table++;
            unsigned sectores_asignados = one_indirect_tables[i]->Allocate(freeMap, numSectorsLeft);
            if (!sectores_asignados) break;
            numSectorsLeft -= sectores_asignados;
            continue;
        }

        unsigned sectores_asignados = one_indirect_tables[i]->AddSectors(freeMap, numSectorsLeft);

        if (!sectores_asignados) break;

        numSectorsLeft -= sectores_asignados;
        
    }

    return numSectors - numSectorsLeft;
}

bool DoubleIndirectTable::CheckSectors(Bitmap *shadowMap, bool (*check)(unsigned, Bitmap*)) {
    bool error = false;
    error |= check(sector, shadowMap);
    for (unsigned i = 0; i < num_one_indirect_table; i++) {
        if (one_indirect_tables[i] != nullptr) {
            error |= one_indirect_tables[i]->CheckSectors(shadowMap, check);
        }
    }
    return error;
}