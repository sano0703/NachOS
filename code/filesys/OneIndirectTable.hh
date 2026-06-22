#ifndef NACHOS_FILESYS_ONEINDIRECTTABLE__HH
#define NACHOS_FILESYS_ONEINDIRECTTABLE__HH

#include "machine/disk.hh"
class Bitmap;

struct RawOneIndirectTable {
    unsigned dataSectors[SECTOR_SIZE / sizeof (int)];
};

class OneIndirectTable {

    public:

    OneIndirectTable();

    ~OneIndirectTable();

    unsigned Allocate(Bitmap *freeMap, unsigned numDataSectors); // retorna la cantidad de sectores alocados

    void Deallocate(Bitmap *freeMap);

    unsigned ByteToSector(unsigned offset);

    void Print();

    void PrintData(unsigned &k, unsigned numBytes, char *data);

    unsigned GetSector() const;

    void WriteBack() const;

    void FetchFrom(unsigned _sector);

    unsigned AddSectors(Bitmap *freeMap, unsigned numSectors); // Retorna la cantidad de sectores agregados

    bool CheckSectors(Bitmap *shadowMap, bool (*check)(unsigned, Bitmap*));

    private:
        unsigned dataSectors[SECTOR_SIZE / sizeof (int)];
        unsigned sector;
        unsigned numDataSectors;

};


#endif