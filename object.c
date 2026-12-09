
#include "lolang.h"

static LoLBool lol_section_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    return lol_buffer_append( pBuf, pData, qwSize );
}

static LoLBool lol_section_constants_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    LoLObjConstant *pConst;
    
    qwSize = sizeof( LoLObjConstant );
    pConst = *(LoLObjConstant **) pData;

    if ( !lol_buffer_append(pBuf, (LoLBytes) pConst, qwSize) )
        return LOL_FALSE;
    
    if ( !lol_buffer_append(pBuf, (LoLBytes)((LoLQWord) pConst + qwSize), pConst->dwLen) )
        return LOL_FALSE;

    ( *qwpSize ) += pConst->dwLen;
    return LOL_TRUE;
}

static LoLBool lol_section_strings_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    LoLQWord qwDataLen;

    pData = *(LoLStr *) pData;
    qwDataLen = strlen( (LoLStr) pData ) + 1;
    if ( !lol_buffer_append(pBuf, pData, qwDataLen) )
        return LOL_FALSE;
    
    ( *qwpSize ) += qwDataLen;
    return LOL_TRUE;
}

static LoLBool lol_code_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    const LoLObjInst *pInst;
    LoLByte inst[LOL_BYTECODE_INSTRUCTION_SIZE];
    //*inst = *pData;
    //*( (LoLDWord *) (inst + 1) ) = *(LoLDWord *)( pData + sizeof(LoLDWord) * 1 );
    //*( (LoLDWord *) (inst + 5) ) = *(LoLDWord *)( pData + sizeof(LoLDWord) * 2 );
    pInst = (const LoLObjInst *) pData;
    inst[ LOL_ZERO ] = pInst->code;
    lol_write_u32_le( inst + 1, pInst->dwOperandA );
    lol_write_u32_le( inst + 5, pInst->dwOperandB );
    return lol_buffer_append( pBuf, inst, LOL_BYTECODE_INSTRUCTION_SIZE );
}

LoLBuffer *lol_object_build(LoLCompiler *pCompiler) {
    LoLBuffer *pObject = LOL_NULL;
    LoLObjHeaders *pHeaders = LOL_NULL;
    LoLObjHeaders headers = { LOL_ZERO };
    LoLDWord dwSections = LOL_ZERO;
    LoLObjectSectionDirectory vDirs[LOL_OBJECT_SECTIONS_COUNT_MAX] = { LOL_ZERO };
    
    if ( pObject = lol_buffer_new(sizeof(LoLObjHeaders)) ) {
        if ( !lol_buffer_append(pObject, (LoLBytes) &headers, sizeof(LoLObjHeaders)) )
            goto OBJECT_BUILD_FAIL;

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pStrings, 
            lol_section_strings_append, 
            LOL_ZERO, 
            vDirs,
            dwSections,
            LOL_SECTION_STRINGS, 
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pConstants, 
            lol_section_constants_append, 
            sizeof(LoLObjConstant), 
            vDirs,
            dwSections,
            LOL_SECTION_CONSTANTS, 
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pFunctions, 
            lol_section_append, 
            sizeof(LoLObjFunc), 
            vDirs,
            dwSections,
            LOL_SECTION_FUNCTIONS, 
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pGlobals, 
            lol_section_append, 
            sizeof(LoLObjGlob), 
            vDirs,
            dwSections, 
            LOL_SECTION_GLOBALS,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pClasses, 
            lol_section_append, 
            sizeof(LoLObjClass), 
            vDirs,
            dwSections, 
            LOL_SECTION_CLASSES,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pClassFields, 
            lol_section_append, 
            sizeof(LoLObjClassField), 
            vDirs,
            dwSections, 
            LOL_SECTION_CLASS_FIELDS,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pClassMethods, 
            lol_section_append, 
            sizeof(LoLObjClassMethod), 
            vDirs,
            dwSections, 
            LOL_SECTION_CLASS_METHODS,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pClassBases, 
            lol_section_append, 
            sizeof(LoLObjClassBase), 
            vDirs,
            dwSections, 
            LOL_SECTION_CLASS_BASES,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pInterfaces, 
            lol_section_append, 
            sizeof(LoLObjInterface), 
            vDirs,
            dwSections, 
            LOL_SECTION_INTERFACES,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pInterfaceMethods, 
            lol_section_append, 
            sizeof(LoLObjInterfaceMethod), 
            vDirs,
            dwSections,
            LOL_SECTION_INTERFACE_METHODS, 
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pClassInterfaces, 
            lol_section_append, 
            sizeof(LoLObjClassInterface), 
            vDirs,
            dwSections, 
            LOL_SECTION_CLASS_INTERFACES,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pImports, 
            lol_section_append, 
            sizeof(LoLObjImport), 
            vDirs,
            dwSections, 
            LOL_SECTION_IMPORTS,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pExports, 
            lol_section_append, 
            sizeof(LoLObjExport), 
            vDirs,
            dwSections, 
            LOL_SECTION_EXPORTS,
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pSymbols, 
            lol_section_append, 
            sizeof(LoLObjSym), 
            vDirs,
            dwSections,
            LOL_SECTION_SYMBOLS, 
            OBJECT_BUILD_FAIL
        );

        LOL_OBJECT_SECTION_EMIT(
            pObject, pCompiler->pCode, 
            lol_code_append, 
            LOL_BYTECODE_INSTRUCTION_SIZE, 
            vDirs,
            dwSections,
            LOL_SECTION_CODE, 
            OBJECT_BUILD_FAIL
        );

        /* Fix sections' offsets */
        for ( unsigned i = 0; i < dwSections; i++ )
            vDirs[ i ].dwOff += dwSections * sizeof(LoLObjectSectionDirectory);

        if ( !lol_buffer_appendat(pObject, (LoLBytes) vDirs, dwSections * sizeof(LoLObjectSectionDirectory), sizeof(LoLObjHeaders)) )
            goto OBJECT_BUILD_FAIL;

        /* Set headers values */
        pHeaders = (LoLObjHeaders *) pObject->p;
        pHeaders->dwMagic = LOL_OBJECT_MAGIC;
        pHeaders->wMajorVersion = LOL_OBJECT_MAJOR_VERSION;
        pHeaders->wMinorVesion = LOL_OBJECT_MINOR_VERSION;
        pHeaders->dwHdrSize = sizeof(LoLObjHeaders) + dwSections * sizeof(LoLObjectSectionDirectory);
        pHeaders->qwObjSize = lol_buffer_size( pObject );
        pHeaders->dwNumberOfSections = dwSections;
        pHeaders->dwEntryModuleIdx = LOL_ZERO;
        pHeaders->dwTargetedVmVersion = LOL_OBJECT_VM_VERSION;
        pHeaders->dwTargetedIsaVersion = LOL_BYTECODE_ISA_VERSION;
        pHeaders->dwFlags = (LoLDWord) pCompiler->flags;
    }

    return pObject;

OBJECT_BUILD_FAIL:
    if ( pObject )
        lol_buffer_done( &pObject );

    return LOL_NULL;
}

LoLBool lol_object_check(LoLBuffer *pObjCode) {
    LoLQWord qwPtr;
    LoLDWord dwValueA;
    LoLDWord dwValueB;
    LoLDWord dwValueC;
    LoLDWord dwValueD;

    qwPtr = (LoLQWord) pObjCode->p;

    if ( lol_read_u32_le((LoLBytes) qwPtr) != LOL_OBJECT_MAGIC )
        return LOL_FALSE;

    dwValueA = ( (LoLObjHeaders *) qwPtr )->dwNumberOfSections;

    if (
        lol_buffer_size( pObjCode ) != ( (LoLObjHeaders *) qwPtr )->qwObjSize ||
        dwValueA > LOL_OBJECT_SECTIONS_COUNT_MAX ||
        ( (LoLObjHeaders *) qwPtr )->dwHdrSize != sizeof(LoLObjHeaders) + dwValueA * sizeof(LoLObjectSectionDirectory)
    )
        return LOL_FALSE;

    dwValueC = LOL_ZERO;
    dwValueB = ( (LoLObjHeaders *) qwPtr )->dwHdrSize;
    qwPtr += sizeof( LoLObjHeaders );

    while ( dwValueA-- ) {
        if ( ((LoLObjectSectionDirectory *) qwPtr)->dwType > (LoLQWord) LOL_SECTION_CODE )
            return LOL_FALSE;

        if ( dwValueB != ((LoLObjectSectionDirectory *) qwPtr)->dwOff || dwValueB > lol_buffer_size(pObjCode) )
            return LOL_FALSE;

        if ( ((LoLObjectSectionDirectory *) qwPtr)->dwType == (LoLQWord) LOL_SECTION_CODE ) {
            dwValueC = ( (LoLObjectSectionDirectory *) qwPtr )->dwOff;
            dwValueD = ( (LoLObjectSectionDirectory *) qwPtr )->dwNumberOfRecords;
        }

        dwValueB += (LoLDWord)( (LoLObjectSectionDirectory *) qwPtr )->qwSize;
        qwPtr += sizeof( LoLObjectSectionDirectory );
    }

    if ( dwValueC ) {
        qwPtr = (LoLQWord) pObjCode->p + dwValueC;

        while ( dwValueD-- ) {
            if ( *((LoLByte *) qwPtr) > (LoLByte) LOL_OP_DUP2 )
                return LOL_FALSE;

            qwPtr += LOL_BYTECODE_INSTRUCTION_SIZE;
        }
    }

    return LOL_TRUE;
}

static LoLVoid lol_object_print_table(LoLPtr pArr, LoLDWord dwCount, LoLVoid (*print_table)(LoLPtr pArr, LoLDWord c, LoLDWord *p, LoLDWord n), LoLDWord dwParams, ...) {
    va_list args;
    LoLStr s;
    LoLDWord dwAligns[16];

    if ( dwParams > 16 )
        return;

    va_start( args, dwParams );
    
    for ( unsigned i = 0; i < dwParams; i++ ) {
        s = va_arg( args, LoLStr );
        dwAligns[ i ] = strlen( s ) * 2;

        printf( "%-*s%s", dwAligns[i], s, i+1 < dwParams ? " " : "\n" );
    }

    va_end( args );

    for ( unsigned i = 0; i < dwParams; i++ ) {
        for ( unsigned j = 0; j < dwAligns[i]; j++ )
            putchar( '-' );
        
        putchar( i+1 < dwParams ? ' ' : '\n' );
    }

    if ( pArr && print_table ) {
        print_table( pArr, dwCount, dwAligns, dwParams );
        putchar( '\n' );
    }
}

static LoLVoid lol_object_print_directories(LoLPtr pDirs, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLQWord qwPtr;

    if ( n < 5 )
        return;

    qwPtr = (LoLQWord) pDirs;
    
    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*u %-*u %-*llu\n",
            p[0], ( (LoLObjectSectionDirectory *) qwPtr )->dwType,
            p[1], ( (LoLObjectSectionDirectory *) qwPtr )->dwOff,
            p[2], ( (LoLObjectSectionDirectory *) qwPtr )->dwNumberOfRecords,
            p[3], ( (LoLObjectSectionDirectory *) qwPtr )->dwRecordSize,
            p[4], ( (LoLObjectSectionDirectory *) qwPtr )->qwSize
        );

        qwPtr += sizeof( LoLObjectSectionDirectory );
    }
}

static LoLVoid lol_object_print_strings(LoLPtr pStrings, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLStr s;
    LoLDWord dwOff;
    LoLDWord dwLen;

    if ( n < 3 )
        return;

    s = (LoLStr) pStrings;
    dwOff = 0;

    while ( dwCount-- ) {
        dwLen = strlen( s + dwOff ) + 1;
        printf( "0x%-*x %-*u %-*s\n", p[0], dwOff, p[1], dwLen, p[2], s + dwOff );
        dwOff += dwLen;
    }
}

static LoLVoid lol_object_print_constants(LoLPtr pConstants, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {

    LoLQWord qwPtr;

    if ( n < 3 )
        return;

    qwPtr = (LoLQWord) pConstants;

    while ( dwCount-- ) {
        
        switch ( (LoLConstantType)((LoLObjConstant *) qwPtr)->dwType )
        {
        case LOL_CONST_INT:
            printf( "%-*s %-*u %-*llu\n", p[0], "Integer", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], *(LoLQWord *)((LoLObjConstant *) qwPtr)->payload );
            break;
        case LOL_CONST_FLOAT:
            printf( "%-*s %-*u %-*2f\n", p[0], "Float", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], *(LoLFloat *)((LoLObjConstant *) qwPtr)->payload );
            break;
        case LOL_CONST_STRING:
            printf( "%-*s %-*u %-*s\n", p[0], "String", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], (LoLStr)((LoLObjConstant *) qwPtr)->payload );
            break;
        case LOL_CONST_NOTHING:
            printf( "%-*s %-*u\n", p[0], "Nothing", p[1], ((LoLObjConstant *) qwPtr)->dwLen );
            break;
        case LOL_CONST_BOOL:
            printf( "%-*s %-*u %-*s\n", p[0], "Bool", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], *(LoLBool *)((LoLObjConstant *) qwPtr)->payload ? "True" : "False" );
            break;
        case LOL_CONST_LIST:
            printf( "%-*s %-*u %-*s\n", p[0], "List", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], "[...]" );
            break;
        case LOL_CONST_MAP:
            printf( "%-*s %-*u %-*s\n", p[0], "Map", p[1], ((LoLObjConstant *) qwPtr)->dwLen, p[2], "{...}" );
            break;
        
        default:
            break;
        }

        qwPtr += sizeof( LoLObjConstant ) + ( (LoLObjConstant *) qwPtr )->dwLen;
    }
}

static LoLVoid lol_object_print_functions(LoLPtr pFunctions, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjFunc *pFunc;

    if ( n < 9 )
        return;

    pFunc = pFunctions;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x 0x%-*x %-*u %-*u %-*u 0x%-*x 0x%-*x %-*u\n",
            p[0], pFunc->dwSymIdx,
            p[1], pFunc->dwNameOff,
            p[2], pFunc->dwCodeOff,
            p[3], pFunc->dwCodeSize,
            p[4], pFunc->wArity,
            p[5], pFunc->wLocalCount,
            p[6], pFunc->dwFlags,
            p[7], pFunc->dwFirstParam,
            p[8], pFunc->dwParameterCount
        );

        pFunc++;
    }
}

static LoLVoid lol_object_print_globals(LoLPtr pGlobals, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjGlob *pGlob;

    if ( n < 4 )
        return;

    pGlob = (LoLObjGlob *) pGlobals;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*u %-*u\n",
            p[0], pGlob->dwIdx,
            p[1], pGlob->dwNameOff,
            p[2], pGlob->dwTypeIdx,
            p[3], pGlob->dwInitializerIdx
        );

        pGlob++;
    }
}

static LoLCStr lol_object_sym_name(LoLSymbolType type)
{
    switch ( type ) {
        case LOL_SYMBOL_GLOBAL:    return "GLOBAL";
        case LOL_SYMBOL_LOCAL:     return "LOCAL";
        case LOL_SYMBOL_PARAMETER: return "PARAMETER";
        case LOL_SYMBOL_FUNCTION:  return "FUNCTION";
        case LOL_SYMBOL_CLASS:     return "CLASS";
        case LOL_SYMBOL_INTERFACE: return "INTERFACE";
        case LOL_SYMBOL_CONSTANT:  return "CONSTANT";
        case LOL_SYMBOL_MODULE:    return "MODULE";
        case LOL_SYMBOL_UNKNOWN:
        default:                   return "UNKNOWN";
    }
}

static LoLVoid lol_object_print_imports(LoLPtr pImports, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjImport *pImp;

    if ( n < 4 )
        return;

    pImp = (LoLObjImport *) pImports;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*s 0x%-*x\n",
            p[0], pImp->dwSymIdx,
            p[1], pImp->dwNameOff,
            p[2], lol_object_sym_name( (LoLSymbolType) pImp->dwType ),
            p[3], pImp->dwFlags
        );

        pImp++;
    }
}

static LoLVoid lol_object_print_exports(LoLPtr pExports, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjExport *pExp;

    if ( n < 4 )
        return;

    pExp = (LoLObjExport *) pExports;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*s 0x%-*x\n",
            p[0], pExp->dwSymIdx,
            p[1], pExp->dwNameOff,
            p[2], lol_object_sym_name( (LoLSymbolType) pExp->dwType ),
            p[3], pExp->wVisibility
        );

        pExp++;
    }
}

static LoLVoid lol_object_print_symbols(LoLPtr pSymbols, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjSym *pSym;

    if ( n < 7 )
        return;

    pSym = (LoLObjSym *) pSymbols;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*s 0x%-*x 0x%-*x %-*u %-*u\n",
            p[0], pSym->dwIdx,
            p[1], pSym->dwNameOff,
            p[2], lol_object_sym_name( (LoLSymbolType) pSym->wKind ),
            p[3], pSym->wVisibility,
            p[4], pSym->dwFlags,
            p[5], pSym->dwDefIdx,
            p[6], pSym->dwModuleIdx
        );

        pSym++;
    }
}

static LoLVoid lol_object_print_code(LoLPtr pCode, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLQWord qwCodePtr;

    if ( n < 2 )
        return;

    qwCodePtr = (LoLQWord) pCode;

    while ( dwCount-- ) {
        printf(
            "0x%08x   %-12s 0x%08x, 0x%08x\n",
            (LoLDWord)( qwCodePtr - (LoLQWord) pCode ),
            lol_opcode_name( (LoLOpcode) *(LoLByte *)qwCodePtr ),
            lol_read_u32_le( (LoLBytes)(qwCodePtr + 1) ),
            lol_read_u32_le( (LoLBytes)(qwCodePtr + 5) )
        );

        qwCodePtr += LOL_BYTECODE_INSTRUCTION_SIZE;
    }
}

LoLVoid lol_object_print(LoLBuffer *pObjCode) {
    LoLQWord qwPtr;
    LoLDWord dwValA;

    qwPtr = (LoLQWord) pObjCode->p;

    puts( "------------------------------------------------------------------------" );
    printf( "SIGNATURE          : %4s\n", (LoLStr) qwPtr );
    printf( "OBJECT SIZE        : %ldB\n", ((LoLObjHeaders *) qwPtr)->qwObjSize );
    printf( "ENTRY MODULE INDEX : %d\n", ((LoLObjHeaders *) qwPtr)->dwEntryModuleIdx );
    printf( "HEADER SIZE        : %d\n", ((LoLObjHeaders *) qwPtr)->dwHdrSize );
    printf( "NUMBER OF SECTIONS : %d\n", ((LoLObjHeaders *) qwPtr)->dwNumberOfSections );
    printf( "FLAGS              : 0x%x\n", ((LoLObjHeaders *) qwPtr)->dwFlags );
    puts( "------------------------------------------------------------------------" );

    // printf(
    //     "%-10s %-12s %-20s %-16s %-16s\n",
    //     "Type",
    //     "Offset",
    //     "NumRecords",
    //     "RecordSize",
    //     "Size"
    // );

    // printf(
    //     "---------- ------------ -------------------- "
    //     "---------------- ----------------\n"
    // );

    // while ( dwValA-- ) {
    //     printf(
    //         "%-10u 0x%-12x %-20u %-16u %-16llu\n",
    //         ( (LoLObjectSectionDirectory *) qwPtr )->dwType,
    //         ( (LoLObjectSectionDirectory *) qwPtr )->dwOff,
    //         ( (LoLObjectSectionDirectory *) qwPtr )->dwNumberOfRecords,
    //         ( (LoLObjectSectionDirectory *) qwPtr )->dwRecordSize,
    //         ( (LoLObjectSectionDirectory *) qwPtr )->qwSize
    //     );

    //     qwPtr += sizeof( LoLObjectSectionDirectory );
    // }

    dwValA = ((LoLObjHeaders *) qwPtr)->dwNumberOfSections;
    qwPtr += sizeof( LoLObjHeaders );
    lol_object_print_table(
        (LoLPtr) qwPtr, dwValA, lol_object_print_directories, 
        5, "Type", "Offset", "NumRecords", "RecordSize", "Size"
    );
    puts( "------------------------------------------------------------------------\n\n" );

    while ( dwValA-- ) {
        switch ( (LoLObjectSectionType) ((LoLObjectSectionDirectory *) qwPtr)->dwType ) {
        case LOL_SECTION_STRINGS:
            puts( ".STRINGS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_strings, 
                3, "Offset", "Length", "String"
            );
            break;

        case LOL_SECTION_CONSTANTS:
            puts( ".CONSTANTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_constants, 
                3, "Type", "Length", "Payload"
            );
            break;

        case LOL_SECTION_FUNCTIONS:
            puts( ".FUNCTIONS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_functions, 
                9, "SymIdx", "NameOff", "CodeOff", "CodeSize", "Arity", "LocalCount", "Flags", "FirstParam", "ParameterCount"
            );
            break;

        case LOL_SECTION_GLOBALS:
            puts( ".GLOBALS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_globals,
                4, "SymIdx", "NameOff", "Type", "InitializerIdx" 
            );
            break;

        case LOL_SECTION_CLASSES:
        case LOL_SECTION_CLASS_FIELDS:
        case LOL_SECTION_CLASS_METHODS:
        case LOL_SECTION_CLASS_BASES:
        case LOL_SECTION_INTERFACES:
        case LOL_SECTION_INTERFACE_METHODS:
        case LOL_SECTION_CLASS_INTERFACES:
            puts( "OOP IS NOT CURRENTLY SUPPORTED!" );
            break;

        case LOL_SECTION_IMPORTS:
            puts( ".IMPORTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_imports,
                4, "SymIdx", "NameOff", "SymbolType", "Flags" 
            );
            break;

        case LOL_SECTION_EXPORTS:
            puts( ".EXPORTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_exports,
                4, "SymIdx", "NameOff", "SymbolType", "Visibility" 
            );
            break;

        case LOL_SECTION_SYMBOLS:
            puts( ".SYMBOLS" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_symbols,
                7, "SymIdx", "NameOff", "Type    ", "Visibility", "Flags", "DefIdx", "ModuleIdx" 
            );
            break;

        case LOL_SECTION_CODE:
            puts( ".CODE" );
            lol_object_print_table(
                (LoLPtr) ((LoLQWord) pObjCode->p + ((LoLObjectSectionDirectory *) qwPtr)->dwOff), ((LoLObjectSectionDirectory *) qwPtr)->dwNumberOfRecords, lol_object_print_code,
                2, "Offset", "Instruction       " 
            );
            break;
        }

        putchar( '\n' );
        qwPtr += sizeof( LoLObjectSectionDirectory );
    }
    
}