#ifndef NACHOS_FILESYS_ONEINDIRECTTABLE__HH
#define NACHOS_FILESYS_ONEINDIRECTTABLE__HH

#include "machine/disk.hh"
class Bitmap;

struct RawOneIndirectTable {
    unsigned dataSectors[SECTOR_SIZE / sizeof (int)];
};

class OneIndirectTable {

    public:

    bool Allocate(Bitmap *freeMap, unsigned numDataSectors);

    void Deallocate(Bitmap *freeMap);

    unsigned ByteToSector(unsigned offset);

    void Print();

    void PrintData(unsigned &k, unsigned numBytes, char *data);

    unsigned GetSector() const;

    void WriteBack() const;

    void FetchFrom(unsigned _sector);

    private:
        unsigned dataSectors[SECTOR_SIZE / sizeof (int)];
        unsigned sector;
        unsigned numDataSectors;

};


#endif