#ifndef NACHOS_USERPROG_COREMAP__HH
#define NACHOS_USERPROG_COREMAP__HH

#include "address_space.hh"
#include "lib/bitmap.hh"

struct CoreMapEntry {
    AddressSpace *owner;
    unsigned vpn;
};

class CoreMap {
public:
    CoreMap(unsigned numFrames);
    ~CoreMap();

    int Find();
    void Clear(unsigned which);

    void NewOwner(unsigned frame, AddressSpace* owner, unsigned vpn);
    AddressSpace *GetOwner(unsigned frame);
    unsigned GetVpn(unsigned frame);
    unsigned GetnumFrames();

private:
    CoreMapEntry *entries;
    Bitmap *freeMemoryMapCoreMap;
    unsigned numFrames;
};

#endif