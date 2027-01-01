/* Finds the entry in CrossOver's {type, SID} table that su-start.c replaces.
 * Plain C without Windows headers, so tests/test_sidtable.c runs directly on the Mac. */
#ifndef SIDTABLE_H
#define SIDTABLE_H
#include <stddef.h>
#include <string.h>

#define ENTRY_SIZE 16
/* The type of the entry we expect to find. Tests override it to fake an unknown table. */
#ifndef SYSTEM_LABEL_TYPE
#define SYSTEM_LABEL_TYPE 69
#endif

/* The unused "system" label (69, S-1-16-16384)... */
static const unsigned char entry_have[ENTRY_SIZE]={SYSTEM_LABEL_TYPE,0,0,0, 1,1,0,0,0,0,0,16, 0,0x40,0,0};
/* ...becomes the missing "untrusted" label (65, S-1-16-0). */
static const unsigned char entry_want[ENTRY_SIZE]={65,0,0,0, 1,1,0,0,0,0,0,16, 0,0,0,0};

/* Returns how often the entry occurs at a 4-byte boundary. Only 1 is safe to patch.
 * *at is the offset of the last match, and is left alone if there is none. */
static size_t find_entry(const unsigned char *image,size_t size,size_t *at){
 size_t i,hits=0;
 for(i=0;i+ENTRY_SIZE<=size;i+=4)if(!memcmp(image+i,entry_have,ENTRY_SIZE)){*at=i;hits++;}
 return hits;}
#endif
