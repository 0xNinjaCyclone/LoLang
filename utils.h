#ifndef _LOLUTILS
#define _LOLUTILS

#include "lolang.h"

typedef struct {
    LoLBytes p;
    LoLQWord s;
    LoLQWord c;
} LoLBuffer;

LoLBytes lol_readfile(LoLCStr szFName, LoLQWord *pqwSize);
LoLCStr lol_op_name(LoLOpKind op);
LoLCStr lol_opcode_name(LoLOpcode code);
LoLStr lol_strdup(LoLStr sSrc, LoLQWord qwSize);
LoLBytes lol_memdup(LoLBytes pSrc, LoLQWord qwSize);
LoLDWord lol_read_u32_le(const LoLBytes p);
LoLVoid lol_write_u32_le(LoLBytes p, LoLDWord dwValue);
LoLByte lol_hex_value(LoLChr c);

LoLBuffer *lol_buffer_new(LoLQWord qwInitialCapacity);
LoLBool lol_buffer_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize);
LoLBool lol_buffer_appendat(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord qwIdx);
LoLBuffer *lol_buffer_dup(LoLBuffer *pBuf);
LoLQWord lol_buffer_size(LoLBuffer *pBuf);
LoLVoid lol_buffer_done(LoLBuffer **ppBuf);

#endif