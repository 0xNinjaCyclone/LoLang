
#include "lolang.h"

static inline LoLBool lol_object_pad(LoLBuffer *pBuf, LoLQWord qwPad)
{
    LoLByte zeros[LOL_OBJECT_ALIGNMENT] = { 0 };
    if ( qwPad > LOL_OBJECT_ALIGNMENT )
        return LOL_FALSE;
    return ( qwPad ) ? lol_buffer_append( pBuf, zeros, qwPad ) : LOL_TRUE;
}

static LoLBool lol_section_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    return lol_buffer_append( pBuf, pData, qwSize );
}

static LoLBool lol_section_constants_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord *qwpSize) {
    LoLObjConstant *pConst;
    LoLQWord qwPad;
    
    qwSize = sizeof( LoLObjConstant );
    pConst = *(LoLObjConstant **) pData;

    if ( !lol_buffer_append(pBuf, (LoLBytes) pConst, qwSize) )
        return LOL_FALSE;
    
    if ( !lol_buffer_append(pBuf, (LoLBytes) pConst->payload, pConst->dwLen) )
        return LOL_FALSE;


    /* Record Size */
    qwSize += pConst->dwLen;

    /* Align the next constant to 8 bytes. */
    qwPad = LOL_OBJECT_ALIGN_UP( qwSize, LOL_OBJECT_ALIGNMENT ) - qwSize;

    if ( !lol_object_pad(pBuf, qwPad) ) 
        return LOL_FALSE;

    ( *qwpSize ) += pConst->dwLen + qwPad;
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
            pObject, pCompiler->pModules, 
            lol_section_append, 
            sizeof(LoLObjModule), 
            vDirs,
            dwSections,
            LOL_SECTION_MODULES, 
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

static LoLDWord lol_object_section_record_size(LoLDWord dwType) {
    switch ( (LoLObjectSectionType) dwType ) {
    case LOL_SECTION_STRINGS:
        return LOL_ZERO;
    case LOL_SECTION_CONSTANTS:
        return sizeof( LoLObjConstant );
    case LOL_SECTION_FUNCTIONS:
        return sizeof( LoLObjFunc );
    case LOL_SECTION_GLOBALS:
        return sizeof( LoLObjGlob );
    case LOL_SECTION_CLASSES:
        return sizeof( LoLObjClass );
    case LOL_SECTION_CLASS_FIELDS:
        return sizeof( LoLObjClassField );
    case LOL_SECTION_CLASS_METHODS:
        return sizeof( LoLObjClassMethod );
    case LOL_SECTION_CLASS_BASES:
        return sizeof( LoLObjClassBase );
    case LOL_SECTION_INTERFACES:
        return sizeof( LoLObjInterface );
    case LOL_SECTION_INTERFACE_METHODS:
        return sizeof( LoLObjInterfaceMethod );
    case LOL_SECTION_CLASS_INTERFACES:
        return sizeof( LoLObjClassInterface );
    case LOL_SECTION_IMPORTS:
        return sizeof( LoLObjImport );
    case LOL_SECTION_EXPORTS:
        return sizeof( LoLObjExport );
    case LOL_SECTION_SYMBOLS:
        return sizeof( LoLObjSym );
    case LOL_SECTION_MODULES:
        return sizeof( LoLObjModule );
    case LOL_SECTION_CODE:
        return LOL_BYTECODE_INSTRUCTION_SIZE;
    default:
        return LOL_OBJECT_NO_INDEX;
    }
}

static LoLBool lol_object_check_strings(const LoLByte *pData, LoLQWord qwSize, LoLDWord dwCount) {
    LoLQWord qwPos;
    const LoLByte *pEnd;

    if ( !dwCount )
        return (LoLBool) ( qwSize == LOL_ZERO );

    if ( (LoLQWord) dwCount > qwSize )
        return LOL_FALSE;

    qwPos = LOL_ZERO;
    while ( dwCount-- ) {
        if ( qwPos >= qwSize )
            return LOL_FALSE;

        pEnd = (const LoLByte *) memchr( pData + qwPos, LOL_ZERO, (size_t)(qwSize - qwPos) );
        if ( !pEnd )
            return LOL_FALSE;

        qwPos = (LoLQWord)( pEnd - pData ) + 1;
    }

    return (LoLBool) ( qwPos == qwSize );
}


static LoLBool lol_object_check_constants(const LoLByte *pData, LoLQWord qwSize, LoLDWord dwCount) {
    LoLQWord qwPos;

    qwPos = LOL_ZERO;
    for ( LoLDWord i = LOL_ZERO; i < dwCount; i++ ) {
        LoLObjConstant constant;
        const LoLByte *pPayload;
        LoLQWord qwRecSize;

        if ( !LOL_OBJECT_CHECK_RANGE(qwPos, sizeof(LoLObjConstant), qwSize) )
            return LOL_FALSE;

        memcpy( &constant, pData + qwPos, sizeof(LoLObjConstant) );

        if (
            constant.dwType < (LoLDWord) LOL_CONST_INT ||
            constant.dwType > (LoLDWord) LOL_CONST_MAP
        )
            return LOL_FALSE;

        if ( !LOL_OBJECT_CHECK_RANGE(qwPos + sizeof(LoLObjConstant), constant.dwLen, qwSize) )
            return LOL_FALSE;

        pPayload = pData + qwPos + sizeof(LoLObjConstant);

        switch ( (LoLConstantType) constant.dwType ) {
        case LOL_CONST_INT:
            if ( constant.dwLen != sizeof(LoLQWord) )
                return LOL_FALSE;
            break;

        case LOL_CONST_FLOAT:
            if ( constant.dwLen != sizeof(LoLFloat) )
                return LOL_FALSE;
            break;

        case LOL_CONST_STRING:
            if ( !constant.dwLen || pPayload[constant.dwLen - 1] != 0 )
                return LOL_FALSE;
            break;

        case LOL_CONST_BYTES:
            break;

        case LOL_CONST_NOTHING:
            if ( constant.dwLen != LOL_ZERO )
                return LOL_FALSE;
            break;

        case LOL_CONST_BOOL:
            if ( constant.dwLen != sizeof(LoLBool) )
                return LOL_FALSE;
            break;

        case LOL_CONST_LIST: {
            LoLDWord dwItems;
            LoLQWord qwExpected;

            if ( constant.dwLen < sizeof(LoLObjList) )
                return LOL_FALSE;

            memcpy( &dwItems, pPayload, sizeof(dwItems) );
            qwExpected = sizeof(LoLObjList) + (LoLQWord) dwItems * sizeof(LoLDWord);
            if ( qwExpected != constant.dwLen )
                return LOL_FALSE;

            for ( LoLDWord j = LOL_ZERO; j < dwItems; j++ ) {
                LoLDWord dwItem;
                memcpy(
                    &dwItem,
                    pPayload + sizeof(LoLObjList) + (LoLQWord) j * sizeof(LoLDWord),
                    sizeof(dwItem)
                );

                if ( dwItem != LOL_OBJECT_NO_INDEX && dwItem >= dwCount )
                    return LOL_FALSE;
            }
            break;
        }

        case LOL_CONST_MAP: {
            LoLDWord dwPairs;
            LoLQWord qwExpected;

            if ( constant.dwLen < sizeof(LoLObjMap) )
                return LOL_FALSE;

            memcpy( &dwPairs, pPayload, sizeof(dwPairs) );
            qwExpected = sizeof(LoLObjMap) + (LoLQWord) dwPairs * sizeof(LoLObjMapPair);
            if ( qwExpected != constant.dwLen )
                return LOL_FALSE;

            for ( LoLDWord j = LOL_ZERO; j < dwPairs; j++ ) {
                LoLObjMapPair pair;
                memcpy(
                    &pair,
                    pPayload + sizeof(LoLObjMap) + (LoLQWord) j * sizeof(LoLObjMapPair),
                    sizeof(pair)
                );

                if (
                    ( pair.dwKeyOff != LOL_OBJECT_NO_INDEX && pair.dwKeyOff >= dwCount ) ||
                    ( pair.dwValOff != LOL_OBJECT_NO_INDEX && pair.dwValOff >= dwCount )
                )
                    return LOL_FALSE;
            }
            break;
        }

        default:
            return LOL_FALSE;
        }

        qwRecSize = sizeof(LoLObjConstant) + (LoLQWord) constant.dwLen;
        if (
            !LOL_OBJECT_CHECK_ALIGN( qwRecSize ) ||
            !LOL_OBJECT_CHECK_RANGE( qwPos, qwRecSize, qwSize )
        )
            return LOL_FALSE;

        qwPos += LOL_OBJECT_ALIGN_UP( qwRecSize, LOL_OBJECT_ALIGNMENT );
    }

    return (LoLBool) ( qwPos == qwSize );
}


LoLBool lol_object_check(LoLBuffer *pObjCode) {
    LoLAddr uiPtrAddr;
    LoLDWord dwValueA;
    LoLDWord dwValueB;
    LoLDWord dwValueC;
    LoLDWord dwValueD;
    LoLDWord dwValueE;
    LoLDWord dwValueF;

    if ( !pObjCode || !pObjCode->p || lol_buffer_size(pObjCode) < sizeof(LoLObjHeaders) )
        return LOL_FALSE;

    uiPtrAddr = (LoLAddr) pObjCode->p;

    if ( lol_read_u32_le((LoLBytes) uiPtrAddr) != LOL_OBJECT_MAGIC )
        return LOL_FALSE;

    dwValueA = ( (LoLObjHeaders *) uiPtrAddr )->dwNumberOfSections;

    if (
        lol_buffer_size( pObjCode ) != ( (LoLObjHeaders *) uiPtrAddr )->qwObjSize ||
        dwValueA > LOL_OBJECT_SECTIONS_COUNT_MAX ||
        ( (LoLObjHeaders *) uiPtrAddr )->dwHdrSize != sizeof(LoLObjHeaders) + dwValueA * sizeof(LoLObjectSectionDirectory) ||
        !LOL_OBJECT_CHECK_RANGE( LOL_ZERO, ((LoLObjHeaders *) uiPtrAddr)->dwHdrSize, lol_buffer_size(pObjCode) )
    )
        return LOL_FALSE;

    dwValueE = LOL_ZERO;
    dwValueC = LOL_ZERO;
    dwValueB = ( (LoLObjHeaders *) uiPtrAddr )->dwHdrSize;
    uiPtrAddr += sizeof( LoLObjHeaders );

    while ( dwValueA-- ) {
        if (
            ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType < (LoLDWord) LOL_SECTION_STRINGS ||
            ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType > (LoLDWord) LOL_SECTION_CODE 
        )
            return LOL_FALSE;

        dwValueF = 1u << ( ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType - 1 );
        if ( dwValueE & dwValueF )
            return LOL_FALSE;
        dwValueE |= dwValueF;

        if (
            lol_object_section_record_size( ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType ) != ((LoLObjectSectionDirectory *) uiPtrAddr)->dwRecordSize ||
            dwValueB != ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff || 
            !LOL_OBJECT_CHECK_RANGE( dwValueB, ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize, lol_buffer_size(pObjCode) )
        )
            return LOL_FALSE;

        if ( ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType == (LoLQWord) LOL_SECTION_CODE ) {
            dwValueC = ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwOff;
            dwValueD = ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwNumberOfRecords;
        }

        else if ( ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType == (LoLDWord) LOL_SECTION_STRINGS ) {
            if ( !lol_object_check_strings(
                pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff, 
                ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize, 
                ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords
            ) )
                return LOL_FALSE;
        }

        else if ( ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType == (LoLDWord) LOL_SECTION_CONSTANTS ) {
            if ( !lol_object_check_constants(
                pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff, 
                ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize, 
                ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords
            ) )
                return LOL_FALSE;
        }

        else if ( (LoLQWord) ((LoLObjectSectionDirectory *) uiPtrAddr)->dwRecordSize * ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords != ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize )
            return LOL_FALSE;

        if ( dwValueA ) { 
            if (
                !LOL_OBJECT_CHECK_ALIGN( ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize ) ||
                !LOL_OBJECT_CHECK_RANGE(
                    ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwOff,
                    LOL_OBJECT_ALIGN_UP( ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize, LOL_OBJECT_ALIGNMENT ),
                    lol_buffer_size( pObjCode )
                )
            )
                return LOL_FALSE;

            dwValueB += LOL_OBJECT_ALIGN_UP(
                ( (LoLObjectSectionDirectory *) uiPtrAddr )->qwSize,
                LOL_OBJECT_ALIGNMENT
            );

            uiPtrAddr += sizeof( LoLObjectSectionDirectory );            
        }

        else if ( (LoLQWord) ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff + ((LoLObjectSectionDirectory *) uiPtrAddr)->qwSize != lol_buffer_size(pObjCode) )
            return LOL_FALSE;

    }

    if ( dwValueC ) {
        if ( (LoLQWord) dwValueD * LOL_BYTECODE_INSTRUCTION_SIZE > lol_buffer_size(pObjCode) - dwValueC )
            return LOL_FALSE;

        uiPtrAddr = (LoLAddr) pObjCode->p + dwValueC;

        while ( dwValueD-- ) {
            if ( *((LoLByte *) uiPtrAddr) > (LoLByte) LOL_OP_DUP2 )
                return LOL_FALSE;

            uiPtrAddr += LOL_BYTECODE_INSTRUCTION_SIZE;
        }
    }

    /* TODO: Validates cross-references and index consistency across all object-file sections.
        Ensures referenced records, symbols, strings, modules, and bytecode ranges are valid. */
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
    LoLAddr uiPtrAddr;

    if ( n < 5 )
        return;

    uiPtrAddr = (LoLAddr) pDirs;
    
    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x %-*u %-*u %-*llu\n",
            p[0], ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwType,
            p[1], ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwOff,
            p[2], ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwNumberOfRecords,
            p[3], ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwRecordSize,
            p[4], ( (LoLObjectSectionDirectory *) uiPtrAddr )->qwSize
        );

        uiPtrAddr += sizeof( LoLObjectSectionDirectory );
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

    LoLAddr uiPtrAddr;

    if ( n < 3 )
        return;

    uiPtrAddr = (LoLAddr) pConstants;

    while ( dwCount-- ) {
        
        switch ( (LoLConstantType)((LoLObjConstant *) uiPtrAddr)->dwType )
        {
        case LOL_CONST_INT:
            printf( "%-*s %-*u %-*llu\n", p[0], "Integer", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], *(LoLQWord *)((LoLObjConstant *) uiPtrAddr)->payload );
            break;
        case LOL_CONST_FLOAT:
            printf( "%-*s %-*u %-*.*f\n", p[0], "Float", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], 2, *(LoLFloat *)((LoLObjConstant *) uiPtrAddr)->payload );
            break;
        case LOL_CONST_BYTES:
            printf( "%-*s %-*u ", p[0], "Bytes", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen );
            for ( unsigned i = 0; i < ((LoLObjConstant *) uiPtrAddr)->dwLen && i < 8; i++ )
                printf( "\\x%X", ((LoLObjConstant *) uiPtrAddr)->payload[i] );
            if ( ((LoLObjConstant *) uiPtrAddr)->dwLen >= 8 )
                printf( "..." );
            putchar( '\n' );
            break;
        case LOL_CONST_STRING:
            printf( "%-*s %-*u %-*s\n", p[0], "String", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], (LoLStr)((LoLObjConstant *) uiPtrAddr)->payload );
            break;
        case LOL_CONST_NOTHING:
            printf( "%-*s %-*u\n", p[0], "Nothing", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen );
            break;
        case LOL_CONST_BOOL:
            printf( "%-*s %-*u %-*s\n", p[0], "Bool", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], *(LoLBool *)((LoLObjConstant *) uiPtrAddr)->payload ? "True" : "False" );
            break;
        case LOL_CONST_LIST:
            printf( "%-*s %-*u %-*s\n", p[0], "List", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], "[...]" );
            break;
        case LOL_CONST_MAP:
            printf( "%-*s %-*u %-*s\n", p[0], "Map", p[1], ((LoLObjConstant *) uiPtrAddr)->dwLen, p[2], "{...}" );
            break;
        
        default:
            break;
        }

        uiPtrAddr += LOL_OBJECT_ALIGN_UP(
            sizeof( LoLObjConstant ) + ( (LoLObjConstant *) uiPtrAddr )->dwLen,
            LOL_OBJECT_ALIGNMENT
        );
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

static LoLVoid lol_object_print_classes(LoLPtr pClasses, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjClass *pCls;
    LoLDWord dwIdx;

    if ( n < 13 )
        return;

    pCls = (LoLObjClass *) pClasses;
    dwIdx = LOL_ZERO;

    while ( dwCount-- ) {
        printf(
            "%-*u %-*u 0x%-*x %-*u 0x%-*x %-*u %-*u %-*u %-*u %-*u %-*u %-*u %-*u\n",
            p[0], dwIdx++,
            p[1], pCls->dwSymIdx,
            p[2], pCls->dwNameOff,
            p[3], pCls->dwModuleIdx,
            p[4], pCls->dwFlags,
            p[5], pCls->dwFirstField,
            p[6], pCls->dwNumberOfFields,
            p[7], pCls->dwFirstMethod,
            p[8], pCls->dwNumberOfMethods,
            p[9], pCls->dwFirstBase,
            p[10], pCls->dwNumberOfBases,
            p[11], pCls->dwFirstInterface,
            p[12], pCls->dwNumberOfInterfaces
        );

        pCls++;
    }
}

static LoLVoid lol_object_print_class_fields(LoLPtr pCFields, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjClassField *pField;
    LoLDWord dwIdx;

    if ( n < 6 )
        return;

    pField = (LoLObjClassField *) pCFields;
    dwIdx = LOL_ZERO;

    while ( dwCount-- ) {
        printf(
            "%-*u %-*u 0x%-*x 0x%-*x %-*u %-*u\n",
            p[0], dwIdx++,
            p[1], pField->dwOwnerClassIdx,
            p[2], pField->dwNameOff,
            p[3], pField->dwFlags,
            p[4], pField->dwTypeIdx,
            p[5], pField->dwInitializerIdx
        );

        pField++;
    }
}

static LoLVoid lol_object_print_class_methods(LoLPtr pCMethods, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjClassMethod *pMethod;
    LoLDWord dwIdx;

    if ( n < 5 )
        return;

    pMethod = (LoLObjClassMethod *) pCMethods;
    dwIdx = LOL_ZERO;

    while ( dwCount-- ) {
        printf(
            "%-*u %-*u 0x%-*x %-*u 0x%-*x\n",
            p[0], dwIdx++,
            p[1], pMethod->dwOwnerClassIdx,
            p[2], pMethod->dwNameOff,
            p[3], pMethod->dwFuncIdx,
            p[4], pMethod->dwFlags
        );

        pMethod++;
    }
}

static LoLVoid lol_object_print_class_bases(LoLPtr pCBases, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjClassBase *pBase;
    
    if ( n ) {
        pBase = (LoLObjClassBase *) pCBases;

        while ( dwCount-- ) {
            printf( "%-*u\n", p[0], pBase->dwClassIdx );
            pBase++;
        }
    }
}

static LoLVoid lol_object_print_ifaces(LoLPtr pIFaces, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjInterface *pIFace;

    if ( n < 5 )
        return;

    pIFace = (LoLObjInterface *) pIFaces;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x 0x%-*x %-*u %-*u\n",
            p[0], pIFace->dwSymIdx,
            p[1], pIFace->dwNameOff,
            p[2], pIFace->dwFlags,
            p[3], pIFace->dwFirstMethod,
            p[4], pIFace->dwNumberOfMethods
        );

        pIFace++;
    }
}

static LoLVoid lol_object_print_iface_methods(LoLPtr pIFMethods, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjInterfaceMethod *pIFMethod;
    LoLDWord dwIdx = LOL_ZERO;

    if ( n < 4 )
        return;

    pIFMethod = (LoLObjInterfaceMethod *) pIFMethods;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x 0x%-*x %-*u\n",
            p[0], dwIdx++,
            p[1], pIFMethod->dwNameOff,
            p[2], pIFMethod->dwFlags,
            p[3], pIFMethod->wParameterCount
        );

        pIFMethod++;
    }
}

static LoLVoid lol_object_print_class_ifaces(LoLPtr pCIFaces, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjClassInterface *pClsIFace;

    if ( n ) {
        pClsIFace = (LoLObjClassInterface *) pCIFaces;

        while ( dwCount-- ) {
            printf( "%-*u\n", p[0], pClsIFace->dwInterfaceIdx );
            pClsIFace++;
        }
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

static LoLVoid lol_object_print_modules(LoLPtr pModules, LoLDWord dwCount, LoLDWord *p, LoLDWord n) {
    LoLObjModule *pModule;

    if ( n < 3 )
        return;

    pModule = (LoLObjModule *) pModules;

    while ( dwCount-- ) {
        printf(
            "%-*u 0x%-*x 0x%-*x\n",
            p[0], pModule->dwIdx,
            p[1], pModule->dwNameOff,
            p[2], pModule->dwFlags
        );

        pModule++;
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
    LoLAddr uiPtrAddr;
    LoLDWord dwValA;

    uiPtrAddr = (LoLAddr) pObjCode->p;

    puts( "------------------------------------------------------------------------" );
    printf( "SIGNATURE          : %4s\n", (LoLStr) uiPtrAddr );
    printf( "OBJECT SIZE        : %ldB\n", ((LoLObjHeaders *) uiPtrAddr)->qwObjSize );
    printf( "ENTRY MODULE INDEX : %d\n", ((LoLObjHeaders *) uiPtrAddr)->dwEntryModuleIdx );
    printf( "HEADER SIZE        : %d\n", ((LoLObjHeaders *) uiPtrAddr)->dwHdrSize );
    printf( "NUMBER OF SECTIONS : %d\n", ((LoLObjHeaders *) uiPtrAddr)->dwNumberOfSections );
    printf( "FLAGS              : 0x%x\n", ((LoLObjHeaders *) uiPtrAddr)->dwFlags );
    printf( "VERSION            : %d.%d\n", ((LoLObjHeaders *) uiPtrAddr)->wMajorVersion, ((LoLObjHeaders *) uiPtrAddr)->wMinorVesion );
    printf( "TARGTED ISA        : 0x%x\n", ((LoLObjHeaders *) uiPtrAddr)->dwTargetedIsaVersion );
    printf( "TARGTED VM         : 0x%x\n", ((LoLObjHeaders *) uiPtrAddr)->dwTargetedVmVersion );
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
    //         ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwType,
    //         ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwOff,
    //         ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwNumberOfRecords,
    //         ( (LoLObjectSectionDirectory *) uiPtrAddr )->dwRecordSize,
    //         ( (LoLObjectSectionDirectory *) uiPtrAddr )->qwSize
    //     );

    //     uiPtrAddr += sizeof( LoLObjectSectionDirectory );
    // }

    dwValA = ((LoLObjHeaders *) uiPtrAddr)->dwNumberOfSections;
    uiPtrAddr += sizeof( LoLObjHeaders );
    lol_object_print_table(
        (LoLPtr) uiPtrAddr, dwValA, lol_object_print_directories, 
        5, "Type", "Offset", "NumRecords", "RecordSize", "Size"
    );
    puts( "------------------------------------------------------------------------\n\n" );

    while ( dwValA-- ) {
        switch ( (LoLObjectSectionType) ((LoLObjectSectionDirectory *) uiPtrAddr)->dwType ) {
        case LOL_SECTION_STRINGS:
            puts( ".STRINGS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_strings, 
                3, "Offset", "Length", "String"
            );
            break;

        case LOL_SECTION_CONSTANTS:
            puts( ".CONSTANTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_constants, 
                3, "Type", "Length", "Payload"
            );
            break;

        case LOL_SECTION_FUNCTIONS:
            puts( ".FUNCTIONS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_functions, 
                9, "SymIdx", "NameOff", "CodeOff", "CodeSize", "Arity", "LocalCount", "Flags", "FirstParam", "ParameterCount"
            );
            break;

        case LOL_SECTION_GLOBALS:
            puts( ".GLOBALS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_globals,
                4, "SymIdx", "NameOff", "Type", "InitializerIdx" 
            );
            break;

        case LOL_SECTION_CLASSES:
            puts( ".CLASSES" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_classes,
                13, "Idx", "SymIdx", "NameOff", "ModuleIdx", "Flags", "FField", "NFields", 
                "FMethod", "NMethods", "FBase", "NBases", "FInterface", "NInterfaces" 
            );
            break;

        case LOL_SECTION_CLASS_FIELDS:
            puts( ".CLASS_FIELDS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_class_fields,
                6, "Idx", "OwnerClassIdx", "NameOff", "Flags", "TypeIdx", "InitializerIdx" 
            );
            break;

        case LOL_SECTION_CLASS_METHODS:
            puts( ".CLASS_METHODS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_class_methods,
                5, "Idx", "OwnerClassIdx", "NameOff", "FuncIdx", "Flags" 
            );
            break;

        case LOL_SECTION_CLASS_BASES:
            puts( ".CLASS_BASES" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_class_bases,
                1, "ClassIdx"
            );
            break;

        case LOL_SECTION_INTERFACES:
            puts( ".INTERFACES" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_ifaces,
                5, "SymIdx", "NameOff", "Flags", "FirstMethod", "NumberOfMethods" 
            );
            break;

        case LOL_SECTION_INTERFACE_METHODS:
            puts( ".INTERFACE_METHODS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_iface_methods,
                4, "Idx",  "NameOff", "Flags", "ParameterCount" 
            );
            break;

        case LOL_SECTION_CLASS_INTERFACES:
            puts( ".CLASS_INTERFACES" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_class_ifaces,
                1, "InterfaceIdx"
            );
            break;

        case LOL_SECTION_IMPORTS:
            puts( ".IMPORTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_imports,
                4, "SymIdx", "NameOff", "SymbolType", "Flags" 
            );
            break;

        case LOL_SECTION_EXPORTS:
            puts( ".EXPORTS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_exports,
                4, "SymIdx", "NameOff", "SymbolType", "Visibility" 
            );
            break;

        case LOL_SECTION_SYMBOLS:
            puts( ".SYMBOLS" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_symbols,
                7, "SymIdx", "NameOff", "Type    ", "Visibility", "Flags", "DefIdx", "ModuleIdx" 
            );
            break;
        
        case LOL_SECTION_MODULES:
            puts( ".MODULES" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_modules,
                3, "Idx", "NameOff", "Flags"
            );
            break;

        case LOL_SECTION_CODE:
            puts( ".CODE" );
            lol_object_print_table(
                (LoLPtr) ((LoLAddr) pObjCode->p + ((LoLObjectSectionDirectory *) uiPtrAddr)->dwOff), ((LoLObjectSectionDirectory *) uiPtrAddr)->dwNumberOfRecords, lol_object_print_code,
                2, "Offset", "Instruction       " 
            );
            break;
        }

        putchar( '\n' );
        uiPtrAddr += sizeof( LoLObjectSectionDirectory );
    }
    
}