/// Routines for managing the disk file header (in UNIX, this would be called
/// the i-node).
///
/// The file header is used to locate where on disk the file's data is
/// stored.  We implement this as a fixed size table of pointers -- each
/// entry in the table points to the disk sector containing that portion of
/// the file data (in other words, there are no indirect or doubly indirect
/// blocks). The table size is chosen so that the file header will be just
/// big enough to fit in one disk sector,
///
/// Unlike in a real system, we do not keep track of file permissions,
/// ownership, last modification date, etc., in the file header.
///
/// A file header can be initialized in two ways:
///
/// * for a new file, by modifying the in-memory data structure to point to
///   the newly allocated data blocks;
/// * for a file already on disk, by reading the file header from disk.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "file_header.hh"
#include "threads/system.hh"

#include <ctype.h>
#include <stdio.h>


/// Initialize a fresh file header for a newly created file.  Allocate data
/// blocks for the file out of the map of free disk blocks.  Return false if
/// there are not enough free blocks to accomodate the new file.
///
/// * `freeMap` is the bit map of free disk sectors.
/// * `fileSize` is the bit map of free disk sectors.
bool
FileHeader::Allocate(Bitmap *freeMap, unsigned fileSize, bool isDirectory)
{
    ASSERT(freeMap != nullptr);

    if (fileSize > MAX_FILE_SIZE) {
        return false;
    }

    raw.numBytes = fileSize;
    raw.numSectors = DivRoundUp(fileSize, SECTOR_SIZE);
    raw.isDirectory = isDirectory;
    unsigned num_one_indirect_table = DivRoundUp(raw.numSectors, (unsigned)(SECTOR_SIZE / sizeof (int)));
    // El +1 es por el sector que ocupa la double indirect table
    if (freeMap->CountClear() < raw.numSectors + 1 + num_one_indirect_table) {
        return false;  // Not enough space.
    }

    double_table = new DoubleIndirectTable();
    double_table->Allocate(freeMap, num_one_indirect_table, raw.numSectors);
    raw.double_table_sector = double_table->GetSector();

    return true;
}

/// De-allocate all the space allocated for data blocks for this file.
///
/// * `freeMap` is the bit map of free disk sectors.
void
FileHeader::Deallocate(Bitmap *freeMap)
{
    ASSERT(freeMap != nullptr);

    double_table->Deallocate(freeMap);
    raw.double_table_sector = 0; //TODO:: revisar si 0 o -1
    delete double_table; // TODO:: ver si esta bien dealocar la tabla aca
    double_table = nullptr;
    // solo debemos flusheamos los cambios del header, las tablas las liberamos en el bitmap
}

/// Fetch contents of file header from disk.
///
/// * `sector` is the disk sector containing the file header.
void
FileHeader::FetchFrom(unsigned sector)
{
    double_table = new DoubleIndirectTable();
    synchDisk->ReadSector(sector, (char *) &raw);
    double_table->FetchFrom(raw.double_table_sector);
}

/// Write the modified contents of the file header back to disk.
///
/// * `sector` is the disk sector to contain the file header.
void
FileHeader::WriteBack(unsigned sector)
{
    synchDisk->WriteSector(sector, (char *) &raw);
    double_table->WriteBack();
}

/// Return which disk sector is storing a particular byte within the file.
/// This is essentially a translation from a virtual address (the offset in
/// the file) to a physical address (the sector where the data at the offset
/// is stored).
///
/// * `offset` is the location within the file of the byte in question.
unsigned
FileHeader::ByteToSector(unsigned offset)
{
    return double_table->ByteToSector(offset);
}

/// Return the number of bytes in the file.
unsigned
FileHeader::FileLength() const
{
    return raw.numBytes;
}

/// Print the contents of the file header, and the contents of all the data
/// blocks pointed to by the file header.
void
FileHeader::Print(const char *title)
{
    char *data = new char [SECTOR_SIZE];

    if (title == nullptr) {
        printf("File header:\n");
    } else {
        printf("%s file header:\n", title);
    }

    printf("    size: %u bytes\n"
           "    block indexes: ",
           raw.numBytes);

    double_table->Print();
    printf("\n");

    unsigned k = 0;
    double_table->PrintData(k, raw.numBytes, data);

    delete [] data;
}

const RawFileHeader *
FileHeader::GetRaw() const
{
    return &raw;
}

unsigned 
FileHeader::AddSectors(unsigned numBytes, unsigned numSectors) {
    fileSystem->GetFreeMapFile()->GetFileTableEntry()->metadata_lock->Acquire();
    Bitmap *freeMap = new Bitmap(NUM_SECTORS);
    freeMap->FetchFrom(fileSystem->GetFreeMapFile());

    if (numSectors == 0 || freeMap->CountClear() < numSectors) {
        fileSystem->GetFreeMapFile()->GetFileTableEntry()->metadata_lock->Release();
        delete freeMap;
        return 0;
    }

    unsigned sectores_asignados = double_table->AddSectors(freeMap, numSectors);
    // Las one_indirect table consumen sectores al crearse,
    // asi que es posible que no hayamos podido agregar todos
    // los sectores solicitados si hay poco espacio en el disco.
    if (sectores_asignados < numSectors) {
        fileSystem->GetFreeMapFile()->GetFileTableEntry()->metadata_lock->Release();
        delete freeMap;
        return 0;
    }
    freeMap->WriteBack(fileSystem->GetFreeMapFile());
    fileSystem->GetFreeMapFile()->GetFileTableEntry()->metadata_lock->Release();
    raw.numBytes = numBytes;
    raw.numSectors += numSectors;
    delete freeMap;
    return sectores_asignados;
}

unsigned 
FileHeader::NumSectors() const {
    return raw.numSectors;
}

void 
FileHeader::SetFileLength(unsigned sector, unsigned length) {
    raw.numBytes = length;
    synchDisk->WriteSector(sector, (char *) &raw);
}

bool 
FileHeader::GetIsDirectory() const {
    return raw.isDirectory;
}
