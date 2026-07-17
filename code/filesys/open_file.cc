/// Routines to manage an open Nachos file.  As in UNIX, a file must be open
/// before we can read or write to it.  Once we are all done, we can close it
/// (in Nachos, by deleting the `OpenFile` data structure).
///
/// Also as in UNIX, for convenience, we keep the file header in memory while
/// the file is open.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "open_file.hh"
#include "file_header.hh"
#include "threads/system.hh"

#include <string.h>


/// Open a Nachos file for reading and writing.  Bring the file header into
/// memory while the file is open.
///
/// * `sector` is the location on disk of the file header for this file.
OpenFile::OpenFile(FileHeader *_hdr, FileTableEntry *entry)
{
    hdr = _hdr;
    seekPosition = 0;
    file_table_entry = entry;

}

/// Close a Nachos file, de-allocating any in-memory data structures.
OpenFile::~OpenFile()
{
    fileSystem->GetFileTableLock()->Acquire();
    ASSERT(file_table_entry != nullptr);
    file_table_entry->numThreadsUsingFile--;
    if (file_table_entry->numThreadsUsingFile == 0 && file_table_entry->readyToRemove) {
        // nadie mas esta usando el archivo y ademas nadie puede abrirlo a partir de ahora
        fileSystem->GetFileTableLock()->Release();
        // y si justo aca viene otro y elimina el archivo antes que yo? simplemente
        // no encontrara el archivo en el directorio y no hace nada
        char *absolute_path = fileSystem->SectorToAbsolutePath(file_table_entry->sector);
        if (!absolute_path) {
            // alguien ya elimino el archivo
            return;
        }
        fileSystem->Remove(absolute_path); // elimino el archivo
        return;
    } else if (file_table_entry->numThreadsUsingFile == 0) {
        fileSystem->DeleteFileTableEntry(file_table_entry);
        fileSystem->GetFileTableLock()->Release();
        return;
    }

    fileSystem->GetFileTableLock()->Release();

}

/// Change the current location within the open file -- the point at which
/// the next `Read` or `Write` will start from.
///
/// * `position` is the location within the file for the next `Read`/`Write`.
void
OpenFile::Seek(unsigned position)
{
    seekPosition = position;
}

/// OpenFile::Read/Write
///
/// Read/write a portion of a file, starting from `seekPosition`.  Return the
/// number of bytes actually written or read, and as a side effect, increment
/// the current position within the file.
///
/// Implemented using the more primitive `ReadAt`/`WriteAt`.
///
/// * `into` is the buffer to contain the data to be read from disk.
/// * `from` is the buffer containing the data to be written to disk.
/// * `numBytes` is the number of bytes to transfer.

int
OpenFile::Read(char *into, unsigned numBytes)
{
    ASSERT(into != nullptr);
    ASSERT(numBytes > 0);

    int result = ReadAt(into, numBytes, seekPosition);
    seekPosition += result;

    return result;
}

int
OpenFile::Write(const char *into, unsigned numBytes)
{
    ASSERT(into != nullptr);
    ASSERT(numBytes > 0);

    int result = WriteAt(into, numBytes, seekPosition);
    seekPosition += result;

    return result;
}

/// OpenFile::ReadAt/WriteAt
///
/// Read/write a portion of a file, starting at `position`.  Return the
/// number of bytes actually written or read, but has no side effects (except
/// that `Write` modifies the file, of course).
///
/// There is no guarantee the request starts or ends on an even disk sector
/// boundary; however the disk only knows how to read/write a whole disk
/// sector at a time.  Thus:
///
/// For ReadAt:
///     We read in all of the full or partial sectors that are part of the
///     request, but we only copy the part we are interested in.
/// For WriteAt:
///     We must first read in any sectors that will be partially written, so
///     that we do not overwrite the unmodified portion.  We then copy in the
///     data that will be modified, and write back all the full or partial
///     sectors that are part of the request.
///
/// * `into` is the buffer to contain the data to be read from disk.
/// * `from` is the buffer containing the data to be written to disk.
/// * `numBytes` is the number of bytes to transfer.
/// * `position` is the offset within the file of the first byte to be
///   read/written.

int
OpenFile::ReadAt(char *into, unsigned numBytes, unsigned position) {

    ASSERT(into != nullptr);
    ASSERT(numBytes > 0);

    file_table_entry->data_lock->Acquire();

    int result = ReadAtNoThreadSafe(into, numBytes, position); 

    file_table_entry->data_lock->Release();

    return result;
}

int
OpenFile::ReadAtNoThreadSafe(char *into, unsigned numBytes, unsigned position)
{
    ASSERT(into != nullptr);
    ASSERT(numBytes > 0);

    unsigned fileLength = hdr->FileLength();
    unsigned firstSector, lastSector, numSectors;
    char *buf;

    if (position >= fileLength) {
        DEBUG('f', "Se pidio leer en una posicion mayor o igual a la longitud del archivo\n");
        return 0;  // Check request.
    }
    if (position + numBytes > fileLength) {
        numBytes = fileLength - position;
    }
    DEBUG('f', "Reading %u bytes at %u, from file of length %u.\n",
          numBytes, position, fileLength);

    firstSector = DivRoundDown(position, SECTOR_SIZE);
    lastSector = DivRoundDown(position + numBytes - 1, SECTOR_SIZE);
    numSectors = 1 + lastSector - firstSector;

    // Read in all the full and partial sectors that we need.
    buf = new char [numSectors * SECTOR_SIZE];
    for (unsigned i = firstSector; i <= lastSector; i++) {
        synchDisk->ReadSector(hdr->ByteToSector(i * SECTOR_SIZE),
                              &buf[(i - firstSector) * SECTOR_SIZE]);
    }

    // Copy the part we want.
    memcpy(into, &buf[position - firstSector * SECTOR_SIZE], numBytes);
    delete [] buf;
    return numBytes;
}

int
OpenFile::WriteAt(const char *from, unsigned numBytes, unsigned position)
{
    ASSERT(from != nullptr);
    ASSERT(numBytes > 0);

    file_table_entry->data_lock->Acquire();

    unsigned fileLength = hdr->FileLength();
    unsigned firstSector, lastSector, numSectors;
    bool firstAligned, lastAligned;
    char *buf;

    if (position > fileLength) {
        file_table_entry->data_lock->Release();
        return 0;  // Check request.
    }

    if (file_table_entry->hdr->NumSectors() * SECTOR_SIZE < position + numBytes) {
        unsigned sectores_totales = DivRoundUp(position + numBytes, SECTOR_SIZE);
        unsigned cantidad_sectores_agregar = sectores_totales - file_table_entry->hdr->NumSectors();
        unsigned sectores_asignados = file_table_entry->hdr->AddSectors(position + numBytes, cantidad_sectores_agregar);
        if (sectores_asignados < cantidad_sectores_agregar) {
            file_table_entry->data_lock->Release();
            DEBUG('f', "No se pudieron asignar todos los sectores necesarios para el archivo\n");
            return 0;
        }
        file_table_entry->hdr->WriteBack(file_table_entry->sector);
    } else if (file_table_entry->hdr->FileLength() < position + numBytes) {
        file_table_entry->hdr->SetFileLength(file_table_entry->sector, position + numBytes);
    }

    DEBUG('f', "Writing %u bytes at %u, from file of length %u.\n",
          numBytes, position, fileLength);

    firstSector = DivRoundDown(position, SECTOR_SIZE);
    lastSector  = DivRoundDown(position + numBytes - 1, SECTOR_SIZE);
    numSectors  = 1 + lastSector - firstSector;

    buf = new char [numSectors * SECTOR_SIZE];

    firstAligned = position == firstSector * SECTOR_SIZE;
    lastAligned  = position + numBytes == (lastSector + 1) * SECTOR_SIZE;

    // Read in first and last sector, if they are to be partially modified.
    if (!firstAligned) {
        ReadAtNoThreadSafe(buf, SECTOR_SIZE, firstSector * SECTOR_SIZE);
    }
    if (!lastAligned && (firstSector != lastSector || firstAligned)) {
        ReadAtNoThreadSafe(&buf[(lastSector - firstSector) * SECTOR_SIZE],
               SECTOR_SIZE, lastSector * SECTOR_SIZE);
    }

    // Copy in the bytes we want to change.
    memcpy(&buf[position - firstSector * SECTOR_SIZE], from, numBytes);

    // Write modified sectors back.
    for (unsigned i = firstSector; i <= lastSector; i++) {
        synchDisk->WriteSector(hdr->ByteToSector(i * SECTOR_SIZE),
                               &buf[(i - firstSector) * SECTOR_SIZE]);
    }

    file_table_entry->data_lock->Release();

    delete [] buf;
    return numBytes;
}

/// Return the number of bytes in the file.
unsigned
OpenFile::Length() const
{
    return hdr->FileLength();
}

FileTableEntry *
OpenFile::GetFileTableEntry() const {
    return file_table_entry;
}