/// Routines to manage the overall operation of the file system.  Implements
/// routines to map from textual file names to files.
///
/// Each file in the file system has:
/// * a file header, stored in a sector on disk (the size of the file header
///   data structure is arranged to be precisely the size of 1 disk sector);
/// * a number of data blocks;
/// * an entry in the file system directory.
///
/// The file system consists of several data structures:
/// * A bitmap of free disk sectors (cf. `bitmap.h`).
/// * A directory of file names and file headers.
///
/// Both the bitmap and the directory are represented as normal files.  Their
/// file headers are located in specific sectors (sector 0 and sector 1), so
/// that the file system can find them on bootup.
///
/// The file system assumes that the bitmap and directory files are kept
/// “open” continuously while Nachos is running.
///
/// For those operations (such as `Create`, `Remove`) that modify the
/// directory and/or bitmap, if the operation succeeds, the changes are
/// written immediately back to disk (the two files are kept open during all
/// this time).  If the operation fails, and we have modified part of the
/// directory and/or bitmap, we simply discard the changed version, without
/// writing it back to disk.
///
/// Our implementation at this point has the following restrictions:
///
/// * there is no synchronization for concurrent accesses;
/// * files have a fixed size, set when the file is created;
/// * files cannot be bigger than about 3KB in size;
/// * there is no hierarchical directory structure, and only a limited number
///   of files can be added to the system;
/// * there is no attempt to make the system robust to failures (if Nachos
///   exits in the middle of an operation that modifies the file system, it
///   may corrupt the disk).
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "file_system.hh"
#include "directory.hh"
#include "file_header.hh"
#include "lib/bitmap.hh"
#include "threads/lock.hh"
#include "threads/system.hh"
#include <cstdio>

#include <stdio.h>
#include <string.h>


/// Sectors containing the file headers for the bitmap of free sectors, and
/// the directory of files.  These file headers are placed in well-known
/// sectors, so that they can be located on boot-up.
static const unsigned FREE_MAP_SECTOR = 0;
static const unsigned DIRECTORY_SECTOR = 1;

/// Initialize the file system.  If `format == true`, the disk has nothing on
/// it, and we need to initialize the disk to contain an empty directory, and
/// a bitmap of free sectors (with almost but not all of the sectors marked
/// as free).
///
/// If `format == false`, we just have to open the files representing the
/// bitmap and the directory.
///
/// * `format` -- should we initialize the disk?
FileSystem::FileSystem(bool format)
{
    DEBUG('f', "Initializing the file system.\n");

    for (int i = 0; i < MAX_FILE_TABLE_SIZE; i++) file_table[i] = nullptr;

    file_table_lock = new Lock("file_table_lock");

    if (format) {
        Bitmap     *freeMap = new Bitmap(NUM_SECTORS);
        Directory  *dir     = new Directory();
        FileHeader *mapH    = new FileHeader;
        FileHeader *dirH    = new FileHeader;

        DEBUG('f', "Formatting the file system.\n");

        // First, allocate space for FileHeaders for the directory and bitmap
        // (make sure no one else grabs these!)
        freeMap->Mark(FREE_MAP_SECTOR);
        freeMap->Mark(DIRECTORY_SECTOR);

        // Second, allocate space for the data blocks containing the contents
        // of the directory and bitmap files.  There better be enough space!

        ASSERT(mapH->Allocate(freeMap, FREE_MAP_FILE_SIZE, false));
        ASSERT(dirH->Allocate(freeMap, DIRECTORY_FILE_SIZE, true));

        // Flush the bitmap and directory `FileHeader`s back to disk.
        // We need to do this before we can `Open` the file, since open reads
        // the file header off of disk (and currently the disk has garbage on
        // it!).

        // Creamos hard links . y .. para el directorio root
        dir->Add(".", DIRECTORY_SECTOR);
        dir->Add("..", DIRECTORY_SECTOR);

        DEBUG('f', "Writing headers back to disk.\n");
        mapH->WriteBack(FREE_MAP_SECTOR);
        dirH->WriteBack(DIRECTORY_SECTOR);

        // OK to open the bitmap and directory files now.
        // The file system operations assume these two files are left open
        // while Nachos is running.

        FileTableEntry *file_table_entry_freeMap = CreateFileTableEntry(FREE_MAP_SECTOR, mapH);
        FileTableEntry *file_table_entry_directory = CreateFileTableEntry(DIRECTORY_SECTOR, dirH);

        freeMapFile   = new OpenFile(mapH, file_table_entry_freeMap);
        OpenFile *directoryFile = new OpenFile(dirH, file_table_entry_directory);

        InsertFileTableEntry(file_table_entry_freeMap);
        InsertFileTableEntry(file_table_entry_directory);

        // Once we have the files “open”, we can write the initial version of
        // each file back to disk.  The directory at this point is completely
        // empty; but the bitmap has been changed to reflect the fact that
        // sectors on the disk have been allocated for the file headers and
        // to hold the file data for the directory and bitmap.

        DEBUG('f', "Writing bitmap and directory back to disk.\n");
        freeMap->WriteBack(freeMapFile);     // flush changes to disk
        dir->WriteBack(directoryFile);

        if (debug.IsEnabled('f')) {
            freeMap->Print();
            dir->Print((char*)"/");

            delete freeMap;
            delete dir;
            delete mapH;
            delete dirH;
        }
    } else {
        // If we are not formatting the disk, just open the files
        // representing the bitmap and directory; these are left open while
        // Nachos is running.
        FileHeader *mapH = new FileHeader;
        FileHeader *dirH = new FileHeader;
        mapH->FetchFrom(FREE_MAP_SECTOR);
        dirH->FetchFrom(DIRECTORY_SECTOR);
        FileTableEntry *file_table_entry_freeMap = CreateFileTableEntry(FREE_MAP_SECTOR, mapH);
        FileTableEntry *file_table_entry_directory = CreateFileTableEntry(DIRECTORY_SECTOR, dirH);
        freeMapFile   = new OpenFile(mapH, file_table_entry_freeMap);
        InsertFileTableEntry(file_table_entry_freeMap);
        InsertFileTableEntry(file_table_entry_directory);
        // NO liberar mapH ni dirH
        // todo fileH creado para un OpenFile nunca
        // hay que liberarlo luego, ya que todos los threads
        // que luego habran ese archivo compartiran ese mismo fileH
    }
}

FileSystem::~FileSystem()
{
    delete freeMapFile;
    for (int i = 0; i < MAX_FILE_TABLE_SIZE; i++) {
        if (file_table[i] != nullptr) {
            delete file_table[i]->data_lock;
            delete file_table[i]->metadata_lock;
            delete file_table[i]->hdr;
            delete file_table[i];
            file_table[i] = nullptr;
        }
    }
    delete file_table_lock;
}

bool
FileSystem::CreateSwapDirectory() {
        // Si ya existe /swap, la borramos y creamos un nuevo /swap
        // si no existe, lo creamos
        Directory *dir = new Directory();
        OpenFile *directoryFile = nullptr;
        directoryFile = TranslatePath((char*)"/", true);

        if (!directoryFile) {
            DEBUG('f', "No se pudo abrir el directorio /\n");
            delete dir;
            return false;
        }

        dir->FetchFrom(directoryFile);
        delete directoryFile;

        if (dir->Find("swap") != -1) {
            if (!Remove("/swap")) {
                DEBUG('f', "No se pudo eliminar el directorio /swap\n");
                delete dir;
                return false;
            }
        }

        delete dir;

        if (!MakeDirectory("/swap")) {
            DEBUG('f', "No se pudo crear el directorio /swap\n");
            return false;
        }
        return true;
}

void GetParentAndChildPath(const char *path, char *parentPath, char *childPath) {
    const char *ultimaBarra = strrchr(path, '/');
    if (ultimaBarra != nullptr) {
        if (ultimaBarra == path) {
            // Caso: "/hola" 
            strcpy(parentPath, "/");
            strncpy(childPath, ultimaBarra + 1, FILE_NAME_MAX_LEN);
        } else {
            // Caso: "/home/hola"
            
            int indexDeLaUltimaBarra = -1;
            int i = 0;
            while (path[i] != '\0') {
                if (path[i] == '/') {
                    indexDeLaUltimaBarra = i;
                }
                i++;
            }
            strncpy(parentPath, path, indexDeLaUltimaBarra);
            parentPath[indexDeLaUltimaBarra] = '\0'; 
            strncpy(childPath, ultimaBarra + 1, FILE_NAME_MAX_LEN);
        }
    } else {
        // Caso: "hola" 
        strcpy(parentPath, ""); 
        strncpy(childPath, path, FILE_NAME_MAX_LEN);
    }
    childPath[FILE_NAME_MAX_LEN] = '\0';
}

/// Create a file in the Nachos file system (similar to UNIX `create`).
/// Since we cannot increase the size of files dynamically, we have to give
/// `Create` the initial size of the file.
///
/// The steps to create a file are:
/// 1. Make sure the file does not already exist.
/// 2. Allocate a sector for the file header.
/// 3. Allocate space on disk for the data blocks for the file.
/// 4. Add the name to the directory.
/// 5. Store the new file header on disk.
/// 6. Flush the changes to the bitmap and the directory back to disk.
///
/// Return true if everything goes ok, otherwise, return false.
///
/// Create fails if:
/// * file is already in directory;
/// * no free space for file header;
/// * no free entry for file in directory;
/// * no free space for data blocks for the file.
///
/// Note that this implementation assumes there is no concurrent access to
/// the file system!
///
/// * `name` is the name of file to be created.
/// * `initialSize` is the size of file to be created.
bool
FileSystem::Create(const char *path, unsigned initialSize)
{
    ASSERT(path != nullptr);

    DEBUG('f', "Creating file %s\n", path);

    OpenFile *directoryFile = nullptr;

    char* parentPath = new char[256];
    char* childPath = new char[FILE_NAME_MAX_LEN + 1];

    GetParentAndChildPath(path, parentPath, childPath);
    directoryFile = TranslatePath(parentPath, true);
    delete [] parentPath;
    
    if (!directoryFile) {
        delete [] childPath;
        return false;
    }

    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();

    Directory *dir = new Directory();
    dir->FetchFrom(directoryFile);

    bool success;

    if (dir->Find(childPath) != -1) {
        success = false;  // File is already in directory.
    } else {
        freeMapFile->GetFileTableEntry()->metadata_lock->Acquire();
        Bitmap *freeMap = new Bitmap(NUM_SECTORS);
        freeMap->FetchFrom(freeMapFile);
        int sector = freeMap->Find();
          // Find a sector to hold the file header.
        if (sector == -1) {
            success = false;  // No free block for file header.
            freeMapFile->GetFileTableEntry()->metadata_lock->Release();
        } else if (!dir->Add(childPath, sector)) {
            success = false;  // No space in directory.
            freeMapFile->GetFileTableEntry()->metadata_lock->Release();
        } else {
            FileHeader *h = new FileHeader;
            success = h->Allocate(freeMap, initialSize, false);
              // Fails if no space on disk for data.
            if (success) {
                // Everything worked, flush all changes back to disk.
                freeMap->WriteBack(freeMapFile); // volcamos primero el freeMap para poder
                // soltar el metadata_lock del freeMapFile y que dir->WriteBack
                // lo pueda volver a tomar luego si es que lo necesita
                freeMapFile->GetFileTableEntry()->metadata_lock->Release();
                h->WriteBack(sector);
                dir->WriteBack(directoryFile);
                
            } else {
                DEBUG('f', "No hay suficiente espacio en el disco para crear el archivo: %s\n", path);
                freeMapFile->GetFileTableEntry()->metadata_lock->Release();
            }
            delete h;
        }
        delete freeMap;
    }
    directoryFile->GetFileTableEntry()->metadata_lock->Release();
    delete directoryFile;
    delete [] childPath;
    delete dir;
    return success;
}

/// Open a file for reading and writing.
///
/// To open a file:
/// 1. Find the location of the file's header, using the directory.
/// 2. Bring the header into memory.
///
/// * `name` is the text name of the file to be opened.
OpenFile *
FileSystem::Open(const char *path)
{
    ASSERT(path != nullptr);

    Directory *dir = new Directory();
    OpenFile  *openFile = nullptr;

    OpenFile *directoryFile = nullptr;

    char* parentPath = new char[256];
    char* childPath = new char[FILE_NAME_MAX_LEN + 1];

    GetParentAndChildPath(path, parentPath, childPath);
    directoryFile = TranslatePath(parentPath, true);
    delete [] parentPath;
    
    if (!directoryFile) {
        delete dir;
        delete [] childPath;
        return nullptr;
    }

    directoryFile->GetFileTableEntry()->metadata_lock->Acquire(); // protejo que nadie borre el archivo mientras lo estoy abriendo

    DEBUG('f', "Opening file %s\n", childPath);
    dir->FetchFrom(directoryFile);
    int sector = dir->Find(childPath);
    bool file_table_lock_released = false;
    if (sector >= 0) {
        file_table_lock->Acquire();
        FileTableEntry *file_table_entry = GetFileTableEntryBySector(sector);
        if (file_table_entry != nullptr && !file_table_entry->readyToRemove) {
            openFile = new OpenFile(file_table_entry->hdr, file_table_entry);
            file_table_entry->numThreadsUsingFile++;
        }
        if (file_table_entry != nullptr && file_table_entry->readyToRemove) {
            openFile = nullptr;
        }
        if (file_table_entry == nullptr) {
            // Creamos la entrada en la file table
            FileHeader *hdr = new FileHeader;
            hdr->FetchFrom(sector);
            file_table_entry = CreateFileTableEntry(sector, hdr);
            if (InsertFileTableEntry(file_table_entry)) {
                file_table_lock->Release();
                file_table_lock_released = true;
                openFile = new OpenFile(hdr, file_table_entry);
            } else {
                file_table_lock->Release();
                // no hay mas espacio en la tabla
                delete hdr;
                delete file_table_entry->data_lock;
                delete file_table_entry->metadata_lock;
                delete file_table_entry;
                file_table_lock_released = true;
                openFile = nullptr;
            }
            // todo fileH creado para un OpenFile nunca
            // hay que liberarlo luego, ya que todos los threads
            // que luego habran ese archivo compartiran ese mismo fileH
        }
        if (!file_table_lock_released) file_table_lock->Release();
    }
    directoryFile->GetFileTableEntry()->metadata_lock->Release();
    delete [] childPath;
    delete directoryFile;
    delete dir;
    return openFile;  // Return null if not found.
}

/// Delete a file from the file system.
///
/// This requires:
/// 1. Remove it from the directory.
/// 2. Delete the space for its header.
/// 3. Delete the space for its data blocks.
/// 4. Write changes to directory, bitmap back to disk.
///
/// Return true if the file was deleted, false if the file was not in the
/// file system.
///
/// * `name` is the text name of the file to be removed.
bool
FileSystem::Remove(const char *path)
{
    ASSERT(path != nullptr);

    if (*path == '\0') return false;

    Directory *dir = new Directory();
    OpenFile *directoryFile = nullptr;

    char* parentPath = new char[256];
    char* childPath = new char[FILE_NAME_MAX_LEN + 1]; // hacer delete de ambos

    GetParentAndChildPath(path, parentPath, childPath);
    directoryFile = TranslatePath(parentPath, true);
    delete [] parentPath;
    
    if (!directoryFile) {
        delete dir;
        delete [] childPath;
        return false;
    }

    directoryFile->GetFileTableEntry()->metadata_lock->Acquire(); // protejo que nadie abra el archivo mientras lo estoy eliminando

    dir->FetchFrom(directoryFile);
    int sector = dir->Find(childPath);
    if (sector == -1) {
       DEBUG('f', "No encontro el archivo a eliminar: %s\n", path);
       delete dir;
       directoryFile->GetFileTableEntry()->metadata_lock->Release();
       delete directoryFile;
       delete [] childPath;
       return false;  // file not found
    }

    file_table_lock->Acquire();

    // Verifico si el archivo no esta siendo usado por otros threads
    FileTableEntry *file_table_entry = GetFileTableEntryBySector(sector);
    if (file_table_entry != nullptr && file_table_entry->numThreadsUsingFile > 0) {
        file_table_entry->readyToRemove = true;
        delete dir;
        file_table_lock->Release();
        directoryFile->GetFileTableEntry()->metadata_lock->Release();
        delete directoryFile;
        delete [] childPath;
        return true;
    }

    if (file_table_entry != nullptr && file_table_entry->numThreadsUsingFile == 0) {
        DeleteFileTableEntry(file_table_entry);
    }

    FileHeader *fileH = new FileHeader;
    fileH->FetchFrom(sector);

    bool fileHIsUsedByAFileTableEntry = false;

    if (fileH->GetIsDirectory()) {

        fileHIsUsedByAFileTableEntry = true; // vamos a usar a fileH para un OpenFile.
                                            // todo fileH creado para un OpenFile nunca
                                            // hay que liberarlo luego, ya que todos los threads
                                            // que luego habran ese archivo compartiran ese mismo fileH
        
        file_table_entry = CreateFileTableEntry(sector, fileH);
        // No nos fijamos si ya existe la entrada en la fileTable ya que
        // ya nos fijamos antes. No llamamos a OpenDirectory porque necesitamos tener
        // tomado el lock de la fileTable
        if (InsertFileTableEntry(file_table_entry)) {
            file_table_lock->Release();
            OpenFile *directoryFileToRemove = new OpenFile(fileH, file_table_entry);
            Directory *dir_to_remove = new Directory();
            dir_to_remove->FetchFrom(directoryFileToRemove);
            List<char*> *names = dir_to_remove->GetDirEntrieNames();
            char *name = nullptr;
            directoryFile->GetFileTableEntry()->metadata_lock->Release();
            while ((name = names->Pop()) != nullptr) {
                if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
                char *path_to_remove = new char[strlen(path)+strlen(name)+2];
                sprintf(path_to_remove, "%s/%s", path, name);
                Remove(path_to_remove);
                delete [] path_to_remove;
            }
            directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
            delete names;
            delete dir_to_remove;
            delete directoryFileToRemove;
        } else {
            // no hay mas espacio en la tabla
            file_table_lock->Release();
            printf("La file table se quedo sin espacio mientras se eliminaba el directorio\n");
            delete fileH;
            delete file_table_entry->data_lock;
            delete file_table_entry->metadata_lock;
            delete file_table_entry;
        }

    } else {
        file_table_lock->Release();
    }

    if (fileHIsUsedByAFileTableEntry) {
        fileH = new FileHeader;
        fileH->FetchFrom(sector);
    }

    freeMapFile->GetFileTableEntry()->metadata_lock->Acquire();

    Bitmap *freeMap = new Bitmap(NUM_SECTORS);
    freeMap->FetchFrom(freeMapFile);

    fileH->Deallocate(freeMap);  // Remove data blocks.
    freeMap->Clear(sector);      // Remove header block.
    dir->Remove(childPath);

    freeMap->WriteBack(freeMapFile);  // Flush to disk.

    freeMapFile->GetFileTableEntry()->metadata_lock->Release();

    dir->WriteBack(directoryFile);    // Flush to disk.

    directoryFile->GetFileTableEntry()->metadata_lock->Release();

    delete directoryFile;
    delete [] childPath;
    delete fileH;
    delete dir;
    delete freeMap;
    return true;
}

/// List all the files in the file system directory.
void
FileSystem::ListFiles(int dirSector, int numSpaces)
{
    OpenFile *directoryFile = OpenDirectory(dirSector);

    if (!directoryFile) return;

    Directory *dir = new Directory();

    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
    dir->FetchFrom(directoryFile);
    directoryFile->GetFileTableEntry()->metadata_lock->Release();

    delete directoryFile;

    char *buffer = new char[numSpaces+256];

    for (int i = 0; i < numSpaces; i++) {
        buffer[i] = ' ';
    }

    FileHeader *hdr = nullptr;

    for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
        if (dir->GetRaw()->table[i].inUse) {
            hdr = new FileHeader;
            hdr->FetchFrom(dir->GetRaw()->table[i].sector);
            if (!hdr->GetIsDirectory()) {
                delete hdr;
                snprintf(&buffer[numSpaces], 256, "%s", dir->GetRaw()->table[i].name);
                printf("%s\n", buffer);
                continue;
            }
            delete hdr;
            snprintf(&buffer[numSpaces], 256, "%s/", dir->GetRaw()->table[i].name);
            printf("%s\n", buffer);
            if (strcmp(dir->GetRaw()->table[i].name, ".") == 0 || strcmp(dir->GetRaw()->table[i].name, "..") == 0) continue;
            ListFiles(dir->GetRaw()->table[i].sector, numSpaces + 5);
        }
    }

    delete [] buffer;
    delete dir;
}

static bool
AddToShadowBitmap(unsigned sector, Bitmap *map)
{
    ASSERT(map != nullptr);

    if (map->Test(sector)) {
        DEBUG('f', "Sector %u was already marked.\n", sector);
        return false;
    }
    map->Mark(sector);
    DEBUG('f', "Marked sector %u.\n", sector);
    return true;
}

static bool
CheckForError(bool value, const char *message)
{
    if (!value) {
        DEBUG('f', "Error: %s\n", message);
    }
    return !value;
}

static bool
CheckSector(unsigned sector, Bitmap *shadowMap)
{
    if (CheckForError(sector < NUM_SECTORS,
                      "sector number too big.  Skipping bitmap check.")) {
        return true;
    }
    return CheckForError(AddToShadowBitmap(sector, shadowMap),
                         "sector number already used.");
}

static bool
CheckFileHeader(const RawFileHeader *rh, unsigned num, Bitmap *shadowMap)
{
    ASSERT(rh != nullptr);

    bool error = false;

    DEBUG('f', "Checking file header %u.  File size: %u bytes, number of sectors: %u.\n",
          num, rh->numBytes, rh->numSectors);
    error |= CheckForError(rh->numSectors >= DivRoundUp(rh->numBytes,
                                                        SECTOR_SIZE),
                           "sector count not compatible with file size.");
    error |= CheckForError(rh->numSectors < NUM_DIRECT,
                           "too many blocks.");
    
    DoubleIndirectTable *double_table = new DoubleIndirectTable();
    double_table->FetchFrom(rh->double_table_sector);
    double_table->CheckSectors(shadowMap, CheckSector);
    delete double_table;

    return error;
}

static bool
CheckBitmaps(const Bitmap *freeMap, const Bitmap *shadowMap)
{
    bool error = false;
    for (unsigned i = 0; i < NUM_SECTORS; i++) {
        DEBUG('f', "Checking sector %u. Original: %u, shadow: %u.\n",
              i, freeMap->Test(i), shadowMap->Test(i));
        error |= CheckForError(freeMap->Test(i) == shadowMap->Test(i),
                               "inconsistent bitmap.");
    }
    return error;
}

static bool
CheckDirectory(const RawDirectory *rd, Bitmap *shadowMap)
{
    ASSERT(rd != nullptr);
    ASSERT(shadowMap != nullptr);

    bool error = false;
    unsigned nameCount = 0;
    const char *knownNames[NUM_DIR_ENTRIES];

    for (unsigned i = 0; i < NUM_DIR_ENTRIES; i++) {
        DEBUG('f', "Checking direntry: %u.\n", i);
        const DirectoryEntry *e = &rd->table[i];

        if (e->inUse) {
            if (strlen(e->name) > FILE_NAME_MAX_LEN) {
                DEBUG('f', "Filename too long.\n");
                error = true;
            }

            // Check for repeated filenames.
            DEBUG('f', "Checking for repeated names.  Name count: %u.\n",
                  nameCount);
            bool repeated = false;
            for (unsigned j = 0; j < nameCount; j++) {
                DEBUG('f', "Comparing \"%s\" and \"%s\".\n",
                      knownNames[j], e->name);
                if (strcmp(knownNames[j], e->name) == 0) {
                    DEBUG('f', "Repeated filename.\n");
                    repeated = true;
                    error = true;
                }
            }
            if (!repeated) {
                knownNames[nameCount] = e->name;
                DEBUG('f', "Added \"%s\" at %u.\n", e->name, nameCount);
                nameCount++;
            }

            // Check sector.
            if (strcmp(e->name, ".") != 0 && strcmp(e->name, "..") != 0) {
                error |= CheckSector(e->sector, shadowMap);
            }

            // Check file header.
            FileHeader *h = new FileHeader;
            const RawFileHeader *rh = h->GetRaw();
            h->FetchFrom(e->sector);
            if (strcmp(e->name, ".") != 0 && strcmp(e->name, "..") != 0) {
                error |= CheckFileHeader(rh, e->sector, shadowMap);
            }
            OpenFile *directoryFile = nullptr;
            if (h->GetIsDirectory() && strcmp(e->name, ".") != 0 && strcmp(e->name, "..") != 0) {
                if ((directoryFile = fileSystem->OpenDirectory(e->sector)) == nullptr) {
                    error |= 1;
                    DEBUG('f', "No se pudo abrir el openFile asociado a un directorio\n");
                } else {
                    Directory *dir = new Directory();
                    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
                    dir->FetchFrom(directoryFile);
                    directoryFile->GetFileTableEntry()->metadata_lock->Release();
                    delete directoryFile;
                    CheckDirectory(dir->GetRaw(), shadowMap);
                    delete dir;
                }
            }
            delete h;
        }
    }
    return error;
}

bool
FileSystem::Check()
{

    DEBUG('f', "Performing filesystem check\n");
    bool error = false;

    Bitmap *shadowMap = new Bitmap(NUM_SECTORS);
    shadowMap->Mark(FREE_MAP_SECTOR);
    shadowMap->Mark(DIRECTORY_SECTOR);

    DEBUG('f', "Checking bitmap's file header.\n");

    FileHeader *bitH = new FileHeader;
    const RawFileHeader *bitRH = bitH->GetRaw();
    bitH->FetchFrom(FREE_MAP_SECTOR);
    DEBUG('f', "  File size: %u bytes, expected %u bytes.\n"
               "  Number of sectors: %u, expected %u.\n",
          bitRH->numBytes, FREE_MAP_FILE_SIZE,
          bitRH->numSectors, FREE_MAP_FILE_SIZE / SECTOR_SIZE);
    error |= CheckForError(bitRH->numBytes == FREE_MAP_FILE_SIZE,
                           "bad bitmap header: wrong file size.");
    error |= CheckForError(bitRH->numSectors == FREE_MAP_FILE_SIZE / SECTOR_SIZE,
                           "bad bitmap header: wrong number of sectors.");
    error |= CheckFileHeader(bitRH, FREE_MAP_SECTOR, shadowMap);
    delete bitH;

    DEBUG('f', "Checking directory.\n");

    FileHeader *dirH = new FileHeader;
    const RawFileHeader *dirRH = dirH->GetRaw();
    dirH->FetchFrom(DIRECTORY_SECTOR);
    error |= CheckFileHeader(dirRH, DIRECTORY_SECTOR, shadowMap);
    delete dirH;

    Bitmap *freeMap = new Bitmap(NUM_SECTORS);
    freeMap->FetchFrom(freeMapFile);
    OpenFile *directoryFile = OpenDirectory(DIRECTORY_SECTOR);
    if (!directoryFile) {
        error |= 1;
        DEBUG('f', "No se pudo abrir el openFile del directorio /\n");
    } else {
        Directory *dir = new Directory();
        const RawDirectory *rdir = dir->GetRaw();
        directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
        dir->FetchFrom(directoryFile);
        directoryFile->GetFileTableEntry()->metadata_lock->Release();
        delete directoryFile;
        error |= CheckDirectory(rdir, shadowMap);
        delete dir;
    }

    // The two bitmaps should match.
    DEBUG('f', "Checking bitmap consistency.\n");
    error |= CheckBitmaps(freeMap, shadowMap);
    delete shadowMap;
    delete freeMap;

    DEBUG('f', error ? "Filesystem check failed.\n"
                     : "Filesystem check succeeded.\n");

    return !error;
}

static void
PrintDirectory(int dirSector, char *dirName)
{
    OpenFile *directoryFile = fileSystem->OpenDirectory(dirSector);

    if (!directoryFile) return;

    Directory *dir = new Directory();

    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
    dir->FetchFrom(directoryFile);
    directoryFile->GetFileTableEntry()->metadata_lock->Release();

    delete directoryFile;

    FileHeader *hdr = nullptr;

    dir->Print(dirName);

    printf("--------------------------------\n");

    for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
        if (dir->GetRaw()->table[i].inUse) {
            hdr = new FileHeader;
            hdr->FetchFrom(dir->GetRaw()->table[i].sector);
            if (!hdr->GetIsDirectory()) {
                delete hdr;
                continue;
            }
            delete hdr;
            if (strcmp(dir->GetRaw()->table[i].name, ".") == 0 || strcmp(dir->GetRaw()->table[i].name, "..") == 0) continue;
            int length = strlen(dirName) + strlen(dir->GetRaw()->table[i].name) + 2;
            char *buffer = new char[strlen(dirName) + strlen(dir->GetRaw()->table[i].name) + 2];
            snprintf(buffer, length, "%s%s/", dirName, dir->GetRaw()->table[i].name);
            PrintDirectory(dir->GetRaw()->table[i].sector, buffer);
            delete [] buffer;
        }
    }

    delete dir;
}


/// Print everything about the file system:
/// * the contents of the bitmap;
/// * the contents of the directory;
/// * for each file in the directory:
///   * the contents of the file header;
///   * the data in the file.
void
FileSystem::Print()
{
    // TODO:: hacerlo para subdirectorios

    FileHeader *bitH    = new FileHeader;
    FileHeader *dirH    = new FileHeader;
    Bitmap     *freeMap = new Bitmap(NUM_SECTORS);

    printf("--------------------------------\n");
    bitH->FetchFrom(FREE_MAP_SECTOR);
    bitH->Print("Bitmap");

    printf("--------------------------------\n");
    dirH->FetchFrom(DIRECTORY_SECTOR);
    dirH->Print("Directory");

    printf("--------------------------------\n");
    freeMap->FetchFrom(freeMapFile);
    freeMap->Print();
    printf("--------------------------------\n");

    PrintDirectory(DIRECTORY_SECTOR, (char*)"/");

    delete bitH;
    delete dirH;
    delete freeMap;
}

FileTableEntry **
FileSystem::GetFileTable() {
    return file_table;
}

Lock *
FileSystem::GetFileTableLock() const {
    return file_table_lock;
}

FileTableEntry*
FileSystem::GetFileTableEntryBySector(int sector) const {

    ASSERT(sector >= 0);

    FileTableEntry *entry = nullptr;

    for (int i = 0; i < MAX_FILE_TABLE_SIZE; i++) {

        FileTableEntry *file_table_entry = file_table[i];

        if (file_table_entry == nullptr) continue;

        if (file_table_entry->sector != sector) continue;
        
        entry = file_table_entry;

        break;

    }

    return entry;

}

bool 
FileSystem::InsertFileTableEntry(FileTableEntry *file_table_entry) {

    bool status = false;

    for (int i = 0; i < MAX_FILE_TABLE_SIZE; i++) {

        if (file_table[i] != nullptr) continue;

        file_table[i] = file_table_entry;

        status = true;

        break;

    }

    return status;

}

bool 
FileSystem::DeleteFileTableEntry(FileTableEntry *file_table_entry) {
    ASSERT(file_table_entry != nullptr);

    bool status = false;

    for (int i = 0; i < MAX_FILE_TABLE_SIZE; i++) {

        if (file_table[i] != file_table_entry) continue;

        delete file_table[i]->data_lock;
        delete file_table[i]->metadata_lock;
        delete file_table[i]->hdr;

        delete file_table[i];

        file_table[i] = nullptr;

        status = true;

        break;

    }

    return status;

}

FileTableEntry *
FileSystem::CreateFileTableEntry(int sector, FileHeader *hdr) const {
    FileTableEntry *file_table_entry = new FileTableEntry;
    file_table_entry->data_lock = new Lock("");
    file_table_entry->metadata_lock = new Lock("");
    file_table_entry->numThreadsUsingFile = 1;
    file_table_entry->readyToRemove = false;
    file_table_entry->sector = sector;
    file_table_entry->hdr = hdr;
    return file_table_entry;
}

OpenFile *
FileSystem::GetFreeMapFile() const {
    return freeMapFile;
}

OpenFile *
FileSystem::OpenDirectory(int sector) {
    ASSERT(sector >= 0);
    OpenFile *openFile = nullptr;
    bool file_table_lock_released = false;
    file_table_lock->Acquire();
    FileTableEntry *file_table_entry = GetFileTableEntryBySector(sector);
    if (file_table_entry != nullptr && !file_table_entry->readyToRemove && file_table_entry->hdr->GetIsDirectory()) {
        openFile = new OpenFile(file_table_entry->hdr, file_table_entry);
        file_table_entry->numThreadsUsingFile++;
    }
    if (file_table_entry != nullptr && file_table_entry->readyToRemove) {
        openFile = nullptr;
    }
    if (file_table_entry == nullptr) {
        // Creamos la entrada en la file table
        FileHeader *hdr = new FileHeader;
        hdr->FetchFrom(sector);
        if (!hdr->GetIsDirectory()) {
            file_table_lock->Release();
            delete hdr;
            return nullptr;
        }
        file_table_entry = CreateFileTableEntry(sector, hdr);
        if (InsertFileTableEntry(file_table_entry)) {
            file_table_lock->Release();
            file_table_lock_released = true;
            openFile = new OpenFile(hdr, file_table_entry);
        } else {
            // no hay mas espacio en la tabla
            file_table_lock->Release();
            file_table_lock_released = true;
            delete hdr;
            delete file_table_entry->data_lock;
            delete file_table_entry->metadata_lock;
            delete file_table_entry;
            openFile = nullptr;
        }
    }
    if (!file_table_lock_released) file_table_lock->Release();
    return openFile;
}

bool
FileSystem::MakeDirectory(const char *path) {
    char* parentPath = new char[256];
    char* newDirName = new char[FILE_NAME_MAX_LEN + 1]; // hacer delete de ambos

    GetParentAndChildPath(path, parentPath, newDirName);
    OpenFile *parentFile = TranslatePath(parentPath, true);  
    
    if (parentFile == nullptr) {
        delete [] parentPath;
        delete [] newDirName;
        return false;
    }

    parentFile->GetFileTableEntry()->metadata_lock->Acquire();
    Directory *parentDir = new Directory();
    parentDir->FetchFrom(parentFile);

    if (parentDir->Find(newDirName) != -1) {
        // El nombre ya existe
        parentFile->GetFileTableEntry()->metadata_lock->Release();
        delete [] parentPath;
        delete [] newDirName;
        delete parentDir;
        delete parentFile;
        return false;
    }

    freeMapFile->GetFileTableEntry()->metadata_lock->Acquire();
    Bitmap *freeMap = new Bitmap(NUM_SECTORS);
    freeMap->FetchFrom(freeMapFile);
    
    int newSector = freeMap->Find();
    if (newSector == -1) {
        // El disco esta lleno
        freeMapFile->GetFileTableEntry()->metadata_lock->Release();
        parentFile->GetFileTableEntry()->metadata_lock->Release();
        delete [] parentPath;
        delete [] newDirName;
        delete parentDir; 
        delete parentFile; 
        delete freeMap;
        return false;
    }

    FileHeader *hdr = new FileHeader;
    
    if (!hdr->Allocate(freeMap, DIRECTORY_FILE_SIZE, true)) {
        freeMap->Clear(newSector);
        freeMapFile->GetFileTableEntry()->metadata_lock->Release();
        parentFile->GetFileTableEntry()->metadata_lock->Release();
        delete [] parentPath;
        delete [] newDirName;
        delete parentDir; 
        delete parentFile; 
        delete freeMap; 
        delete hdr;
        return false;
    }

    FileTableEntry* FtEntry = CreateFileTableEntry(newSector, hdr);

    file_table_lock->Acquire();
    if (!InsertFileTableEntry(FtEntry)) {
        file_table_lock->Release();
        freeMapFile->GetFileTableEntry()->metadata_lock->Release();
        parentFile->GetFileTableEntry()->metadata_lock->Release();

        delete FtEntry->data_lock;
        delete FtEntry->metadata_lock;
        delete FtEntry;
        delete hdr;

        delete [] parentPath;
        delete [] newDirName;
        delete parentDir;
        delete parentFile;
        delete freeMap;

        return false;
    }
    file_table_lock->Release();

    hdr->WriteBack(newSector);
    freeMap->WriteBack(freeMapFile);
    freeMapFile->GetFileTableEntry()->metadata_lock->Release();

    Directory *newDir = new Directory();
    int parentSector = parentFile->GetFileTableEntry()->sector; 

    newDir->Add(".", newSector);     
    newDir->Add("..", parentSector); 
    
    OpenFile *newDirFile = new OpenFile(hdr, FtEntry);
    
    newDir->WriteBack(newDirFile);

    parentDir->Add(newDirName, newSector); 
    parentDir->WriteBack(parentFile);
    
    parentFile->GetFileTableEntry()->metadata_lock->Release();

    delete [] parentPath;
    delete [] newDirName;
    delete newDir;
    delete newDirFile;
    delete parentDir; 
    delete parentFile; 
    delete freeMap;

    return true;
}

List<char*> *split(char *str, char separator) {
    List<char*> *list = new List<char*>();

    char *left = str;
    char *right = str;

    while (*left != '\0') {

        if (*right == separator || *right == '\0') {
            int length = right - left;
            char *s = new char[length+1];
            snprintf(s, length+1, "%s", left);
            list->Append(s);
            left = (*right == '\0') ? right : right + 1;
        }

        right++;

    }

    return list;
}

OpenFile*
FileSystem::TranslatePath(char *path, bool isDirectory) {
    
    ASSERT(path != nullptr);

    Directory *dir = new Directory();
    OpenFile *file = nullptr;
    List<char*> *names = nullptr;

    bool file_is_cwd = false;

    if (path[0] == '/') {
        file = OpenDirectory(DIRECTORY_SECTOR);
        names = split(path+1, '/');
    } else {
        ASSERT(currentThread->GetCwd() != nullptr);
        file = currentThread->GetCwd();
        file_is_cwd = true;
        names = split(path, '/');
    }

    char *name = nullptr;

    while ((name = names->Pop()) != nullptr) {
        file->GetFileTableEntry()->metadata_lock->Acquire();
        dir->FetchFrom(file);
        int sector = dir->Find(name);
        file->GetFileTableEntry()->metadata_lock->Release();

        if (sector == -1) {
            if (file && !file_is_cwd) delete file;
            delete [] name;
            file = nullptr;
            break;
        }

        file = nullptr;

        file_is_cwd = false;

        file = OpenDirectory(sector);

        if (!file && names->IsEmpty() && !isDirectory) {

            bool file_table_lock_released = false;
            file_table_lock->Acquire();
            FileTableEntry *file_table_entry = GetFileTableEntryBySector(sector);
            if (file_table_entry != nullptr && !file_table_entry->readyToRemove) {
                file = new OpenFile(file_table_entry->hdr, file_table_entry);
                file_table_entry->numThreadsUsingFile++;
            }
            if (file_table_entry != nullptr && file_table_entry->readyToRemove) {
                file = nullptr;
            }
            if (file_table_entry == nullptr) {
                // Creamos la entrada en la file table
                FileHeader *hdr = new FileHeader;
                hdr->FetchFrom(sector);
                file_table_entry = CreateFileTableEntry(sector, hdr);
                if (InsertFileTableEntry(file_table_entry)) {
                    file_table_lock->Release();
                    file_table_lock_released = true;
                    file = new OpenFile(hdr, file_table_entry);
                } else {
                    // no hay mas espacio en la tabla
                    file_table_lock->Release();
                    file_table_lock_released = true;
                    delete hdr;
                    delete file_table_entry->data_lock;
                    delete file_table_entry->metadata_lock;
                    delete file_table_entry;
                    file = nullptr;
                }
            }
            if (!file_table_lock_released) file_table_lock->Release();

            delete [] name;
            break;

        }

        delete [] name;

        if (file && names->IsEmpty() && !isDirectory) {
            delete file;
            file = nullptr;
            break;
        }

        if (file) {
            file_is_cwd = false;
            continue;
        }

        break;

    }

    while ((name = names->Pop()) != nullptr) {
        delete [] name;
    }

    delete dir;
    if (names) delete names;

    if (file && file_is_cwd && isDirectory) {
        //Creamos una copia del cwd OpenFile
        file = OpenDirectory(file->GetFileTableEntry()->sector);
    }

    if (file_is_cwd && !isDirectory) {
        return nullptr;
    }

    return file;

}

char *
FileSystem::DirectorySectorToAbsolutePath(int sector) {
    if (sector < 0) return nullptr;
    if (sector == DIRECTORY_SECTOR) {
        // estoy en el directorio /
        char *absolutePath = new char[2];
        snprintf(absolutePath, 2, "%s", "/");
        return absolutePath;
    }
    OpenFile *directoryFile = OpenDirectory(sector);
    if (!directoryFile) {
        // el sector no es el fileHeader de un directorio
        return nullptr;
    }
    Directory *dir = new Directory();
    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
    dir->FetchFrom(directoryFile);
    directoryFile->GetFileTableEntry()->metadata_lock->Release();
    delete directoryFile;
    int parentDirSector = -1;
    for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
        if (dir->GetRaw()->table[i].inUse && strcmp(dir->GetRaw()->table[i].name, "..") == 0) {
            parentDirSector = dir->GetRaw()->table[i].sector;
            break;
        }
    }
    delete dir;
    if (parentDirSector == -1) {
        DEBUG('f', "No se encontro la dirEntry .. en DirectorySectorToAbsolutePath()\n");
        return nullptr;
    }

    char *dirName = nullptr;
    directoryFile = OpenDirectory(parentDirSector);
    if (!directoryFile) {
        DEBUG('f', "La dirEntry .. no era un directorio\n");
        return nullptr;
    }
    dir = new Directory();
    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
    dir->FetchFrom(directoryFile);
    directoryFile->GetFileTableEntry()->metadata_lock->Release();
    delete directoryFile;
    for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
        if (dir->GetRaw()->table[i].inUse && dir->GetRaw()->table[i].sector == (unsigned)sector) {
            int length = strlen(dir->GetRaw()->table[i].name) + 1;
            dirName = new char[length];
            snprintf(dirName, length, "%s", dir->GetRaw()->table[i].name);
            break;
        }
    }
    delete dir;
    if (!dirName) {
        DEBUG('f', "No se encontro la dirEntry del directorio en el directorio padre en DirectorySectorToAbsolutePath()\n");
        return nullptr;
    }
    char *prefix = DirectorySectorToAbsolutePath(parentDirSector);
    if (!prefix) {
        DEBUG('f', "No se pudo crear el prefijo de ruta del directorio padre\n");
        delete [] dirName;
        return nullptr;
    }
    int length = strlen(prefix) + strlen(dirName) + 2;
    char *absolutePath = new char[length];
    snprintf(absolutePath, length, "%s%s/", prefix, dirName);
    delete [] prefix;
    delete [] dirName;
    return absolutePath;
}

char *
FileSystem::SectorToAbsolutePath(int sector) {
    if (sector < 0) return nullptr;
    if (sector == DIRECTORY_SECTOR) {
        char *absolutePath = new char[2];
        snprintf(absolutePath, 2, "%s", "/");
        return absolutePath;
    }
    OpenFile *directoryFile = OpenDirectory(DIRECTORY_SECTOR);
    if (!directoryFile) return nullptr;
    Directory *dir = new Directory();
    directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
    dir->FetchFrom(directoryFile);
    directoryFile->GetFileTableEntry()->metadata_lock->Release();
    char *fileName = nullptr;
    int sectorOfParentDir = -1;
    List<DirectoryEntry> *dirEntryQueue = new List<DirectoryEntry>();
    List<int> *parentDirSectorQueue = new List<int>();
    for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
        if (dir->GetRaw()->table[i].inUse && strcmp(dir->GetRaw()->table[i].name, ".") != 0 && strcmp(dir->GetRaw()->table[i].name, "..") != 0) {
            dirEntryQueue->Append(dir->GetRaw()->table[i]);
            parentDirSectorQueue->Append(DIRECTORY_SECTOR);
        }
    }
    delete dir;
    delete directoryFile;
    while (!dirEntryQueue->IsEmpty()) {
        DirectoryEntry dirEntry = dirEntryQueue->Pop();
        int parentDirSector = parentDirSectorQueue->Pop();
        if (!dirEntry.inUse) continue;
        if (dirEntry.sector == (unsigned)sector) {
            int length = strlen(dirEntry.name) + 1;
            fileName = new char[length];
            snprintf(fileName, length, "%s", dirEntry.name);
            sectorOfParentDir = parentDirSector;
            break;
        }
        FileHeader *hdr = new FileHeader;
        hdr->FetchFrom(dirEntry.sector);
        if (!hdr->GetIsDirectory()) {
            delete hdr;
            continue;
        }
        delete hdr;
        dir = new Directory();
        directoryFile = OpenDirectory(dirEntry.sector);
        if (!directoryFile) {
            delete dir;
            continue;
        }
        directoryFile->GetFileTableEntry()->metadata_lock->Acquire();
        dir->FetchFrom(directoryFile);
        directoryFile->GetFileTableEntry()->metadata_lock->Release();
        for (unsigned i = 0; i < dir->GetRaw()->tableSize; i++) {
            if (dir->GetRaw()->table[i].inUse && strcmp(dir->GetRaw()->table[i].name, ".") != 0 && strcmp(dir->GetRaw()->table[i].name, "..") != 0) {
                dirEntryQueue->Append(dir->GetRaw()->table[i]);
                parentDirSectorQueue->Append(dirEntry.sector);
            }
        }
        delete dir;
        delete directoryFile;

    }
    delete dirEntryQueue;
    delete parentDirSectorQueue;

    if (sectorOfParentDir == -1) {
        // archivo no encontrado
        return nullptr;
    }

    char *path = DirectorySectorToAbsolutePath(sectorOfParentDir);
    if (!path) {
        // sector invalido
        delete [] fileName;
        return nullptr;
    }
    int length = strlen(path) + strlen(fileName) + 1;
    char *absolutePath = new char[length];
    snprintf(absolutePath, length, "%s%s", path, fileName);
    delete [] path;
    delete [] fileName;
    return absolutePath;
}