#ifndef _LOLANG
#define _LOLANG

#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <errno.h>

#define LOL_ZERO ( 0 )
#define LOL_NULL ( NULL )
#define LOL_TRUE ( true )
#define LOL_FALSE ( false )
#define LOL_SUCCESS ( EXIT_SUCCESS )
#define LOL_FAILURE ( EXIT_FAILURE ) 

typedef unsigned int LoLUInt;
typedef int LoLInt;
typedef unsigned char LoLUChr;
typedef char LoLChr;
typedef LoLChr* LoLStr;
typedef const LoLStr LoLCStr;
typedef bool LoLBool;
typedef uint8_t LoLByte;
typedef int16_t LoLSWord;
typedef uint16_t LoLWord;
typedef uint32_t LoLDWord;
typedef int64_t LoLSQWord;
typedef uint64_t LoLQWord; 
typedef uintptr_t LoLAddr;
typedef LoLByte* LoLBytes;
typedef LoLStr* LoLStrArr;
typedef long LoLong;
typedef unsigned long LoLULong;
typedef double LoLFloat;
typedef void LoLVoid;
typedef LoLVoid* LoLPtr;
typedef LoLPtr LoLValue;



#include "llist.h"
#include "lstack.h"
#include "tree.h"
#include "scanner.h"
#include "parser.h"
#include "expr.h"
#include "bytecode.h"

#include "utils.h"

#include "compiler.h"
#include "object.h"

#endif