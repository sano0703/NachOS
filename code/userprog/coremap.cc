#include "coremap.hh"
#include "userprog/address_space.hh" 
#include "lib/bitmap.hh"    
#include "lib/utility.hh"

CoreMap::CoreMap(unsigned _numFrames) {
    numFrames = _numFrames;
    entries = new CoreMapEntry[numFrames];
    freeMemoryMapCoreMap = new Bitmap(numFrames);
    for(unsigned i=0; i<numFrames; i++) {
        entries[i].owner = nullptr;
        entries[i].vpn = -1;
    }
}

CoreMap::~CoreMap() {
    delete [] entries;
    delete freeMemoryMapCoreMap;
}

int 
CoreMap::Find() {
    return freeMemoryMapCoreMap->Find(); 
}

void 
CoreMap::Clear(unsigned frame) {
    ASSERT(frame < numFrames);
    
    freeMemoryMapCoreMap->Clear(frame);
    entries[frame].owner = nullptr;
    entries[frame].vpn = -1;
}


void 
CoreMap::NewOwner(unsigned frame, AddressSpace *owner, unsigned vpn) {
    ASSERT(frame < numFrames);
    ASSERT(owner != nullptr);
    
    entries[frame].owner = owner;
    entries[frame].vpn = vpn;
}

AddressSpace* 
CoreMap::GetOwner(unsigned frame) {
    ASSERT(frame < numFrames);

    return entries[frame].owner;
}

unsigned 
CoreMap::GetVpn(unsigned frame) {
    ASSERT(frame < numFrames);

    return entries[frame].vpn;
}

unsigned 
CoreMap::GetnumFrames() {
    return numFrames;
}