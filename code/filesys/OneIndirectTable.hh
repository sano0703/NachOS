#ifndef NACHOS_FILESYS_ONEINDIRECTTABLE__HH
#define NACHOS_FILESYS_ONEINDIRECTTABLE__HH

#include "machine/disk.hh"
#include "lib/bitmap.hh"

class OneIndirectTable {

    public:

    OneIndirectTable(Bitmap *freeMap, unsigned numDataSectors);

    ~OneIndirectTable();

    bool DeallocateDataSectors(Bitmap *freeMap);

    unsigned ByteToSector(unsigned offset);

    void Print();

    void PrintData(unsigned &k, unsigned numBytes, char *data);

    //TODO writeback, fetchfrom

    private:
        unsigned dataSectors[SECTOR_SIZE / sizeof (int)];
        unsigned sector;
        unsigned numDataSectors;

};


#endif