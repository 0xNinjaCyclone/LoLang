#ifndef LOL_OBJECT_H
#define LOL_OBJECT_H


#include "lolang.h"

/*
 * Object File Layout
 *
 * HEADERS
 * STRINGS
 * CONSTANTS
 * FUNCTIONS
 * GLOBALS
 * CLASSES
 * CLASS_FIELDS
 * CLASS_METHODS
 * CLASS_BASES
 * INTERFACES
 * INTERFACE_METHODS
 * CLASS_INTERFACES
 * IMPORTS
 * EXPORTS
 * SYMBOLS
 * MODULES
 * CODE
 */

 #define LOL_OBJECT_MAGIC 0x424C4F4Cu /* "LOLB" in little-endian bytes */
#define LOL_OBJECT_MAJOR_VERSION 1u
#define LOL_OBJECT_MINOR_VERSION 0u
#define LOL_OBJECT_VM_VERSION 1u
#define LOL_OBJECT_NO_INDEX UINT32_MAX
#define LOL_OBJECT_SECTIONS_COUNT_MAX 16u

#define LOL_OBJECT_ALIGNMENT 8u

#define LOL_OBJECT_ALIGN_UP(value, alignment) \
    ( ((value) + ((alignment) - 1)) & ~((alignment) - 1) )

#define LOL_OBJECT_SECTION_EMIT(pBuf, pList, fnAppend, dwSize, vDirs, dwCount, sec_type, lblOnFail) \
    if ( !llist_empty(pList) ) { \
        if ( !lol_object_pad(pBuf, LOL_OBJECT_ALIGN_UP(lol_buffer_size(pBuf), LOL_OBJECT_ALIGNMENT) - lol_buffer_size(pBuf)) ) { \
            goto lblOnFail; \
        } \
        vDirs[ dwCount ].dwType = (LoLDWord) sec_type; \
        vDirs[ dwCount ].dwOff = (LoLDWord) lol_buffer_size( pBuf ); \
        vDirs[ dwCount ].dwNumberOfRecords = (LoLDWord) llist_size( pList ); \
        vDirs[ dwCount ].dwRecordSize = dwSize; \
        vDirs[ dwCount ].qwSize = vDirs[ dwCount ].dwRecordSize * vDirs[ dwCount ].dwNumberOfRecords; \
        for ( LoLDWord dwIdx = LOL_ZERO; dwIdx < llist_size(pList); dwIdx++ ) \
            if ( !fnAppend(pBuf, (LoLBytes) llist_getitemAt(pList, dwIdx), dwSize, &vDirs[ dwCount ].qwSize) ) \
                goto lblOnFail; \
        dwCount++; \
    }

#define LOL_OBJECT_CHECK_RANGE(off, len, size) \
    ( (LoLBool)( ((LoLQWord) off) <= ((LoLQWord) size) && ((LoLQWord) len) <= ((LoLQWord) size) - ((LoLQWord) off) ) )

#define LOL_OBJECT_CHECK_ALIGN(value) \
    ( ((LoLQWord) value) <= UINT64_MAX - (LOL_OBJECT_ALIGNMENT - 1) )

#define LOL_FUNC_FLAG_DEFINED   0x00000001u
#define LOL_FUNC_FLAG_METHOD    0x00000002u
#define LOL_FUNC_FLAG_STATIC    0x00000004u
#define LOL_FUNC_FLAG_ABSTRACT  0x00000008u
#define LOL_FUNC_FLAG_NATIVE    0x00000010u
#define LOL_FUNC_FLAG_VARIADIC  0x00000020u
#define LOL_FUNC_FLAG_EXTERNAL  0x00000040u

#define LOL_CLASS_FLAG_DEFINED      0x00000001u
#define LOL_CLASS_FLAG_ABSTRACT     0x00000002u
#define LOL_INTERFACE_FLAG_DEFINED  0x00000001u

typedef struct {
    LoLDWord dwType;
    LoLDWord dwOff;
    LoLDWord dwNumberOfRecords;
    LoLDWord dwRecordSize;
    LoLQWord qwSize;
} LoLObjectSectionDirectory;

typedef struct {
    LoLDWord dwMagic;
    LoLWord wMajorVersion;
    LoLWord wMinorVesion;
    LoLDWord dwHdrSize;
    LoLQWord qwObjSize;
    LoLDWord dwNumberOfSections;
    LoLDWord dwEntryModuleIdx;
    LoLDWord dwTargetedVmVersion;
    LoLDWord dwTargetedIsaVersion; 
    LoLDWord dwFlags;
    LoLObjectSectionDirectory vDir[];  
} LoLObjHeaders;

typedef enum {
    LOL_CONST_INT = 1,
    LOL_CONST_FLOAT,
    LOL_CONST_STRING,
    LOL_CONST_BYTES,
    LOL_CONST_NOTHING,
    LOL_CONST_BOOL,
    LOL_CONST_LIST,
    LOL_CONST_MAP
} LoLConstantType;

typedef enum {
    LOL_SYMBOL_UNKNOWN = 0,

    LOL_SYMBOL_GLOBAL,
    LOL_SYMBOL_LOCAL,
    LOL_SYMBOL_PARAMETER,

    LOL_SYMBOL_FUNCTION,

    LOL_SYMBOL_CLASS,
    LOL_SYMBOL_INTERFACE,

    LOL_SYMBOL_CONSTANT,
    LOL_SYMBOL_MODULE,

    LOL_SYMBOL_TYPE_COUNT
} LoLSymbolType;

typedef enum {
    LOL_SECTION_STRINGS = 1,
    LOL_SECTION_CONSTANTS,
    LOL_SECTION_FUNCTIONS,
    LOL_SECTION_GLOBALS,
    LOL_SECTION_CLASSES,
    LOL_SECTION_CLASS_FIELDS,
    LOL_SECTION_CLASS_METHODS,
    LOL_SECTION_CLASS_BASES,
    LOL_SECTION_INTERFACES,
    LOL_SECTION_INTERFACE_METHODS,
    LOL_SECTION_CLASS_INTERFACES,
    LOL_SECTION_IMPORTS,
    LOL_SECTION_EXPORTS,
    LOL_SECTION_SYMBOLS,
    LOL_SECTION_MODULES,
    LOL_SECTION_CODE
} LoLObjectSectionType;

typedef struct {
    LoLDWord dwType; /* It's a LoLConstantType, but we forced to use an explicit fixed-width for some considerations. */
    LoLDWord dwLen;
    LoLByte payload[];
} LoLObjConstant;

typedef struct {
    LoLDWord dwCount;
    LoLDWord vItems[];
} LoLObjList;

typedef struct {
    LoLDWord dwKeyOff;
    LoLDWord dwValOff;
} LoLObjMapPair;

typedef struct {
    LoLDWord dwCount;
    LoLDWord vPairs[];
} LoLObjMap;

typedef struct {
    LoLDWord dwSymIdx;
    LoLDWord dwNameOff;

    LoLDWord dwCodeOff;
    LoLDWord dwCodeSize;

    LoLWord wArity;
    LoLWord wLocalCount;

    LoLDWord dwFlags;
    LoLDWord dwFirstParam;
    LoLDWord dwParameterCount;
} LoLObjFunc;

typedef struct {
    LoLDWord dwIdx;
    LoLDWord dwNameOff;
    LoLWord wKind;
    LoLWord wVisibility;
    LoLDWord dwFlags;
    LoLDWord dwDefIdx;
    LoLDWord dwModuleIdx;
} LoLObjSym;

typedef struct {
    LoLDWord dwIdx;
    LoLDWord dwNameOff;
    LoLDWord dwTypeIdx;
    LoLDWord dwInitializerIdx;
} LoLObjGlob;

typedef struct {
    LoLDWord dwSymIdx;
    LoLDWord dwNameOff;
    LoLDWord dwType; /* LoLSymbolType */
    LoLDWord dwFlags;
} LoLObjImport;

typedef struct {
    LoLDWord dwSymIdx;
    LoLDWord dwNameOff;
    LoLDWord dwType; /* LoLSymbolType */
    LoLWord wVisibility;
} LoLObjExport;

typedef struct {
    LoLDWord dwSymIdx;
    LoLDWord dwNameOff;
    LoLDWord dwModuleIdx;
    LoLDWord dwFlags;

    LoLDWord dwFirstField;
    LoLDWord dwNumberOfFields;

    LoLDWord dwFirstMethod;
    LoLDWord dwNumberOfMethods;

    LoLDWord dwFirstBase;
    LoLDWord dwNumberOfBases;

    LoLDWord dwFirstInterface;
    LoLDWord dwNumberOfInterfaces;
} LoLObjClass;

typedef struct {
    LoLDWord dwOwnerClassIdx;
    LoLDWord dwNameOff;
    LoLDWord dwFlags;

    LoLDWord dwTypeIdx;
    LoLDWord dwInitializerIdx;
} LoLObjClassField;

typedef struct {
    LoLDWord dwOwnerClassIdx;
    LoLDWord dwNameOff;
    LoLDWord dwFuncIdx;
    LoLDWord dwFlags;
} LoLObjClassMethod;

typedef struct {
    LoLDWord dwClassIdx;
} LoLObjClassBase;

typedef struct {
    LoLDWord dwSymIdx;
    LoLDWord dwNameOff;
    LoLDWord dwFlags;

    LoLDWord dwFirstMethod;
    LoLDWord dwNumberOfMethods;
} LoLObjInterface;

typedef struct {
    LoLDWord dwNameOff;
    LoLDWord dwFlags;
    LoLWord wParameterCount;
} LoLObjInterfaceMethod;

typedef struct {
    LoLDWord dwInterfaceIdx;
} LoLObjClassInterface;

typedef struct {
    LoLDWord dwIdx;
    LoLDWord dwNameOff;
    LoLDWord dwFlags;
} LoLObjModule;

typedef struct { /* We use non-fixed width here; since the instructions will be explicitly serizialized into the object, so who care! */
    LoLOpcode code;
    LoLDWord dwOperandA;
    LoLDWord dwOperandB;
} LoLObjInst;

LoLBuffer *lol_object_build(LoLCompiler *pCompiler);
LoLBool lol_object_check(LoLBuffer *pObjCode);
LoLVoid lol_object_print(LoLBuffer *pObjCode);

#endif