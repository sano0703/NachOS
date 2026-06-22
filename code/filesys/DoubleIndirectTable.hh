#ifndef NACHOS_FILESYS_DOUBLEINDIRECTTABLE__HH
#define NACHOS_FILESYS_DOUBLEINDIRECTTABLE__HH

#include "OneIndirectTable.hh"
#include "machine/disk.hh"
class Bitmap;

struct RawDoubleIndirectTable {
    unsigned one_indirect_tables[SECTOR_SIZE / sizeof (int)];
};

class DoubleIndirectTable {

    public:

    DoubleIndirectTable();
    ~DoubleIndirectTable();

    bool Allocate(Bitmap *freeMap, unsigned _num_one_indirect_table, unsigned numSectors);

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
        OneIndirectTable *one_indirect_tables[SECTOR_SIZE / sizeof (int)];
        unsigned sector;
        unsigned num_one_indirect_table;

};

#endif