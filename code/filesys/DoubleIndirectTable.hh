#ifndef NACHOS_FILESYS_DOUBLEINDIRECTTABLE__HH
#define NACHOS_FILESYS_DOUBLEINDIRECTTABLE__HH

#include "OneIndirectTable.hh"
#include "machine/disk.hh"
#include "lib/bitmap.hh"

class DoubleIndirectTable {

    public:

    DoubleIndirectTable(Bitmap *freeMap, unsigned _num_one_indirect_table, unsigned numSectors);

    ~DoubleIndirectTable();

    bool DeallocateAllSectors(Bitmap *freeMap);

    unsigned ByteToSector(unsigned offset);

    void Print();

    void PrintData(unsigned &k, unsigned numBytes, char *data);

    unsigned GetSector() const;

    //TODO writeback, fetchfrom

    private:
        OneIndirectTable *one_indirect_tables[SECTOR_SIZE / sizeof (int)];
        unsigned sector;
        unsigned num_one_indirect_table;

};

#endif