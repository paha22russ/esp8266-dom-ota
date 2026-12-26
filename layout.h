#pragma once
#define META 0x300000
#define TAG 0x6ab23c1d
#define STAGE 0x100000
#define BACK 0x200000
struct Record {
 uint32_t magic,oldSize,newSize,oldVersion,newVersion;
 uint32_t installed,attempts,confirmed,restore,done;
};
