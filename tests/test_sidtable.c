/* Unit tests for sidtable.h. Run by tests/run.sh. */
#include <stdio.h>
#include "../sidtable.h"
static int failed;
#define CHECK(c) do{if(!(c)){printf("FAIL line %d: %s\n",__LINE__,#c);failed=1;}}while(0)
int main(void){
 unsigned char m[256];size_t at;
#define RESET() (memset(m,0,sizeof m),at=999)
 RESET();CHECK(find_entry(m,sizeof m,&at)==0&&at==999);              /* not there */
 RESET();memcpy(m+64,entry_have,16);CHECK(find_entry(m,sizeof m,&at)==1&&at==64);
 RESET();memcpy(m,entry_have,16);CHECK(find_entry(m,sizeof m,&at)==1&&at==0);      /* at the start */
 RESET();memcpy(m+240,entry_have,16);CHECK(find_entry(m,sizeof m,&at)==1&&at==240);/* at the end */
 CHECK(find_entry(m,255,&at)==0);                                    /* cut off: must not read past the end */
 CHECK(find_entry(m,0,&at)==0);CHECK(find_entry(m,15,&at)==0);
 RESET();memcpy(m+32,entry_have,16);memcpy(m+96,entry_have,16);CHECK(find_entry(m,sizeof m,&at)==2); /* ambiguous */
 RESET();memcpy(m+66,entry_have,16);CHECK(find_entry(m,sizeof m,&at)==0);          /* not aligned */
 RESET();memcpy(m+64,entry_have,16);m[77]^=1;CHECK(find_entry(m,sizeof m,&at)==0); /* other SID */
 RESET();memcpy(m+64,entry_want,16);CHECK(find_entry(m,sizeof m,&at)==0);          /* already patched */
 /* The new entry is type 65, S-1-16-0. Only the type and the last SID number differ. */
 CHECK(entry_want[0]==65&&entry_have[0]==69&&entry_want[13]==0&&entry_have[13]==0x40);
 {int i,d=0;for(i=0;i<16;i++)d+=entry_have[i]!=entry_want[i];CHECK(d==2);}
 return failed;}
