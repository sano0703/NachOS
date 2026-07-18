/// Routines to manage a directory of file names.
///
/// The directory is a table of fixed length entries; each entry represents a
/// single file, and contains the file name, and the location of the file
/// header on disk.  The fixed size of each directory entry means that we
/// have the restriction of a fixed maximum size for file names.
///
/// The constructor initializes an empty directory of a certain size; we use
/// ReadFrom/WriteBack to fetch the contents of the directory from disk, and
/// to write back any modifications back to disk.
///
/// Also, this implementation has the restriction that the size of the
/// directory cannot expand.  In other words, once all the entries in the
/// directory are used, no more files can be created.  Fixing this is one of
/// the parts to the assignment.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "directory.hh"
#include "directory_entry.hh"
#include "file_header.hh"
#include "lib/utility.hh"

#include <stdio.h>
#include <string.h>


/// Initialize a directory; initially, the directory is completely empty.  If
/// the disk is being formatted, an empty directory is all we need, but
/// otherwise, we need to call FetchFrom in order to initialize it from disk.
///
/// * `size` is the number of entries in the directory.
Directory::Directory()
{
    raw.table = new DirectoryEntry[NUM_DIR_ENTRIES];
    raw.tableSize = NUM_DIR_ENTRIES;
    for (unsigned i = 0; i < raw.tableSize; i++) {
        memset(&raw.table[i], 0, sizeof(raw.table[i]));
        raw.table[i].inUse = false;
    }
}

/// De-allocate directory data structure.
Directory::~Directory()
{
    if (raw.table) delete [] raw.table;
}

/// Read the contents of the directory from disk.
///
/// * `file` is file containing the directory contents.
void
Directory::FetchFrom(OpenFile *file)
{
    ASSERT(file != nullptr);
    raw.tableSize = file->GetFileTableEntry()->hdr->FileLength() / sizeof (DirectoryEntry);
    if (raw.table) delete [] raw.table;
    raw.table = new DirectoryEntry[raw.tableSize];
    file->ReadAt((char *) raw.table,
                 raw.tableSize * sizeof (DirectoryEntry), 0);
}

/// Write any modifications to the directory back to disk.
///
/// * `file` is a file to contain the new directory contents.
void
Directory::WriteBack(OpenFile *file)
{
    ASSERT(file != nullptr);
    if (!raw.table) {
        raw.tableSize = file->GetFileTableEntry()->hdr->FileLength() / sizeof (DirectoryEntry);
        raw.table = new DirectoryEntry[raw.tableSize];
    }
    file->WriteAt((char *) raw.table,
                  raw.tableSize * sizeof (DirectoryEntry), 0);
}

/// Look up file name in directory, and return its location in the table of
/// directory entries.  Return -1 if the name is not in the directory.
///
/// * `name` is the file name to look up.
int
Directory::FindIndex(const char *name)
{
    ASSERT(name != nullptr);

    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (raw.table[i].inUse
              && !strncmp(raw.table[i].name, name, FILE_NAME_MAX_LEN)) {
            return i;
        }
    }
    return -1;  // name not in directory
}

/// Look up file name in directory, and return the disk sector number where
/// the file's header is stored.  Return -1 if the name is not in the
/// directory.
///
/// * `name` is the file name to look up.
int
Directory::Find(const char *name)
{
    ASSERT(name != nullptr);

    int i = FindIndex(name);
    if (i != -1) {
        return raw.table[i].sector;
    }
    return -1;
}

/// Add a file into the directory.  Return true if successful; return false
/// if the file name is already in the directory, or if the directory is
/// completely full, and has no more space for additional file names.
///
/// * `name` is the name of the file being added.
/// * `newSector` is the disk sector containing the added file's header.
bool
Directory::Add(const char *name, int newSector)
{
    ASSERT(name != nullptr);

    if (FindIndex(name) != -1) {
        return false;
    }

    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (!raw.table[i].inUse) {
            raw.table[i].inUse = true;
            strncpy(raw.table[i].name, name, FILE_NAME_MAX_LEN);
            raw.table[i].name[FILE_NAME_MAX_LEN] = '\0';
            raw.table[i].sector = newSector;
            return true;
        }
    }

    unsigned newSize = raw.tableSize * 2;

    if ((newSize * sizeof(DirectoryEntry)) > MAX_FILE_SIZE) {
        if (((raw.tableSize + 1) * sizeof(DirectoryEntry)) > MAX_FILE_SIZE) {
            // no puedo agrandar la tabla de dirEntries
            return false;
        }
        newSize = raw.tableSize + 1;
    }

    DirectoryEntry *new_table = new DirectoryEntry[newSize];

    for (unsigned i = 0; i < newSize; i++) {
        if (i < raw.tableSize) {
            new_table[i] = raw.table[i];
            continue;
        }

        if (i == raw.tableSize) {
            strncpy(new_table[i].name, name, FILE_NAME_MAX_LEN);
            new_table[i].name[FILE_NAME_MAX_LEN] = '\0';
            new_table[i].sector = newSector;
            new_table[i].inUse = true;
            continue;
        }

        new_table[i].inUse = false;
    }

    delete [] raw.table;

    raw.table = new_table;
    raw.tableSize = newSize;

    return true;
}

/// Remove a file name from the directory.   Return true if successful;
/// return false if the file is not in the directory.
///
/// * `name` is the file name to be removed.
bool
Directory::Remove(const char *name)
{
    ASSERT(name != nullptr);

    int i = FindIndex(name);
    if (i == -1) {
        return false;  // name not in directory
    }
    raw.table[i].inUse = false;
    return true;
}

/// List all the file names in the directory.
void
Directory::ListNames() const
{
    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (raw.table[i].inUse) {
            printf("%s\n", raw.table[i].name);
        }
    }
}

void 
Directory::ListConsole(SynchConsole* console) const {
    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (raw.table[i].inUse) {
            char *name = raw.table[i].name;
            while (*name != '\0') {
                console->Write(*name);
                name++;
            }
            console->Write('\n'); 
        }
    }
}

/// List all the file names in the directory, their `FileHeader` locations,
/// and the contents of each file.  For debugging.
void
Directory::Print(char *dirName) const
{
    FileHeader *hdr = new FileHeader;

    printf("Directory %s contents:\n", dirName);
    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (raw.table[i].inUse) {
            printf("\nDirectory entry:\n"
                   "    name: %s\n"
                   "    sector: %u\n",
                   raw.table[i].name, raw.table[i].sector);
            hdr->FetchFrom(raw.table[i].sector);
            hdr->Print(nullptr);
        }
    }
    printf("\n");
    delete hdr;
}

List<char*> *
Directory::GetDirEntrieNames() {
    List<char*> *names = new List<char*>();
    for (unsigned i = 0; i < raw.tableSize; i++) {
        if (raw.table[i].inUse) {
            names->Append(raw.table[i].name);
        }
    }
    return names;
}

const RawDirectory *
Directory::GetRaw() const
{
    return &raw;
}
