/*
    Author  => Abdallah Mohamed ( @0xNinjaCyclone )
    Email   => elsharifabdallah53@gmail.com
    Date    => November 22, 2026 - 09:41PM
*/

#include "lolang.h"

static LoLCompileStatus lol_compiler_node_compile(LoLCompileContext *pCtx, TreeNode *pAstNode);
static LoLDWord lol_compiler_local_find(LoLCompileContext *pCtx, LoLStr szStr);

static LoLVoid lol_compiler_raise(LoLCompiler *pCompiler, TreeNode *pNode, LoLStr szErr) {
    LoLCompilerErr err;

    pCompiler->bHasErr = LOL_TRUE;
    err.pNode = pNode;
    err.szErr = szErr;
    
    LOL_COMPILER_LIST_PUSH( pCompiler->pErrs, err );
}

static LoLOpcode lol_compiler_binary_opcode(LoLOpKind op_kind) {
    switch ( op_kind ) {
    case OP_ADD:
        return LOL_OP_ADD;
    case OP_SUB: 
        return LOL_OP_SUB;
    case OP_MUL:
        return LOL_OP_MUL;
    case OP_DIV:
        return LOL_OP_DIV;
    case OP_MOD:
        return LOL_OP_MOD;
    case OP_POW:
        return LOL_OP_POW;
    case OP_EQ:
        return LOL_OP_EQ;
    case OP_NE:
        return LOL_OP_NE;
    case OP_LT:
        return LOL_OP_LT;
    case OP_LE:
        return LOL_OP_LE;
    case OP_GT:
        return LOL_OP_GT;
    case OP_GE:
        return LOL_OP_GE;
    case OP_AND:
        return LOL_OP_AND;
    case OP_OR:
        return LOL_OP_OR;
    case OP_BIT_AND:
        return LOL_OP_BIT_AND;
    case OP_BIT_OR:
        return LOL_OP_BIT_OR;
    case OP_BIT_XOR:
        return LOL_OP_BIT_XOR;
    case OP_BIT_SHL:
        return LOL_OP_SHL;
    case OP_BIT_SHR:
        return LOL_OP_SHR;
    case OP_IN:
        return LOL_OP_IN;
    default:
        return LOL_OP_HALT;
    }
}

static LoLStr lol_compiler_str_atoff(LoLCompiler *pCompiler, LoLDWord dwStrOff) {
    LoLDWord dwOff = LOL_ZERO;
    LoLDWord dwLen;

    for ( LoLStr s = (LoLStr) llist_getitem(pCompiler->pStrings); s; s = (LoLStr) llist_next(pCompiler->pStrings) ) {
        s = *(LoLStr *) s;
        if ( dwOff == dwStrOff )
            return s;

        dwLen = strlen( s );
        if ( dwLen + 1 > UINT32_MAX - dwOff ) /* Int overflow! */
            break;

        dwOff += dwLen + 1;
    }

    return LOL_NULL;
}

static LoLDWord lol_compiler_str_2off(LoLCompiler *pCompiler, LoLStr szStr) {
    LoLDWord dwOff;
    LoLDWord dwLenA;
    LoLDWord dwLenB;

    dwOff = LOL_ZERO;
    dwLenA = strlen( szStr );

    for ( LoLStr s = (LoLStr) llist_getitem(pCompiler->pStrings); s; s = (LoLStr) llist_next(pCompiler->pStrings) ) {
        s = *(LoLStr *) s;
        dwLenB = strlen( s );
        if ( dwLenA == dwLenB && strcmp(s, szStr) == LOL_ZERO )
            return dwOff;

        if ( dwLenB + 1 > UINT32_MAX - dwOff ) /* Int overflow! */
            return LOL_OBJECT_NO_INDEX;

        dwOff += dwLenB + 1;
    }

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_str_intern(LoLCompiler *pCompiler, LoLStr szStr) {
    LoLDWord dwOff;

    if ( (dwOff = lol_compiler_str_2off(pCompiler, szStr)) != LOL_OBJECT_NO_INDEX )
        return dwOff;

    szStr = lol_strdup( szStr, strlen(szStr) );
    if ( !szStr || !LOL_COMPILER_LIST_PUSH(pCompiler->pStrings, szStr) )
        return LOL_OBJECT_NO_INDEX;

    return lol_compiler_str_2off( pCompiler, szStr );
}

static LoLBool lol_compiler_symbol_is_scoped(LoLSymbolType type) {
    return (LoLBool) ( type == LOL_SYMBOL_LOCAL || type == LOL_SYMBOL_PARAMETER );
}

static LoLDWord lol_compiler_symbol_find(LoLCompiler *pCompiler, LoLStr szSymName, LoLSymbolType type, LoLDWord dwModuleIdx, LoLDWord dwDefIdx) {
    LoLObjSym *pSym;
    LoLDWord dwOff;

    dwOff = lol_compiler_str_2off( pCompiler, szSymName );
    
    if ( dwOff != LOL_OBJECT_NO_INDEX && (pSym = (LoLObjSym *) llist_getitem(pCompiler->pSymbols)) )
        do {

            if (
                pSym->wKind == (LoLWord) type &&
                pSym->dwModuleIdx == dwModuleIdx &&
                dwOff == pSym->dwNameOff &&
                ( !lol_compiler_symbol_is_scoped(type) || pSym->dwDefIdx == dwDefIdx )
            )
                return pSym->dwIdx;

        } while ( pSym = (LoLObjSym *) llist_next(pCompiler->pSymbols) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_symbol_add(LoLCompiler *pCompiler, LoLStr szSymName, LoLSymbolType type, LoLDWord dwDefIdx, LoLDWord dwModuleIdx, LoLWord wVisibility, LoLDWord dwFlags) {
    LoLObjSym symbol = { LOL_ZERO };

    if ( (symbol.dwIdx = lol_compiler_symbol_find(pCompiler, szSymName, type, dwModuleIdx, dwDefIdx)) != LOL_OBJECT_NO_INDEX )
        return symbol.dwIdx;
    
    symbol.dwIdx = llist_size( pCompiler->pSymbols );
    symbol.dwNameOff = lol_compiler_str_intern( pCompiler, szSymName );
    symbol.wKind = (LoLWord) type;
    symbol.wVisibility = wVisibility;
    symbol.dwFlags = dwFlags;
    symbol.dwDefIdx = dwDefIdx;
    symbol.dwModuleIdx = dwModuleIdx;

    if ( symbol.dwNameOff == LOL_OBJECT_NO_INDEX || !LOL_COMPILER_LIST_PUSH(pCompiler->pSymbols, symbol) )
        return LOL_OBJECT_NO_INDEX;

    return symbol.dwIdx;
}

static LoLDWord lol_compiler_param_add(LoLCompileContext *pCtx, LoLStr szName) {
    LoLocal local;

    if ( lol_compiler_local_find(pCtx, szName) != LOL_OBJECT_NO_INDEX ) {
        lol_compiler_raise(pCtx->pCompiler, LOL_NULL, "duplicate parameter name");
        return LOL_OBJECT_NO_INDEX;
    }

    local.dwSlot = pCtx->dwNextLocal;
    if ( !(local.szName = lol_strdup(szName, strlen(szName))) )
        return LOL_OBJECT_NO_INDEX;

    if ( !LOL_COMPILER_LIST_PUSH(pCtx->pLocals, local) ) {
        free( local.szName );
        return LOL_OBJECT_NO_INDEX;
    }

    pCtx->dwNextLocal++;
    if ( lol_compiler_symbol_add(pCtx->pCompiler, local.szName, LOL_SYMBOL_PARAMETER, pCtx->dwFunctionIdx, LOL_ZERO, LOL_ZERO, local.dwSlot) == LOL_OBJECT_NO_INDEX )
        return LOL_OBJECT_NO_INDEX;

    return local.dwSlot;
}

static LoLDWord lol_compiler_local_find(LoLCompileContext *pCtx, LoLStr szStr) {
    LoLocal *pLocal;
    LoLQWord qwLen = strlen( szStr );

    if ( pLocal = (LoLocal *) llist_getitem(pCtx->pLocals) )
        do {
            if ( qwLen == strlen(pLocal->szName) && strcmp(szStr, pLocal->szName) == LOL_ZERO )
                return pLocal->dwSlot;
        } while ( pLocal = (LoLocal *) llist_next(pCtx->pLocals) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_local_add(LoLCompileContext *pCtx, LoLStr szStr, LoLSymbolType type) {
    LoLocal local;
    LoLDWord dwIdx;

    if ( (dwIdx = lol_compiler_local_find(pCtx, szStr)) != LOL_OBJECT_NO_INDEX )
        return dwIdx;

    local.dwSlot = pCtx->dwNextLocal++;
    if ( !(local.szName = lol_strdup(szStr, strlen(szStr))) )
        return LOL_OBJECT_NO_INDEX;

    if ( !LOL_COMPILER_LIST_PUSH(pCtx->pLocals, local) ) {
        free( local.szName );
        return LOL_OBJECT_NO_INDEX;
    }

    return ( dwIdx = lol_compiler_symbol_add(pCtx->pCompiler, local.szName, type, pCtx->dwFunctionIdx, LOL_ZERO, LOL_ZERO, local.dwSlot) ) == LOL_OBJECT_NO_INDEX ? \
        dwIdx : local.dwSlot;
}

static LoLDWord lol_compiler_global_find(LoLCompiler *pCompiler, LoLStr szStr) {
    LoLObjGlob *pGlob;
    LoLDWord dwOff;

    dwOff = lol_compiler_str_2off( pCompiler, szStr );

    if ( dwOff != LOL_OBJECT_NO_INDEX && (pGlob = (LoLObjGlob *) llist_getitem(pCompiler->pGlobals)) )
        do {

            if ( pGlob->dwNameOff == dwOff )
                return pGlob->dwIdx;
            
        } while ( pGlob = (LoLObjGlob *) llist_next(pCompiler->pGlobals) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_global_add(LoLCompiler *pCompiler, LoLStr szStr) {
    LoLObjGlob glob;
    LoLDWord dwIdx;

    if ( (dwIdx = lol_compiler_global_find(pCompiler, szStr)) != LOL_OBJECT_NO_INDEX )
        return dwIdx;

    
    glob.dwTypeIdx = LOL_ZERO;
    glob.dwInitializerIdx = LOL_ZERO;
    glob.dwIdx = (LoLDWord) llist_size( pCompiler->pGlobals );
    glob.dwNameOff = lol_compiler_str_intern( pCompiler, szStr );

    if ( glob.dwNameOff == LOL_OBJECT_NO_INDEX || !LOL_COMPILER_LIST_PUSH(pCompiler->pGlobals, glob) )
        return LOL_OBJECT_NO_INDEX;

    return ( dwIdx = lol_compiler_symbol_add(pCompiler, szStr, LOL_SYMBOL_GLOBAL, glob.dwIdx, LOL_ZERO, LOL_ZERO, LOL_ZERO) ) == LOL_OBJECT_NO_INDEX ? \
        dwIdx : glob.dwIdx;
}

static LoLDWord lol_compiler_constant_find(LoLCompiler *pCompiler, LoLConstantType type, LoLBytes pPayload, LoLDWord dwLen) {
    LoLObjConstant *pCons;

    if ( dwLen && !pPayload )
        return LOL_OBJECT_NO_INDEX;

    for ( LoLDWord dwIdx = LOL_ZERO; dwIdx < llist_size(pCompiler->pConstants); dwIdx++ ) {
        if ( pCons = *(LoLObjConstant **) llist_getitemAt(pCompiler->pConstants, dwIdx) )
            if (
                pCons->dwType == (LoLDWord) type &&
                pCons->dwLen == dwLen &&
                (
                    (dwLen == LOL_ZERO && !pPayload) ||
                    memcmp( (LoLPtr) pCons->payload, (LoLPtr) pPayload, dwLen ) == 0
                )
            )
                return dwIdx;
    }

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_constant_add(LoLCompiler *pCompiler, LoLConstantType type, LoLBytes pPayload, LoLDWord dwLen) {
    LoLObjConstant *pConst;
    LoLDWord dwIdx;

    if ( dwLen && !pPayload )
        return LOL_OBJECT_NO_INDEX;

    if ( (dwIdx = lol_compiler_constant_find(pCompiler, type, pPayload, dwLen)) == LOL_OBJECT_NO_INDEX ) {
        if ( !(pConst = (LoLObjConstant *) malloc(sizeof(LoLObjConstant) + dwLen)) )
            return LOL_OBJECT_NO_INDEX;

        pConst->dwType = (LoLDWord) type;
        pConst->dwLen = dwLen;
        if ( pConst->dwLen )
            memcpy( pConst->payload, pPayload, pConst->dwLen );
        dwIdx = llist_size( pCompiler->pConstants );
        if ( !LOL_COMPILER_LIST_PUSH(pCompiler->pConstants, pConst) ) {
            free( pConst );
            return LOL_OBJECT_NO_INDEX;
        }
    }

    return dwIdx;
}

static LoLDWord lol_compiler_constant_lit(LoLCompiler *pCompiler, TreeNode *pAstNode) {
    LoLNode *pNode;
    TreeNode *pChild;
    LoLPtr pPtr;
    LoLDWord dwCount;
    LoLDWord dwIdx = LOL_OBJECT_NO_INDEX;

    if ( pNode = LOL_COMPILER_NODE_GET(pAstNode) )
        switch ( pNode->kind ) {

        case N_UNOP:
            return lol_compiler_constant_lit( pCompiler, LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) );

        case N_LIT_NOTHING:
            return lol_compiler_constant_add( pCompiler, LOL_CONST_NOTHING, NULL, LOL_ZERO );

        case N_LIT_BOOL:
            return lol_compiler_constant_add( pCompiler, LOL_CONST_BOOL, (LoLBytes) pNode->value, sizeof(LoLBool) );
            
        case N_LIT_INT:
            return lol_compiler_constant_add( pCompiler, LOL_CONST_INT, (LoLBytes) pNode->value, sizeof(LoLQWord) );
            
        case N_LIT_FLOAT:
            return lol_compiler_constant_add( pCompiler, LOL_CONST_FLOAT, (LoLBytes) pNode->value, sizeof(LoLFloat) );
            
        case N_LIT_STRING:
            return lol_compiler_constant_add( pCompiler, LOL_CONST_STRING, (LoLBytes) pNode->value, strlen((LoLStr) pNode->value) + 1 );

        case N_LIT_BYTES:
            pPtr = pNode->value;
            return lol_compiler_constant_add( pCompiler, LOL_CONST_BYTES, ((LoLBuffer *) pPtr)->p, lol_buffer_size((LoLBuffer *) pPtr) );
            
        case N_LIT_LIST:
            dwCount = LOL_COMPILER_NODE_CHILD_COUNT( pAstNode );
            pPtr = malloc( sizeof(LoLObjList) + dwCount * sizeof(LoLDWord) );
            if ( !pPtr )
                break;

            ( (LoLObjList *) pPtr )->dwCount = dwCount;
            

            for ( unsigned i = LOL_ZERO; i < dwCount; i++ ) {
                pChild = LOL_COMPILER_NODE_CHILD_AT( pAstNode, i );
                
                /* Shove this f*cking item into the list */
                *( (LoLDWord *) pPtr + i + 1 ) = lol_compiler_constant_lit( pCompiler, pChild );
            }

            dwIdx = lol_compiler_constant_add( pCompiler, LOL_CONST_LIST, (LoLBytes) pPtr, sizeof(LoLObjList) + dwCount * sizeof(LoLDWord) );
            free( pPtr );
            break;

        case N_LIT_MAP:
            dwCount = LOL_COMPILER_NODE_CHILD_COUNT( pAstNode );
            pPtr = malloc( sizeof(LoLObjMap) + dwCount * sizeof(LoLObjMapPair) );
            if ( !pPtr )
                break;

            ( (LoLObjMap *) pPtr )->dwCount = dwCount;

            for ( unsigned i = LOL_ZERO; i < dwCount; i++ ) {
                pChild = LOL_COMPILER_NODE_CHILD_AT( pAstNode, i );

                /* Skip the f*cking count field and land on the key/value slots */
                /* A dirty hack, but saves us from declaring a whole bunch of variables and pointers (ugh, f*ck laziness). */
                *( (LoLDWord *) pPtr + (i * 2) + 1 ) = lol_compiler_constant_lit( pCompiler, LOL_COMPILER_NODE_CHILD_AT(pChild, 0) );

                *( (LoLDWord *) pPtr + (i * 2) + 2 ) = lol_compiler_constant_lit( pCompiler, LOL_COMPILER_NODE_CHILD_AT(pChild, 1) );
            }

            dwIdx = lol_compiler_constant_add( pCompiler, LOL_CONST_MAP, (LoLBytes) pPtr, sizeof(LoLObjMap) + dwCount * sizeof(LoLObjMapPair) );
            free( pPtr );
        }

CONST_LIT_EXIT:
    return dwIdx;
}

static LoLBool lol_compiler_variable_check(LoLCompileContext *pCtx, LoLStr szName) {
    return ( lol_compiler_local_find( pCtx, szName ) != LOL_OBJECT_NO_INDEX || 
        lol_compiler_global_find( pCtx->pCompiler, szName ) != LOL_OBJECT_NO_INDEX ) ;
}

static LoLDWord lol_compiler_module_find(LoLCompiler *pCompiler, LoLStr szModule) {
    LoLObjModule *pModule;
    LoLDWord dwOff;

    dwOff = lol_compiler_str_2off( pCompiler, szModule );

    if ( dwOff != LOL_OBJECT_NO_INDEX && (pModule = (LoLObjModule *) llist_getitem(pCompiler->pModules)) )
        do {
            
            if ( pModule->dwNameOff == dwOff )
                return pModule->dwIdx;

        } while ( pModule = (LoLObjModule *) llist_next(pCompiler->pModules) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_module_add(LoLCompiler *pCompiler, LoLStr szModule) {
    LoLObjModule module = { LOL_ZERO };
    LoLObjImport import = { LOL_ZERO };
    LoLDWord dwIdx;

    if ( !szModule ) 
        return LOL_OBJECT_NO_INDEX;

    if ( (dwIdx = lol_compiler_module_find(pCompiler, szModule)) != LOL_OBJECT_NO_INDEX )
        return dwIdx;

    module.dwNameOff = lol_compiler_str_intern( pCompiler, szModule );
    module.dwIdx = (LoLDWord) llist_size( pCompiler->pModules );
    module.dwFlags = LOL_ZERO;

    if (
        module.dwNameOff == LOL_OBJECT_NO_INDEX ||
        !LOL_COMPILER_LIST_PUSH(pCompiler->pModules, module)
    )
        return LOL_OBJECT_NO_INDEX;

    dwIdx = lol_compiler_symbol_add( pCompiler, szModule, LOL_SYMBOL_MODULE, module.dwIdx, module.dwIdx, LOL_ZERO, LOL_ZERO );

    /* We've to check if it's the main module (main module isn't an import) */
    if ( dwIdx != LOL_OBJECT_NO_INDEX && module.dwIdx ) {
        import.dwSymIdx = dwIdx;
        import.dwNameOff = module.dwNameOff;
        import.dwType = LOL_SYMBOL_MODULE;
        import.dwFlags = module.dwIdx;
        if ( !LOL_COMPILER_LIST_PUSH(pCompiler->pImports, import) ) {
            lol_compiler_raise( pCompiler, LOL_NULL, "Failed to track an imported module!!" );
            return LOL_OBJECT_NO_INDEX;
        }
    }

    return module.dwIdx;
}

static LoLDWord lol_compiler_import_find(LoLCompiler *pCompiler, LoLDWord dwSymIdx) {
    LoLObjImport *pImport;
    LoLDWord dwIdx = LOL_ZERO;

    if ( pImport = llist_getitem(pCompiler->pImports) )
        do {
            if ( pImport->dwSymIdx == dwSymIdx )
                return dwIdx;

            dwIdx++;
        } while ( pImport = (LoLObjImport *) llist_next(pCompiler->pImports) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_import_add(LoLCompiler *pCompiler, LoLStr szName, LoLSymbolType type, LoLDWord dwModuleIdx) {
    LoLObjImport import;
    LoLDWord dwIdxA, dwIdxB;

    if ( (dwIdxA = lol_compiler_symbol_find(pCompiler, szName, type, dwModuleIdx, LOL_ZERO)) != LOL_OBJECT_NO_INDEX ) {
        if ( (dwIdxB = lol_compiler_import_find(pCompiler, dwIdxA)) != LOL_OBJECT_NO_INDEX )
            return dwIdxB;
    }

    else if ( (dwIdxA = lol_compiler_symbol_add(pCompiler, szName, type, LOL_OBJECT_NO_INDEX, dwModuleIdx, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
        return dwIdxA;
    

    import.dwSymIdx = dwIdxA;
    import.dwNameOff = lol_compiler_str_intern( pCompiler, szName );
    import.dwType = type;
    import.dwFlags = dwModuleIdx;
    
    return import.dwNameOff != LOL_OBJECT_NO_INDEX && LOL_COMPILER_LIST_PUSH( pCompiler->pImports, import ) ? 
        (LoLDWord) llist_size( pCompiler->pImports ) - 1 : LOL_OBJECT_NO_INDEX;
}

static LoLVoid lol_compiler_context_done(LoLCompileContext *pCtx) {

    if ( pCtx->pLocals ) {
        for ( LoLocal *p = llist_getitem(pCtx->pLocals); p; p = llist_next(pCtx->pLocals) )
            free( p->szName );
        llist_cleanup( &pCtx->pLocals );
    }

    if ( pCtx->pLoops ) {
        for ( LoLoop *p; p = (LoLoop *) lstack_getitem(pCtx->pLoops); lstack_pop(pCtx->pLoops) )
            if ( p->pBreaks )
                llist_cleanup( &p->pBreaks );
        lstack_cleanup( &pCtx->pLoops );
    }

    memset( pCtx, LOL_ZERO, sizeof(LoLCompileContext) );
}

static LoLCompileStatus lol_compiler_emit(LoLCompileContext *pCtx, LoLOpcode c, LoLDWord dwOpA, LoLDWord dwOpB) {
    LoLObjInst i;
    i.code = c;
    i.dwOperandA = dwOpA;
    i.dwOperandB = dwOpB;

    return (LoLBool) LOL_COMPILER_LIST_PUSH( pCtx->pCode, i ) ? LoLCompileSuccess : LoLCompileCodeGenerationError;
}

static LoLCompileStatus lol_compiler_identifier_load(LoLCompileContext *pCtx, LoLStr szName) {
    LoLDWord dwIdx;

    if ( (dwIdx = lol_compiler_local_find(pCtx, szName)) != LOL_OBJECT_NO_INDEX )
        return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_LOCAL );

    if ( (dwIdx = lol_compiler_global_find(pCtx->pCompiler, szName)) != LOL_OBJECT_NO_INDEX )
        return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_GLOBAL );

    return LoLCompileCodeGenerationError;
}

static LoLCompileStatus lol_compiler_identifier_store(LoLCompileContext *pCtx, LoLStr szName) {
    LoLDWord dwIdx;

    if ( pCtx->bMain ) 
        return ( dwIdx = lol_compiler_global_add(pCtx->pCompiler, szName) ) != LOL_OBJECT_NO_INDEX  \
            ? lol_compiler_emit( pCtx, LOL_OP_STORE, dwIdx, LOL_OPERAND_GLOBAL ) : LoLCompileCodeGenerationError;

    return ( dwIdx = lol_compiler_local_add(pCtx, szName, LOL_SYMBOL_LOCAL) ) != LOL_OBJECT_NO_INDEX  \
        ? lol_compiler_emit( pCtx, LOL_OP_STORE, dwIdx, LOL_OPERAND_LOCAL ) : LoLCompileCodeGenerationError;

}

static LoLCompileStatus lol_compiler_if_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLDWord dwEscapeJump;
    LoLDWord dwSkipElseJump;
    LoLDWord dwEscapeDest;
    LoLDWord dwCount;
    LoLCompileStatus s;

    dwCount = LOL_COMPILER_NODE_CHILD_COUNT( pAstNode );

    if ( dwCount < 2 )
        return LoLCompileParsingError;

    /* Condition */
    if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0))) != LoLCompileSuccess )
        return s;

    dwEscapeJump = (LoLDWord) llist_size( pCtx->pCode );
    if ( (s = lol_compiler_emit(pCtx, LOL_OP_JUMP_IF_NOT, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess )
        return s;

    /* If Block */
    if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1))) != LoLCompileSuccess )
        return s;

    dwEscapeDest = llist_size( pCtx->pCode );

    /* Have Else? */
    if ( dwCount > 2 ) {
        /* We are now at the end of the `if` block; 
            since the condition is already met, we must skip the `else` block. */
        dwSkipElseJump = (LoLDWord) llist_size( pCtx->pCode );
        if ( (s = lol_compiler_emit(pCtx, LOL_OP_JUMP, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess )
            return s;

        /* Sets the IF escape destination to the ELSE block */
        dwEscapeDest = llist_size( pCtx->pCode );

        /* Else Block */
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 2))) != LoLCompileSuccess )
            return s;  

        LOL_COMPILER_JUMP_PATCH( pCtx, dwSkipElseJump, llist_size(pCtx->pCode), dwOperandA );
    }

    LOL_COMPILER_JUMP_PATCH( pCtx, dwEscapeJump, dwEscapeDest, dwOperandA );
    return LoLCompileSuccess;
}

static LoLBool lol_compiler_loop_push(LoLCompileContext *pCtx, LoLDWord dwStartIdx) {
    LoLoop loop;
    loop.dwStartOff = LOL_COMPILER_CODE_OFFSET( dwStartIdx );
    if ( !(loop.pBreaks = llist_init()) )
        return LOL_FALSE;
    
    if ( !lstack_push(pCtx->pLoops, (LoLPtr) &loop, sizeof(LoLoop), malloc, free, LOL_NULL) ) {
        llist_cleanup( &loop.pBreaks );
        return LOL_FALSE;
    }

    return LOL_TRUE;
}

static LoLBool lol_compiler_loop_pop(LoLCompileContext *pCtx, LoLDWord dwEnd) {
    LoLoop *pLoop;
    
    if ( pLoop = lstack_getitem(pCtx->pLoops) ) {
        for (
            LoLDWord *pdwEscapeJump = (LoLDWord *) llist_getitem( pLoop->pBreaks ); 
            pdwEscapeJump; 
            pdwEscapeJump = (LoLDWord *) llist_next( pLoop->pBreaks )
        )
            LOL_COMPILER_JUMP_PATCH( pCtx, *pdwEscapeJump, dwEnd, dwOperandA );

        llist_cleanup( &pLoop->pBreaks );
        if ( lstack_pop(pCtx->pLoops) )
            return LOL_TRUE;
    }

    return LOL_FALSE;
}

static LoLCompileStatus lol_compiler_for_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pVar;
    TreeNode *pIterable;
    TreeNode *pBody;
    LoLNode *pLoLNode;
    LoLDWord dwNameSlot;
    LoLDWord dwStart;
    LoLDWord dwEnd;
    LoLCompileStatus s;

    if (!(
        LOL_COMPILER_NODE_CHILD_COUNT(pAstNode) == 3 &&
        ( pVar = LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0) ) &&
        ( pIterable = LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1) ) &&
        ( pBody = LOL_COMPILER_NODE_CHILD_AT(pAstNode, 2) ) &&
        ( pLoLNode = LOL_COMPILER_NODE_GET(pVar) ) &&
        pLoLNode->kind == N_IDENT
    ))
        return LoLCompileParsingError;

    if ( (dwNameSlot = lol_compiler_local_add(pCtx, (LoLStr) pLoLNode->value, LOL_SYMBOL_LOCAL)) == LOL_OBJECT_NO_INDEX )
        return LoLCompileInternalError;

    if (
        ( s = lol_compiler_node_compile(pCtx, pIterable) ) != LoLCompileSuccess ||
        ( s = lol_compiler_emit(pCtx, LOL_OP_ITER_INIT, LOL_ZERO, LOL_ZERO) ) != LoLCompileSuccess
    )
        return s;

    dwStart = (LoLDWord) llist_size( pCtx->pCode );
    if ( (s = lol_compiler_emit(pCtx, LOL_OP_ITER_NEXT, dwNameSlot, LOL_ZERO)) != LoLCompileSuccess )
        return s;

    s = LoLCompileInternalError;
    if (
        !lol_compiler_loop_push( pCtx, dwStart ) ||
        ( s = lol_compiler_node_compile(pCtx, pBody) ) != LoLCompileSuccess ||
        ( s = lol_compiler_emit(pCtx, LOL_OP_JUMP, LOL_COMPILER_CODE_OFFSET(dwStart), LOL_ZERO) ) != LoLCompileSuccess
    )
        return s;

    dwEnd = (LoLDWord) llist_size( pCtx->pCode );

    /* Patch LOL_OP_ITER_NEXT */
    LOL_COMPILER_JUMP_PATCH( pCtx, dwStart, dwEnd, dwOperandB );
    
    if ( !lol_compiler_loop_pop(pCtx, dwEnd) )
        return LoLCompileInternalError;

    return lol_compiler_emit( pCtx, LOL_OP_ITER_EXIT, LOL_ZERO, LOL_ZERO );
}

static LoLCompileStatus lol_compiler_while_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLDWord dwLoopStart;
    LoLDWord dwEscapeJump;
    LoLCompileStatus s;

    dwLoopStart = (LoLDWord) llist_size( pCtx->pCode );

    if ( LOL_COMPILER_NODE_CHILD_COUNT(pAstNode) < 2 )
        return LoLCompileParsingError;

    /* Condition */
    if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0))) != LoLCompileSuccess )
        return s;

    dwEscapeJump = (LoLDWord) llist_size( pCtx->pCode );
    if ( (s = lol_compiler_emit(pCtx, LOL_OP_JUMP_IF_NOT, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess )
        return s;

    s = LoLCompileInternalError;

    if (
        !lol_compiler_loop_push( pCtx, dwLoopStart ) ||
        (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1))) != LoLCompileSuccess ||
        /* Repeat again until the condition is no longer met. */
        (s = lol_compiler_emit(pCtx, LOL_OP_JUMP, LOL_COMPILER_CODE_OFFSET(dwLoopStart), LOL_ZERO)) != LoLCompileSuccess
    )
        return s;

    LOL_COMPILER_JUMP_PATCH( pCtx, dwEscapeJump, (LoLDWord) llist_size(pCtx->pCode), dwOperandA );
    return lol_compiler_loop_pop( pCtx, (LoLDWord) llist_size(pCtx->pCode) ) ? LoLCompileSuccess : LoLCompileCodeGenerationError;
}

static LoLDWord lol_compiler_function_find(LoLCompiler *pCompiler, LoLStr szName, LoLDWord dwModuleIdx) {
    LoLObjFunc *pFunc;
    LoLObjSym *pSym;
    LoLDWord dwOff;
    LoLDWord dwIdx;

    dwIdx = LOL_ZERO;
    dwOff = lol_compiler_str_2off( pCompiler, szName );

    if ( dwOff != LOL_OBJECT_NO_INDEX && (pFunc = (LoLObjFunc *) llist_getitem(pCompiler->pFunctions)) )
        do {

            if ( (pSym = llist_getitemAt(pCompiler->pSymbols, pFunc->dwSymIdx)) && pSym->dwModuleIdx == dwModuleIdx && pSym->dwNameOff == dwOff )
                return dwIdx;
                
            dwIdx++;
        } while (pFunc = (LoLObjFunc *) llist_next(pCompiler->pFunctions) );

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_function_add(LoLCompiler *pCompiler, LoLStr szName, LoLDWord dwModuleIdx) {
    LoLObjFunc func;
    LoLDWord dwIdx;

    if ( (dwIdx = lol_compiler_function_find(pCompiler, szName, dwModuleIdx)) != LOL_OBJECT_NO_INDEX )
        return dwIdx;

    if ( (dwIdx = lol_compiler_symbol_add(pCompiler, szName, LOL_SYMBOL_FUNCTION, llist_size(pCompiler->pFunctions), dwModuleIdx, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
        return dwIdx;

    memset( &func, LOL_ZERO, sizeof(func) );
    func.dwSymIdx = dwIdx;
    func.dwNameOff = lol_compiler_str_intern( pCompiler, szName );
    func.dwCodeOff = LOL_COMPILER_CODE_OFFSET( llist_size(pCompiler->pCode) );

    if ( func.dwNameOff == LOL_OBJECT_NO_INDEX || !LOL_COMPILER_LIST_PUSH(pCompiler->pFunctions, func) )
        return LOL_OBJECT_NO_INDEX;

    return (LoLDWord) ( llist_size(pCompiler->pFunctions) - 1 );
}

static LoLCompileStatus lol_compiler_function_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pChild;
    TreeNode *pBody;
    LoLNode *pLoLNode;
    LoLObjFunc *pFunc;
    LoLDWord dwIdx;
    LoLDWord dwArity;
    LoLCompileContext ctx;

    if (
        !( pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) ) ||
        !( pLoLNode = LOL_COMPILER_NODE_GET(pChild) ) ||
        ( dwIdx = lol_compiler_function_add(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_ZERO) ) == LOL_OBJECT_NO_INDEX ||
        !( pFunc = llist_getitemAt(pCtx->pCompiler->pFunctions, dwIdx) )
    )
        return LoLCompileInternalError;

    if ( pFunc->dwFlags & LOL_FUNC_FLAG_DEFINED ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "duplicate function definition" );
        return LoLCompileCodeGenerationError;
    }

    memset( &ctx, LOL_ZERO, sizeof(ctx) );
    ctx.pCompiler = pCtx->pCompiler;
    ctx.pCode = pCtx->pCompiler->pCode;
    ctx.pLocals = llist_init();
    ctx.pLoops = lstack_init();
    ctx.dwFunctionIdx = dwIdx;
    if (!ctx.pLocals || !ctx.pLoops)
        goto FUNC_FAIL;

    dwIdx = (LoLDWord) llist_size( pCtx->pCompiler->pSymbols );
    pBody = LOL_NULL;

    for ( unsigned idx = 1; idx < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); idx++ ) {
        if (
            !(pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, idx)) ||
            !(pLoLNode = LOL_COMPILER_NODE_GET(pChild))
        )
            continue;

        if ( pLoLNode->kind == N_IDENT ) {
            if ( lol_compiler_param_add(&ctx, (LoLStr) pLoLNode->value) == LOL_OBJECT_NO_INDEX )
                goto FUNC_FAIL;
        }

        else if ( pLoLNode->kind == N_BLOCK )
            pBody = pChild;

        else
            goto FUNC_FAIL;
    }

    dwArity = ctx.dwNextLocal;
    if ( dwArity > UINT16_MAX ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "Function parameter count exceeds the object format limit" );
        goto FUNC_FAIL;
    }

    if ( !pBody ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "Function has no body!" );
        goto FUNC_FAIL;
    }

    pFunc->dwParameterCount = dwArity;
    pFunc->dwFirstParam = dwIdx;
    pFunc->wArity = (LoLWord) pFunc->dwParameterCount;
    dwIdx = llist_size( ctx.pCode );

    if ( lol_compiler_node_compile(&ctx, pBody) != LoLCompileSuccess )
        goto FUNC_FAIL;

    /* Implicitly emit a return instruction if the function doesn't explicitly end with one. (Sorry for this shitty code) */
    if (
        (
            !llist_size( ctx.pCode ) ||
            /* An empty function after a returning one fools this implicit return logic and will make the VM f*ck up the next function. */
            dwIdx == llist_size( ctx.pCode ) ||  
            LOL_COMPILER_INST_AT( (&ctx), llist_size(ctx.pCode) - 1 )->code != LOL_OP_RETURN
        ) &&
            (
                ( dwIdx = lol_compiler_constant_add(ctx.pCompiler, LOL_CONST_NOTHING, LOL_NULL, LOL_ZERO) ) == LOL_OBJECT_NO_INDEX ||
                lol_compiler_emit( &ctx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_CONSTANT ) != LoLCompileSuccess ||
                lol_compiler_emit( &ctx, LOL_OP_RETURN, LOL_ZERO, LOL_ZERO ) != LoLCompileSuccess
            )
    )
        goto FUNC_FAIL;

    if ( ctx.dwNextLocal > UINT16_MAX ) {
        lol_compiler_raise( ctx.pCompiler, pAstNode, "Function local count exceeds the object format limit" );
        goto FUNC_FAIL;
    }

    pFunc->dwCodeSize = LOL_COMPILER_CODE_OFFSET( llist_size(ctx.pCode) ) - pFunc->dwCodeOff;
    pFunc->wLocalCount = (LoLWord) ctx.dwNextLocal;
    pFunc->dwFlags |= LOL_FUNC_FLAG_DEFINED;
    lol_compiler_context_done( &ctx );
    return LoLCompileSuccess;

FUNC_FAIL:
    lol_compiler_context_done( &ctx );
    return LoLCompileInternalError;
}

static LoLBool lol_compiler_class_inherits(LoLCompiler *pCompiler, LoLDWord dwClsIdx, LoLDWord dwAncestorIdx, LoLDWord dwDepth) {
    LoLObjClass *pCls;
    LoLObjClassBase *pBase;
    LoLDWord dwValueA;
    LoLDWord dwValueB;

    if ( dwClsIdx == dwAncestorIdx )
        return LOL_TRUE;

    dwValueA = llist_size( pCompiler->pClasses );
    if ( dwDepth >= dwValueA || dwClsIdx >= dwValueA || dwAncestorIdx >= dwValueA )
        return LOL_FALSE;

    pCls = llist_getitemAt( pCompiler->pClasses, dwClsIdx );
    dwValueA = pCls->dwNumberOfBases;
    dwValueB = pCls->dwFirstBase;

    while ( dwValueA-- ) 
        if ( pBase = llist_getitemAt(pCompiler->pClassBases, dwValueB++) )
            if ( lol_compiler_class_inherits(pCompiler, pBase->dwClassIdx, dwAncestorIdx, dwDepth + 1) )
                return LOL_TRUE;
        
    return LOL_FALSE;
}

static LoLDWord lol_compiler_class_find(LoLCompiler *pCompiler, LoLStr szClsName, LoLDWord dwModuleIdx) {
    LoLDWord dwIdx;

    if ( (dwIdx = lol_compiler_symbol_find(pCompiler, szClsName, LOL_SYMBOL_CLASS, dwModuleIdx, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
        return LOL_OBJECT_NO_INDEX;

    for ( LoLObjClass *pCls = (LoLObjClass *) llist_getitem(pCompiler->pClasses); pCls; pCls = (LoLObjClass *) llist_next(pCompiler->pClasses) )
        if ( pCls->dwSymIdx == dwIdx )
            return (LoLDWord) pCompiler->pClasses->ulLastAccessedIdx;

    return LOL_OBJECT_NO_INDEX;
}

static LoLDWord lol_compiler_class_add(LoLCompiler *pCompiler, TreeNode *pAstNode, LoLDWord dwModuleIdx) {
    LoLNode *pLoLNode;
    LoLObjClass cls;
    LoLDWord dwIdx;

    if ( !pAstNode || !(pLoLNode = LOL_COMPILER_NODE_GET(pAstNode)) )
        return LOL_OBJECT_NO_INDEX;

    if ( (dwIdx = lol_compiler_symbol_add(pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_CLASS, (LoLDWord) llist_size(pCompiler->pClasses), dwModuleIdx, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
        return LOL_OBJECT_NO_INDEX;

    memset( &cls, LOL_ZERO, sizeof(LoLObjClass) );
    cls.dwSymIdx = dwIdx;
    cls.dwNameOff = lol_compiler_str_intern( pCompiler, (LoLStr) pLoLNode->value );
    cls.dwModuleIdx = dwModuleIdx;
    cls.dwFirstField = (LoLDWord) llist_size( pCompiler->pClassFields );
    cls.dwFirstMethod = (LoLDWord) llist_size( pCompiler->pClassMethods );
    cls.dwFirstBase = (LoLDWord) llist_size( pCompiler->pClassBases );
    cls.dwFirstInterface = (LoLDWord) llist_size( pCompiler->pClassInterfaces );
    dwIdx = LOL_OBJECT_NO_INDEX;

    for ( LoLObjClass *pCls = (LoLObjClass *) llist_getitem(pCompiler->pClasses); pCls; pCls = (LoLObjClass *) llist_next(pCompiler->pClasses) )
        if ( pCls->dwSymIdx == cls.dwSymIdx ) {
            if ( (pCls->dwFlags & LOL_CLASS_FLAG_DEFINED) || (((LoLDWord) pCompiler->flags) & LOL_COMPILER_STRICT) ) {
                lol_compiler_raise( pCompiler, pAstNode, "duplicate class declaration" );
                return LOL_OBJECT_NO_INDEX;
            }

            dwIdx = (LoLDWord) pCompiler->pClasses->ulLastAccessedIdx;
        }

    if ( dwIdx != LOL_OBJECT_NO_INDEX )
        return dwIdx;

    dwIdx = llist_size( pCompiler->pClasses );
    return LOL_COMPILER_LIST_PUSH( pCompiler->pClasses, cls ) ? dwIdx : LOL_OBJECT_NO_INDEX;
}

static LoLCompileStatus lol_compiler_class_base_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLNode *pLoLNode;
    LoLNode *pModuleNode;
    TreeNode *pTreeNode;
    LoLObjImport *pImport;
    LoLObjClassBase base;
    LoLDWord dwModuleIdx;
    LoLDWord dwSymIdx;
    LoLDWord dwIdx;

    if ( !pAstNode || !(pLoLNode = LOL_COMPILER_NODE_GET(pAstNode)) )
        return LoLCompileInternalError;

    pTreeNode = LOL_COMPILER_NODE_CHILD_AT( pAstNode, LOL_ZERO );

    /* A variable/global cannot be used as a local base class */
    if (
        !pTreeNode &&
        lol_compiler_global_find(
            pCtx->pCompiler,
            (LoLStr) pLoLNode->value
        ) != LOL_OBJECT_NO_INDEX
    ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "base class reference names a global variable, not a class" );
        return LoLCompileCodeGenerationError;
    }

    dwModuleIdx = LOL_ZERO;

    if ( pTreeNode ) { /* External base class. */
        pLoLNode = LOL_COMPILER_NODE_GET( pTreeNode );

        if ( !pLoLNode || pLoLNode->kind != N_PATH )
            return LoLCompileParsingError;

        if ( (dwModuleIdx = lol_compiler_module_find(pCtx->pCompiler, (LoLStr) pLoLNode->value)) == LOL_OBJECT_NO_INDEX ) {
            lol_compiler_raise( pCtx->pCompiler, pAstNode, "unknown imported module in base-class reference" );
            return LoLCompileCodeGenerationError;
        }

        if (
            ( dwIdx = lol_compiler_import_add(pCtx->pCompiler, (LoLStr) LOL_COMPILER_NODE_GET(pAstNode)->value, LOL_SYMBOL_CLASS, dwModuleIdx ) ) == LOL_OBJECT_NO_INDEX ||
            !( pImport = (LoLObjImport *) llist_getitemAt(pCtx->pCompiler->pImports, dwIdx) )
        )
            return LoLCompileInternalError;

        dwSymIdx = pImport->dwSymIdx;
    }

    else {
        if ( (dwSymIdx = lol_compiler_symbol_add(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_CLASS, (LoLDWord) llist_size(pCtx->pCompiler->pClasses), LOL_ZERO, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
            return LoLCompileInternalError;
    }

    dwIdx = LOL_OBJECT_NO_INDEX;

    for ( LoLObjClass *pCls = (LoLObjClass *) llist_getitem(pCtx->pCompiler->pClasses); pCls; pCls = (LoLObjClass *) llist_next(pCtx->pCompiler->pClasses) )
        if ( pCls->dwSymIdx == dwSymIdx ) { 
            dwIdx = (LoLDWord) pCtx->pCompiler->pClasses->ulLastAccessedIdx;
            break;
        }

    if ( dwIdx == LOL_OBJECT_NO_INDEX ) 
        if ( (dwIdx = lol_compiler_class_add(pCtx->pCompiler, pAstNode, dwModuleIdx)) == LOL_OBJECT_NO_INDEX )
            return LoLCompileInternalError;

    base.dwClassIdx = dwIdx;
    return LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pClassBases, base ) ? LoLCompileSuccess : LoLCompileInternalError;
}

static LoLCompileStatus lol_compiler_class_ifaceref_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLNode *pLoLNode;
    LoLNode *pModuleNode;
    TreeNode *pTreeNode;
    LoLObjImport *pImport;
    LoLObjInterface iface;
    LoLObjClassInterface ref;
    LoLDWord dwSymIdx;
    LoLDWord dwModuleIdx;
    LoLDWord dwIdx;

    if ( !pAstNode || !(pLoLNode = LOL_COMPILER_NODE_GET(pAstNode)) )
        return LoLCompileInternalError;

    pTreeNode = LOL_COMPILER_NODE_CHILD_AT( pAstNode, LOL_ZERO );

    /* Reject a global variable used as a local interface. */
    if (
        !pTreeNode &&
        lol_compiler_global_find(
            pCtx->pCompiler,
            (LoLStr)pLoLNode->value
        ) != LOL_OBJECT_NO_INDEX
    ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "interface reference names a global variable, not an interface" );
        return LoLCompileCodeGenerationError;
    }

    dwModuleIdx = LOL_ZERO;

    if ( pTreeNode ) {
        pModuleNode = LOL_COMPILER_NODE_GET( pTreeNode );

        if ( !pModuleNode || pModuleNode->kind != N_PATH )
            return LoLCompileParsingError;

        if (
            (
                dwModuleIdx = lol_compiler_module_find( pCtx->pCompiler, (LoLStr) pModuleNode->value )
            ) == LOL_OBJECT_NO_INDEX
        ) {
            lol_compiler_raise( pCtx->pCompiler, pAstNode, "unknown imported module in interface reference" );
            return LoLCompileCodeGenerationError;
        }

        if (
            (
                dwIdx = lol_compiler_import_add( pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_INTERFACE, dwModuleIdx )
            ) == LOL_OBJECT_NO_INDEX ||
            ! (
                pImport = (LoLObjImport *)llist_getitemAt( pCtx->pCompiler->pImports, dwIdx )
            )
        ) 
            return LoLCompileInternalError;

        dwSymIdx = pImport->dwSymIdx;
    }

    else {
        if ( (dwSymIdx = lol_compiler_symbol_add(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_INTERFACE, (LoLDWord) llist_size(pCtx->pCompiler->pInterfaces), LOL_ZERO, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
            return LoLCompileInternalError;
    }

    dwIdx = LOL_OBJECT_NO_INDEX;

    for ( LoLObjInterface *pIFace = (LoLObjInterface *) llist_getitem(pCtx->pCompiler->pInterfaces); pIFace; pIFace = (LoLObjInterface *) llist_next(pCtx->pCompiler->pInterfaces) ) 
        if ( pIFace->dwSymIdx == dwSymIdx ) { 
            dwIdx = (LoLDWord) pCtx->pCompiler->pInterfaces->ulLastAccessedIdx;
            break;
        }

    if ( dwIdx == LOL_OBJECT_NO_INDEX ) {
        memset( &iface, LOL_ZERO, sizeof(LoLObjInterface) );
        iface.dwSymIdx = dwSymIdx;
        iface.dwNameOff = lol_compiler_str_intern( pCtx->pCompiler, (LoLStr) pLoLNode->value );
        iface.dwFirstMethod = (LoLDWord) llist_size( pCtx->pCompiler->pInterfaceMethods );
        dwIdx = (LoLDWord) llist_size( pCtx->pCompiler->pInterfaces );
        if (
            iface.dwNameOff == LOL_OBJECT_NO_INDEX ||
            !LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pInterfaces, iface )
        )
            return LoLCompileInternalError;
    }

    ref.dwInterfaceIdx = dwIdx;
    return LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pClassInterfaces, ref ) ? LoLCompileSuccess : LoLCompileInternalError;
}

static LoLCompileStatus lol_compiler_class_field_compile(LoLCompileContext *pCtx, TreeNode *pAstNode, LoLDWord dwOwner) {
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLObjClassField field;

    if ( !pAstNode || !(pLoLNode = LOL_COMPILER_NODE_GET(pAstNode)) )
        return LoLCompileInternalError;

    field.dwNameOff = lol_compiler_str_intern( pCtx->pCompiler, (LoLStr) pLoLNode->value );
    field.dwFlags = (LoLDWord) pLoLNode->op_kind;
    field.dwOwnerClassIdx = dwOwner;
    field.dwTypeIdx = LOL_ZERO;
    field.dwInitializerIdx = LOL_OBJECT_NO_INDEX;

    if (
        ( pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) ) &&
        ( pLoLNode = LOL_COMPILER_NODE_GET(pChild) )
    )
        if ( (field.dwInitializerIdx = lol_compiler_constant_lit(pCtx->pCompiler, pChild)) == LOL_OBJECT_NO_INDEX ) {
            lol_compiler_raise( pCtx->pCompiler, pChild,  "class field initializers must currently be literals" );
            return LoLCompileInternalError;
        }

    return LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pClassFields, field ) ? LoLCompileSuccess : LoLCompileInternalError;
    
}

static LoLDWord lol_compiler_class_method_find(LoLCompiler *pCompiler, LoLDWord dwOwnerIdx, LoLStr szMethodName, LoLDWord *pdwFlags) {
    LoLObjClass *pCls;
    LoLObjClassBase *pBase;
    LoLObjClassMethod *pMethod;
    LoLDWord n, n1, n2;

    if ( !(pCls = llist_getitemAt(pCompiler->pClasses, dwOwnerIdx)) )
        return LOL_FALSE;

    n = pCls->dwNumberOfMethods;

    for (
        pMethod = (LoLObjClassMethod *) llist_getitemAt( pCompiler->pClassMethods, pCls->dwFirstMethod ); 
        pMethod && n--; 
        pMethod = (LoLObjClassMethod *) llist_next( pCompiler->pClassMethods )
    )
        if ( lol_compiler_str_2off(pCompiler, szMethodName) == pMethod->dwNameOff ) {
            if ( pdwFlags )
                ( *pdwFlags ) = pMethod->dwFlags;

            return pMethod->dwFuncIdx;
        }

    /* We didn't find the method, may be it an inherited method from base classes */
    if ( pCls = (LoLObjClass *) llist_getitemAt(pCompiler->pClasses, dwOwnerIdx) )
        for ( n1 = pCls->dwFirstBase, n = pCls->dwNumberOfBases; n--; n1++ )
            if (
                ( pBase = (LoLObjClassBase *) llist_getitemAt(pCompiler->pClassBases, n1) ) &&
                ( n2 = lol_compiler_class_method_find(pCompiler, pBase->dwClassIdx, szMethodName, pdwFlags) ) != LOL_OBJECT_NO_INDEX
            )
                return n2;

    return LOL_OBJECT_NO_INDEX;
}

static LoLCompileStatus lol_compiler_class_method_compile(LoLCompileContext *pCtx, TreeNode *pAstNode, LoLDWord dwOwner) {
    TreeNode *pChild;
    TreeNode *pBody;
    LoLNode *pLoLNode;
    LoLChr cName[BUFSIZ];
    LoLObjClassMethod method;
    LoLObjFunc *pFunc;
    LoLDWord dwArity;
    LoLDWord dwIdx;
    LoLCompileContext ctx;

    memset( &method, LOL_ZERO, sizeof(LoLObjClassMethod) );

    /* ClsName.MethodName */
    snprintf( cName, BUFSIZ, "%s.%s", (LoLCStr) LOL_COMPILER_NODE_GET(pAstNode->pParent)->value, (LoLCStr) LOL_COMPILER_NODE_GET(pAstNode)->value );

    if (
        !( pLoLNode = LOL_COMPILER_NODE_GET(pAstNode) ) ||
        ( method.dwFuncIdx = lol_compiler_function_add(pCtx->pCompiler, (LoLStr) cName, LOL_ZERO) ) == LOL_OBJECT_NO_INDEX ||
        !( pFunc = llist_getitemAt(pCtx->pCompiler->pFunctions, method.dwFuncIdx) )
    ) 
        return LoLCompileInternalError;
    
    if ( pFunc->dwFlags & LOL_FUNC_FLAG_DEFINED ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "duplicate method definition" );
        return LoLCompileCodeGenerationError;
    }

    method.dwOwnerClassIdx = dwOwner;
    method.dwFlags = (LoLDWord) pLoLNode->op_kind;
    if ( (method.dwNameOff = lol_compiler_str_intern(pCtx->pCompiler, (LoLStr) pLoLNode->value)) == LOL_OBJECT_NO_INDEX )
        return LoLCompileInternalError;

    pFunc->dwFlags |= LOL_FUNC_FLAG_METHOD;
    pFunc->dwFlags |= ((method.dwFlags & LOL_MOD_STATIC) ? LOL_FUNC_FLAG_STATIC : LOL_ZERO) | ((method.dwFlags & LOL_MOD_ABSTRACT) ? LOL_FUNC_FLAG_ABSTRACT : LOL_ZERO);

    if ( pFunc->dwFlags & LOL_FUNC_FLAG_ABSTRACT ) {

        memset( &ctx, LOL_ZERO, sizeof(ctx) );
        ctx.pCompiler = pCtx->pCompiler;
        ctx.pLocals = llist_init();
        ctx.dwFunctionIdx = method.dwFuncIdx;
        if ( !ctx.pLocals )
            return LoLCompileInternalError;

        pFunc->dwFirstParam = (LoLDWord) llist_size( pCtx->pCompiler->pSymbols );

        if ( lol_compiler_param_add(&ctx, (pFunc->dwFlags & LOL_FUNC_FLAG_STATIC) ? "cls": "this") == LOL_OBJECT_NO_INDEX )
            goto ABSTRACT_FAIL;

        if ( !(pFunc->dwFlags & LOL_FUNC_FLAG_STATIC) ) {
            if ( lol_compiler_param_add(&ctx, "base") == LOL_OBJECT_NO_INDEX )
                goto ABSTRACT_FAIL;
        }

        for ( unsigned i = LOL_ZERO; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ ) 
            if (
                ( pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, i) ) &&
                ( pLoLNode = LOL_COMPILER_NODE_GET(pChild) ) &&
                pLoLNode->kind == N_IDENT
            )
                if ( lol_compiler_param_add(&ctx, (LoLStr) pLoLNode->value) == LOL_OBJECT_NO_INDEX )
                    goto ABSTRACT_FAIL;

        dwArity = ctx.dwNextLocal;
        if ( dwArity > UINT16_MAX ) {
            lol_compiler_raise( pCtx->pCompiler, pAstNode, "Method parameter count exceeds the object format limit" );
            goto ABSTRACT_FAIL;
        }

        pFunc->wArity = (LoLWord) dwArity;
        pFunc->wLocalCount = (LoLWord) dwArity;
        pFunc->dwParameterCount = dwArity;
        pFunc->dwCodeOff = LOL_OBJECT_NO_INDEX;
        pFunc->dwCodeSize = 0;
        pFunc->dwFlags |= LOL_FUNC_FLAG_ABSTRACT | LOL_FUNC_FLAG_DEFINED;
        lol_compiler_context_done( &ctx );

        return LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pClassMethods, method ) ? LoLCompileSuccess : LoLCompileInternalError;

ABSTRACT_FAIL:
        lol_compiler_context_done( &ctx );
        return LoLCompileInternalError;
    }

    memset( &ctx, LOL_ZERO, sizeof(ctx) );
    ctx.pCompiler = pCtx->pCompiler;
    ctx.pCode = pCtx->pCompiler->pCode;
    ctx.pLocals = llist_init();
    ctx.pLoops = lstack_init();
    ctx.bMethod = LOL_TRUE;
    ctx.bStaticMethod = (LoLBool) ( method.dwFlags & LOL_MOD_STATIC );
    ctx.dwFunctionIdx = method.dwFuncIdx;
    if (!ctx.pLocals || !ctx.pLoops)
        goto METHOD_FAIL;

    dwIdx = (LoLDWord) llist_size( pCtx->pCompiler->pSymbols );
    pBody = LOL_NULL;

    if ( lol_compiler_param_add(&ctx, (pFunc->dwFlags & LOL_FUNC_FLAG_STATIC) ? "cls": "this") == LOL_OBJECT_NO_INDEX )
        goto METHOD_FAIL;

    if ( !(pFunc->dwFlags & LOL_FUNC_FLAG_STATIC) ) {
        if ( lol_compiler_param_add(&ctx, "base") == LOL_OBJECT_NO_INDEX )
            goto METHOD_FAIL;
    }

    for ( unsigned idx = LOL_ZERO; idx < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); idx++ ) {
        if (
            !(pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, idx)) ||
            !(pLoLNode = LOL_COMPILER_NODE_GET(pChild))
        )
            continue;

        if ( pLoLNode->kind == N_IDENT ) {
            if ( lol_compiler_param_add(&ctx, (LoLStr) pLoLNode->value) == LOL_OBJECT_NO_INDEX )
                goto METHOD_FAIL;
        }

        else if ( pLoLNode->kind == N_BLOCK )
            pBody = pChild;

        else
            goto METHOD_FAIL;
    }

    dwArity = ctx.dwNextLocal;
    if ( dwArity > UINT16_MAX ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "Method parameter count exceeds the object format limit" );
        goto METHOD_FAIL;
    }

    if ( !pBody ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "Method has no body!" );
        goto METHOD_FAIL;
    }

    pFunc->dwParameterCount = dwArity;
    pFunc->dwFirstParam = dwIdx;
    pFunc->wArity = (LoLWord) pFunc->dwParameterCount;
    dwIdx = llist_size( ctx.pCode );

    if ( lol_compiler_node_compile(&ctx, pBody) != LoLCompileSuccess )
        goto METHOD_FAIL;

    /* Implicitly emit a return instruction if the method doesn't explicitly end with one. (Sorry for this shitty code) */
    if (
        (
            !llist_size( ctx.pCode ) || 
            dwIdx == llist_size( ctx.pCode ) ||
            LOL_COMPILER_INST_AT( (&ctx), llist_size(ctx.pCode) - 1 )->code != LOL_OP_RETURN
        ) &&
            (
                /* Return `this` (or `cls` for static methods) object if the method has no return */
                ( dwIdx = lol_compiler_local_find(&ctx, (pFunc->dwFlags & LOL_FUNC_FLAG_STATIC) ? "cls" : "this") ) == LOL_OBJECT_NO_INDEX ||
                lol_compiler_emit( &ctx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_LOCAL ) != LoLCompileSuccess ||
                lol_compiler_emit( &ctx, LOL_OP_RETURN, LOL_ZERO, LOL_ZERO ) != LoLCompileSuccess
            )
    )
        goto METHOD_FAIL;

    if ( ctx.dwNextLocal > UINT16_MAX ) {
        lol_compiler_raise( ctx.pCompiler, pAstNode, "Method local count exceeds the object format limit" );
        goto METHOD_FAIL;
    }

    pFunc->dwCodeSize = LOL_COMPILER_CODE_OFFSET( llist_size(ctx.pCode) ) - pFunc->dwCodeOff;
    pFunc->wLocalCount = (LoLWord) ctx.dwNextLocal;
    pFunc->dwFlags |= LOL_FUNC_FLAG_DEFINED;
    lol_compiler_context_done( &ctx );
    return LOL_COMPILER_LIST_PUSH( pCtx->pCompiler->pClassMethods, method ) ? LoLCompileSuccess : LoLCompileInternalError;

METHOD_FAIL:

    lol_compiler_context_done( &ctx );
    return LoLCompileInternalError;
}

static LoLCompileStatus lol_compiler_class_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLObjClass *pCls;
    LoLDWord dwIdx;
    LoLCompileStatus s;

    if (
        !pAstNode || 
        ( dwIdx = lol_compiler_class_add(pCtx->pCompiler, pAstNode, LOL_ZERO) ) == LOL_OBJECT_NO_INDEX ||
        !( pCls = (LoLObjClass *) llist_getitemAt(pCtx->pCompiler->pClasses, dwIdx) )
    )
        return LoLCompileInternalError; 

    pCls->dwFlags = LOL_CLASS_FLAG_DEFINED;       

    for ( unsigned i = LOL_ZERO; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ ) {
        if (
            ( pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, i) ) &&
            ( pLoLNode = LOL_COMPILER_NODE_GET(pChild) )
        ) {
            if ( pLoLNode->kind == N_BASE_CLASS ) {
                if ( (s = lol_compiler_class_base_compile(pCtx, pChild)) != LoLCompileSuccess )
                    return s;

                pCls->dwNumberOfBases++;
            }

            else if ( pLoLNode->kind == N_IFACE_REF ) {
                if ( (s = lol_compiler_class_ifaceref_compile(pCtx, pChild)) != LoLCompileSuccess )
                    return s;

                pCls->dwNumberOfInterfaces++;
            }

            else if ( pLoLNode->kind == N_FIELD ) {
                if ( (s = lol_compiler_class_field_compile(pCtx, pChild, dwIdx)) != LoLCompileSuccess )
                    return s;

                pCls->dwNumberOfFields++;
            }

            else if ( pLoLNode->kind == N_METHOD ) {
                if ( (s = lol_compiler_class_method_compile(pCtx, pChild, dwIdx)) != LoLCompileSuccess )
                    return s;

                if ( ((LoLDWord) pLoLNode->op_kind) & LOL_MOD_ABSTRACT )
                    pCls->dwFlags |= LOL_CLASS_FLAG_ABSTRACT;

                pCls->dwNumberOfMethods++;
            }
        }
    }

    return LoLCompileSuccess ;
}

static LoLCompileStatus lol_compiler_iface_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLObjInterface iface;
    LoLObjInterfaceMethod method;
    LoLDWord dwIdx;

    if ( !pAstNode || !(pLoLNode = LOL_COMPILER_NODE_GET(pAstNode)) )
        return LoLCompileInternalError;

    if ( (dwIdx = lol_compiler_symbol_add(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_INTERFACE, (LoLDWord) llist_size(pCtx->pCompiler->pInterfaces), LOL_ZERO, LOL_ZERO, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
        return LoLCompileInternalError;

    iface.dwSymIdx = dwIdx;
    iface.dwNameOff = lol_compiler_str_intern( pCtx->pCompiler, (LoLStr) pLoLNode->value );
    iface.dwFlags = LOL_INTERFACE_FLAG_DEFINED;
    iface.dwFirstMethod = (LoLDWord) llist_size( pCtx->pCompiler->pInterfaceMethods );
    iface.dwNumberOfMethods = LOL_ZERO;

    /* Check if this ifaces duplicated */
    for ( LoLObjInterface *pIFace = (LoLObjInterface *) llist_getitem(pCtx->pCompiler->pInterfaces); pIFace; pIFace = (LoLObjInterface *) llist_next(pCtx->pCompiler->pInterfaces) )
        if ( pIFace->dwSymIdx == iface.dwSymIdx && (pIFace->dwFlags & LOL_INTERFACE_FLAG_DEFINED) ) {
            lol_compiler_raise( pCtx->pCompiler, pAstNode, "duplicate interface declaration" );
            return LoLCompileCodeGenerationError;
        }

    /* Iterate over iface methods */
    for ( unsigned i = 0; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ ) 
        if (
            ( pChild = LOL_COMPILER_NODE_CHILD_AT(pAstNode, i) ) &&
            ( pLoLNode = LOL_COMPILER_NODE_GET(pChild) ) &&
            pLoLNode->kind == N_METHOD
        ) {
            if ( LOL_COMPILER_NODE_CHILD_COUNT(pChild) > UINT16_MAX ) {
                lol_compiler_raise( pCtx->pCompiler, pChild, "interface method parameter count exceeds the object format limit" );
                return LoLCompileCodeGenerationError;
            }

            method.dwNameOff = lol_compiler_str_intern( pCtx->pCompiler, (LoLStr) pLoLNode->value );
            method.dwFlags = (LoLDWord) pLoLNode->op_kind;
            method.wParameterCount = (LoLWord) LOL_COMPILER_NODE_CHILD_COUNT( pChild );
            if ( !LOL_COMPILER_LIST_PUSH(pCtx->pCompiler->pInterfaceMethods, method) )
                return LoLCompileInternalError;

            iface.dwNumberOfMethods++;
        }

    return LOL_COMPILER_LIST_PUSH(pCtx->pCompiler->pInterfaces, iface) ? LoLCompileSuccess : LoLCompileCodeGenerationError;
}

static LoLBool lol_compiler_oop_class_visit(LoLCompiler *pCompiler, LoLDWord dwClsIdx, LoLByte *vVisitTable) {
    LoLObjClass *pCls;
    LoLObjClassBase *pBase;
    LoLDWord dwBaseIdx;
    LoLDWord n;

    if ( dwClsIdx >= llist_size(pCompiler->pClasses) )
        return LOL_FALSE;

    if ( vVisitTable[dwClsIdx] == 1 ) {
        lol_compiler_raise( pCompiler, LOL_NULL, "cyclic class inheritance is not allowed" );
        return LOL_FALSE;
    }

    if ( !vVisitTable[dwClsIdx] ) {
        vVisitTable[ dwClsIdx ]++;
        pCls = (LoLObjClass *) llist_getitemAt( pCompiler->pClasses, dwClsIdx );
        dwBaseIdx = pCls->dwFirstBase;
        n = pCls->dwNumberOfBases;

        while ( n-- ) {
            pBase = (LoLObjClassBase *) llist_getitemAt( pCompiler->pClassBases, dwBaseIdx++ );
            if ( !lol_compiler_oop_class_visit(pCompiler, pBase->dwClassIdx, vVisitTable) )
                return LOL_FALSE;
        }
    }

    vVisitTable[ dwClsIdx ]++;
    return LOL_TRUE;
}

static LoLBool lol_compiler_oop_inherit_validate(LoLCompiler *pCompiler) {
    LoLByte *vVisitTable;
    LoLDWord dwCount;
    LoLBool bState;

    dwCount = (LoLDWord) llist_size( pCompiler->pClasses );
    bState = LOL_FALSE;

    if ( vVisitTable = (LoLByte *) calloc(dwCount, sizeof(LoLByte)) ) {
        while ( dwCount-- )
            if ( !lol_compiler_oop_class_visit(pCompiler, dwCount, vVisitTable) )
                break;

        free( vVisitTable );
        bState = (LoLBool) ( ~dwCount ) == LOL_ZERO;
    }

    return bState;
}

/* Marks classes as abstract when they inherit unresolved abstract methods, 
    then prevents attempts to instantiate abstract classes. */
static LoLBool lol_compiler_oop_abstract_classes_validate(LoLCompiler *pCompiler) {
    List *aCodeLists[] = { pCompiler->pMainCode, pCompiler->pCode };
    List *pCode;
    LoLObjClass *pCls;
    LoLObjClassMethod *pMethod;
    LoLDWord dwIdxA;
    LoLDWord dwIdxB;
    LoLDWord dwValue;

    for ( dwIdxA = LOL_ZERO; dwIdxA < llist_size(pCompiler->pClasses); dwIdxA++ ) 
        if ( pCls = llist_getitemAt(pCompiler->pClasses, dwIdxA) )
            for ( dwIdxB = LOL_ZERO; dwIdxB < llist_size(pCompiler->pClassMethods); dwIdxB++ ) 
                if (
                    ( pMethod = (LoLObjClassMethod *) llist_getitemAt(pCompiler->pClassMethods, dwIdxB) ) &&
                    ( pMethod->dwFlags & LOL_MOD_ABSTRACT ) && 
                    lol_compiler_class_inherits( pCompiler, dwIdxA, pMethod->dwOwnerClassIdx, LOL_ZERO ) &&
                    lol_compiler_class_method_find(pCompiler, dwIdxA, lol_compiler_str_atoff(pCompiler, pMethod->dwNameOff), &dwValue) != LOL_OBJECT_NO_INDEX &&
                    ( dwValue & LOL_MOD_ABSTRACT )
                ) 
                    pCls->dwFlags |= LOL_CLASS_FLAG_ABSTRACT;
       
                    
    dwIdxA = sizeof( aCodeLists ) / sizeof( List * );

    while ( dwIdxA-- ) {
        pCode = *( aCodeLists + dwIdxA );

        for (
            LoLObjInst *pInst = (LoLObjInst *) llist_getitem( pCode );
            pInst;
            pInst = (LoLObjInst *) llist_next( pCode )
        )
            if ( pInst->code == LOL_OP_NEW_CLASS ) {
                if ( pInst->dwOperandA >= llist_size(pCompiler->pClasses) )
                    return LOL_FALSE;

                if ( ((LoLObjClass *) llist_getitemAt(pCompiler->pClasses, pInst->dwOperandA))->dwFlags & LOL_CLASS_FLAG_ABSTRACT ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "cannot instantiate an abstract class" );
                    return LOL_FALSE;
                }
            }
    }
    
    return LOL_TRUE;
}

/* Verifies that classes correctly implement all methods required by
    their interfaces, including visibility, abstractness, and parameter count. */
static LoLBool lol_compiler_oop_iface_ref_validate(LoLCompiler *pCompiler) {
    LoLObjClass *pCls;
    LoLObjInterface *pIFace;
    LoLObjClassInterface *pRef;
    LoLObjInterfaceMethod *pRequired;
    LoLObjFunc *pFunc;
    LoLStr szMethodName;
    LoLDWord dwIdx;
    LoLDWord dwFlags;
    LoLDWord dwVisibility;

    for ( LoLDWord dwClsIdx = LOL_ZERO; dwClsIdx < llist_size(pCompiler->pClasses); dwClsIdx++ ) {

        if ( !(pCls = (LoLObjClass *) llist_getitemAt(pCompiler->pClasses, dwClsIdx)) )
            return LOL_FALSE;

        for ( LoLDWord dwIdxA = LOL_ZERO; dwIdxA < pCls->dwNumberOfInterfaces; dwIdxA++ ) {
            
            if ( 
                !( pRef = (LoLObjClassInterface *) llist_getitemAt(pCompiler->pClassInterfaces, pCls->dwFirstInterface + dwIdxA) ) ||
                !( pIFace = (LoLObjInterface *) llist_getitemAt(pCompiler->pInterfaces, pRef->dwInterfaceIdx) )
             )
                return LOL_FALSE;

            for ( LoLDWord dwIdxB = LOL_ZERO; dwIdxB < pIFace->dwNumberOfMethods; dwIdxB++ ) {

                if (
                    !( pRequired = (LoLObjInterfaceMethod *) llist_getitemAt(pCompiler->pInterfaceMethods, pIFace->dwFirstMethod + dwIdxB) ) ||
                    !( szMethodName = lol_compiler_str_atoff(pCompiler, pRequired->dwNameOff) )
                )
                    return LOL_FALSE;

                dwFlags = LOL_ZERO;
                if ( (dwIdx = lol_compiler_class_method_find(pCompiler, dwClsIdx, szMethodName, &dwFlags)) == LOL_OBJECT_NO_INDEX ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "class does not implement interface method" );
                    return LOL_FALSE;
                }

                if ( !(pFunc = (LoLObjFunc *) llist_getitemAt(pCompiler->pFunctions, dwIdx)) )
                    return LOL_FALSE;

                if ( dwFlags & LOL_MOD_ABSTRACT ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "interface method implementation cannot be abstract" );
                    return LOL_FALSE;
                }

                /* Interface methods are public unless explicitly declared otherwise. */
                dwVisibility = pRequired->dwFlags & (LOL_MOD_HIDDEN | LOL_MOD_GUARDED | LOL_MOD_EXPOSED);
                if ( !dwVisibility )
                    dwVisibility = LOL_MOD_EXPOSED;

                if (
                    ( (dwVisibility & LOL_MOD_EXPOSED) && !(dwFlags & LOL_MOD_EXPOSED) ) ||
                    ( (dwVisibility & LOL_MOD_GUARDED) && !(dwFlags & (LOL_MOD_GUARDED | LOL_MOD_EXPOSED)) )
                ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "interface method implementation has incompatible visibility" );
                    return LOL_FALSE;
                }

                if ( (dwFlags & LOL_MOD_STATIC) != (pRequired->dwFlags & LOL_MOD_STATIC) ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "interface method implementation has incompatible static modifier" );
                    return LOL_FALSE;
                }

                /* Class methods include implicit parameters (this/base or cls). */
                if ( pFunc->dwParameterCount != (LoLDWord) pRequired->wParameterCount + ((dwFlags & LOL_MOD_STATIC) ? 1 : 2) ) {
                    lol_compiler_raise( pCompiler, LOL_NULL, "interface method implementation has incompatible parameter count" );
                    return LOL_FALSE;
                }
            }
        }
    }

    return LOL_TRUE;
}

static LoLBool lol_compiler_oop_validate(LoLCompiler *pCompiler) {
    return lol_compiler_oop_inherit_validate( pCompiler ) && 
            lol_compiler_oop_iface_ref_validate( pCompiler ) &&
            lol_compiler_oop_abstract_classes_validate( pCompiler );
            
}

static LoLCompileStatus lol_compiler_call_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pCallee;
    TreeNode *pChildA, *pChildB; 
    LoLNode *pLoLNode;
    LoLDWord dwArgc;
    LoLDWord dwIdxA, dwIdxB;
    LoLCompileStatus s;

    if (
        !( pCallee = LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) ) ||
        !( pLoLNode = LOL_COMPILER_NODE_GET(pCallee) )
    )
        return LoLCompileParsingError;

    dwArgc = LOL_COMPILER_NODE_CHILD_COUNT( pAstNode ) - 1;

    if ( pLoLNode->kind == N_IDENT ) {
        /*
        * We support indirect function calls through variables ( e.g., var = func; var() ).
        * In the future, we might also support constructs such as lambda expressions.
        * For now, defer variable handling to the indirect-call logic below.
        */
        if ( !lol_compiler_variable_check(pCtx, (LoLStr) pLoLNode->value) ) {
            if ( (dwIdxA = lol_compiler_function_find(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_ZERO)) != LOL_OBJECT_NO_INDEX ) {
                LOL_COMPILER_CALL( pCtx, pAstNode, dwArgc, LOL_ZERO, dwIdxA, s );
                return s;
            }

            /* Class Object Instantiation ( e.g., obj = LoLClass() ) */
            if ( (dwIdxA = lol_compiler_class_find(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_ZERO)) != LOL_OBJECT_NO_INDEX ) {
                for ( unsigned i = 1; i <= dwArgc; i++ )
                    if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, i))) != LoLCompileSuccess )
                        return s;

                return lol_compiler_emit( pCtx, LOL_OP_NEW_CLASS, dwIdxA, dwArgc );
            }
        }

    }

    else if ( pLoLNode->kind == N_MEMBER ) {
        if (
            !( pChildA = LOL_COMPILER_NODE_CHILD_AT(pCallee, 0) ) ||
            !( pChildB = LOL_COMPILER_NODE_CHILD_AT(pCallee, 1) )
        )
            return LoLCompileParsingError;
        
        if (
            ( pLoLNode = LOL_COMPILER_NODE_GET(pChildA) ) &&
            pLoLNode->kind == N_IDENT && 
            LOL_COMPILER_NODE_GET( pChildB )->kind == N_IDENT &&
            !lol_compiler_variable_check( pCtx, (LoLStr) pLoLNode->value )
        ) {
            
            if (
                ( dwIdxA = lol_compiler_module_find(pCtx->pCompiler, pLoLNode->value) ) != LOL_OBJECT_NO_INDEX
            ) {
                
                if ( (dwIdxB = lol_compiler_import_add(pCtx->pCompiler, (LoLStr) LOL_COMPILER_NODE_GET(pChildB)->value, LOL_SYMBOL_MODULE, dwIdxA)) == LOL_OBJECT_NO_INDEX )
                    return LoLCompileInternalError;

                LOL_COMPILER_CALL( pCtx, pAstNode, dwArgc, dwIdxA, dwIdxB, s );
                return s;
            }

            /* Static Methods Calls ( LoLClass.instances_count() ) */
            if (
                ( dwIdxA = lol_compiler_class_find(pCtx->pCompiler, pLoLNode->value, LOL_ZERO) ) != LOL_OBJECT_NO_INDEX &&
                ( dwIdxB = lol_compiler_class_method_find(pCtx->pCompiler, dwIdxA, (LoLStr) LOL_COMPILER_NODE_GET(pChildB)->value, &dwIdxA) != LOL_OBJECT_NO_INDEX ) &&
                ( dwIdxA & LOL_MOD_STATIC )
            ) {
                LOL_COMPILER_CALL( pCtx, pAstNode, dwArgc, LOL_ZERO, dwIdxB, s );
                return s;
            }
        }
    }

    /* Emits Indirect Call */
    if ( (s = lol_compiler_node_compile(pCtx, pCallee)) != LoLCompileSuccess )
        return s;

    /* Compile function args */
    // for ( dwIdxA = 1; dwIdxA < dwArgc; dwIdxA++ )
    //     if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, dwIdxA))) != LoLCompileSuccess )
    //         return s;

    // return lol_compiler_emit( pCtx, LOL_OP_CALL, LOL_BYTECODE_INDIRECT_CALL, dwArgc );

    LOL_COMPILER_CALL( pCtx, pAstNode, dwArgc, LOL_BYTECODE_INDIRECT_CALL, dwArgc, s );
    return s;
}

static LoLCompileStatus lol_compiler_assign_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pTarget;
    LoLNode *pLoLNode;
    LoLStr szName;
    LoLDWord dwNameOff;
    LoLOpKind kind;
    LoLCompileStatus s;

    if (
        !(
            pAstNode &&
            (pTarget = LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0)) &&
            (pLoLNode = LOL_COMPILER_NODE_GET(pTarget))
        )
    ) 
        return LoLCompileInternalError;
    
    switch ( LOL_COMPILER_NODE_GET(pAstNode)->op_kind ) {
        case OP_ADD_ASSIGN: kind = OP_ADD; break;
        case OP_SUB_ASSIGN: kind = OP_SUB; break;
        case OP_MUL_ASSIGN: kind = OP_MUL; break;
        case OP_DIV_ASSIGN: kind = OP_DIV; break;
        case OP_MOD_ASSIGN: kind = OP_MOD; break;
        case OP_SHL_ASSIGN: kind = OP_BIT_SHL; break;
        case OP_SHR_ASSIGN: kind = OP_BIT_SHR; break;
        case OP_AND_ASSIGN: kind = OP_BIT_AND; break;
        case OP_XOR_ASSIGN: kind = OP_BIT_XOR; break;
        case OP_OR_ASSIGN:  kind = OP_BIT_OR; break;
        
        default: 
            kind = OP_NOTHING;
            break;
    }

    /* x = lol, x += lol_2, x ^= lol_3, and so on */
    if ( pLoLNode->kind == N_IDENT ) {
        szName = (LoLStr) pLoLNode->value;

        /* Load the identifier before applying the compound assignment. */
        if (
            kind != OP_NOTHING &&
            lol_compiler_identifier_load(pCtx, szName) != LoLCompileSuccess
        ) {
            lol_compiler_raise( pCtx->pCompiler, pTarget, "undefined identifier!" );
            return LoLCompileCodeGenerationError;
        }

        /* Compile the value */
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1))) != LoLCompileSuccess )
            return s;

        /* Emit compound assignment code */
        if (
            kind != OP_NOTHING &&
            (s = lol_compiler_emit(pCtx, lol_compiler_binary_opcode(kind), LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess
        )
            return LoLCompileCodeGenerationError;
            
        return lol_compiler_identifier_store( pCtx, szName );
    }

    /* l[0] = lol; m["k"] = lol */
    if ( pLoLNode->kind == N_INDEX ) {
        if ( LOL_COMPILER_NODE_CHILD_COUNT(pTarget) != 2 )
            return LoLCompileParsingError;

        if (
            (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pTarget, 0))) != LoLCompileSuccess ||
            (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pTarget, 1))) != LoLCompileSuccess
        )
            return s;

        /* Preserve the object and index so we can retrieve the current element value. */
        if (
            kind != OP_NOTHING &&
            (
                (s = lol_compiler_emit(pCtx, LOL_OP_DUP2, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess ||
                (s = lol_compiler_emit(pCtx, LOL_OP_GET_INDEX, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess
            )
        )
            return LoLCompileCodeGenerationError;

        /* New element value */
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1))) != LoLCompileSuccess )
            return s;

        if (
            kind != OP_NOTHING &&
            (s = lol_compiler_emit(pCtx, lol_compiler_binary_opcode(kind), LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess
        )
            return s;

        return lol_compiler_emit( pCtx, LOL_OP_SET_INDEX, LOL_ZERO, LOL_ZERO );
    }

    /* obj.member = lol */
    if ( pLoLNode->kind == N_MEMBER ) {
        /* Get the member identifier */
        if (
            !(pLoLNode = LOL_COMPILER_NODE_GET(LOL_COMPILER_NODE_CHILD_AT(pTarget, 1))) ||
            pLoLNode->kind != N_IDENT
        )
            return LoLCompileParsingError;

        if (
            (dwNameOff = lol_compiler_str_intern(pCtx->pCompiler, (LoLStr) pLoLNode->value)) == LOL_OBJECT_NO_INDEX
        )
            return LoLCompileInternalError;


        /* Member object */
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pTarget, 0))) != LoLCompileSuccess )
            return s;

        
        /* Preserve the member so we can retrieve the current element value. */
        if (
            kind != OP_NOTHING &&
            (
                (s = lol_compiler_emit(pCtx, LOL_OP_DUP, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess ||
                (s = lol_compiler_emit(pCtx, LOL_OP_GET_MEMBER, dwNameOff, LOL_ZERO)) != LoLCompileSuccess
            )
        )
            return LoLCompileCodeGenerationError;

        /* New element value */
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1))) != LoLCompileSuccess )
            return s;

        if (
            kind != OP_NOTHING &&
            (s = lol_compiler_emit(pCtx, lol_compiler_binary_opcode(kind), LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess
        )
            return s;

        return lol_compiler_emit( pCtx, LOL_OP_SET_MEMBER, dwNameOff, LOL_ZERO );
    }

    lol_compiler_raise( pCtx->pCompiler, pAstNode, "Invalid assignment target!" );
    return LoLCompileCodeGenerationError;
}

static LoLCompileStatus lol_compiler_compile_increment(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLNode *pLoLNode;
    LoLDWord dwIdx;
    LoLBool bInc;
    LoLBool bPre;

    if ( !(pAstNode && (pLoLNode = LOL_COMPILER_NODE_GET(pAstNode))) )
        return LoLCompileInternalError;

    bPre = ( pLoLNode->op_kind == OP_PRE_INC || pLoLNode->op_kind == OP_PRE_DEC );
    bInc = ( pLoLNode->op_kind == OP_PRE_INC || pLoLNode->op_kind == OP_POST_INC );

    pLoLNode = LOL_COMPILER_NODE_GET( LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) );

    if ( pLoLNode->kind != N_IDENT ) {
        lol_compiler_raise( pCtx->pCompiler, pAstNode, "increment/decrement is currently supported only for identifiers" );
        return LoLCompileCodeGenerationError;
    }

    if ( (dwIdx = lol_compiler_local_find(pCtx, (LoLStr) pLoLNode->value)) != LOL_OBJECT_NO_INDEX )
        return lol_compiler_emit(
            pCtx, 
            bInc ? LOL_OP_INC : LOL_OP_DEC, 
            dwIdx, 
            LOL_OPERAND_LOCAL | (bPre ? LOL_MODE_PREFIX : LOL_MODE_POSTFIX)
        );

    if ( (dwIdx = lol_compiler_global_find(pCtx->pCompiler, (LoLStr) pLoLNode->value)) != LOL_OBJECT_NO_INDEX )
        return lol_compiler_emit(
            pCtx, 
            bInc ? LOL_OP_INC : LOL_OP_DEC, 
            dwIdx, 
            LOL_OPERAND_GLOBAL | (bPre ? LOL_MODE_PREFIX : LOL_MODE_POSTFIX)
        );

    lol_compiler_raise( pCtx->pCompiler, pAstNode, "undefined variable increment!" );
    return LoLCompileCodeGenerationError;
}

static LoLCompileStatus lol_compiler_child_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    LoLCompileStatus s;

    for ( unsigned i = LOL_ZERO; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ )
        if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, i))) != LoLCompileSuccess )
            return s;

    return LoLCompileSuccess;
}

static LoLCompileStatus lol_compiler_node_compile(LoLCompileContext *pCtx, TreeNode *pAstNode) {
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLNode *pLoLNode2;
    LoLPtr pPtr;
    LoLCompileStatus s;
    LoLDWord dwIdx;
    LoLOpcode code;

    s = LoLCompileInternalError;

    if ( !(pAstNode && (pLoLNode = LOL_COMPILER_NODE_GET(pAstNode))) )
        return s;

    switch ( pLoLNode->kind ) {
        case N_PROGRAM:
            
        case N_BLOCK:
            
            for ( unsigned i = LOL_ZERO; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ ) {
                pChild = LOL_COMPILER_NODE_CHILD_AT( pAstNode, i );

                if ( (s = lol_compiler_node_compile(pCtx, pChild)) != LoLCompileSuccess )
                    return s;
                
                /* Get the hell rid of unused values on the stack to prevent unnecessary stack growth. */
                if (
                    ( pLoLNode = LOL_COMPILER_NODE_GET(pChild) ) &&
                    (
                        pLoLNode->kind == N_IDENT || pLoLNode->kind == N_CALL ||
                        pLoLNode->kind == N_MEMBER || pLoLNode->kind == N_INDEX ||
                        pLoLNode->kind == N_BINOP || pLoLNode->kind == N_UNOP ||
                        pLoLNode->kind == N_LIT_NOTHING || pLoLNode->kind == N_LIT_INT ||
                        pLoLNode->kind == N_LIT_FLOAT || pLoLNode->kind == N_LIT_BOOL ||
                        pLoLNode->kind == N_LIT_STRING || pLoLNode->kind == N_LIT_BYTES ||
                        pLoLNode->kind == N_LIT_LIST || pLoLNode->kind == N_LIT_MAP 
                    )
                ) {
                    if ( (s = lol_compiler_emit(pCtx, LOL_OP_POP, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess)
                        return s;
                }
            }

            return LoLCompileSuccess;

        case N_ASSIGN:
            return lol_compiler_assign_compile( pCtx, pAstNode );

        case N_EXPR_STMT:
            s = lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) );
            if ( s != LoLCompileSuccess )
                return s;
            return lol_compiler_emit( pCtx, LOL_OP_POP, LOL_ZERO, LOL_ZERO );

        case N_IF:
            return lol_compiler_if_compile( pCtx, pAstNode );

        case N_NEXT:
            if (
                ( pPtr = lstack_getitem(pCtx->pLoops) ) &&
                ( s = lol_compiler_emit(pCtx, LOL_OP_JUMP, ((LoLoop *) pPtr)->dwStartOff, LOL_ZERO) ) == LoLCompileSuccess
            )
                return s;

            return LoLCompileInternalError;
            
        case N_STOP:
            dwIdx = (LoLDWord) llist_size( pCtx->pCode );

            /* Jump operands will be patched later */
            if ( (s = lol_compiler_emit(pCtx, LOL_OP_JUMP, LOL_ZERO, LOL_ZERO)) != LoLCompileSuccess )
                return s;

            if (
                ( pPtr = lstack_getitem(pCtx->pLoops) ) &&
                LOL_COMPILER_LIST_PUSH(((LoLoop *) pPtr)->pBreaks, dwIdx)
            ) 
                return s; 

            return LoLCompileInternalError;

        case N_FOR:
            return lol_compiler_for_compile( pCtx, pAstNode );

        case N_WHILE:
            return lol_compiler_while_compile( pCtx, pAstNode );

        case N_TERNARY_COND:
            if ( LOL_COMPILER_NODE_CHILD_COUNT(pAstNode) != 3 )
                return LoLCompileParsingError;

            /* HACK: Borrowing the IF compiler. 
                Don't f*cking touch this unless you know what you're doing. */
            return lol_compiler_if_compile( pCtx, pAstNode );

        case N_NEED:
            pLoLNode = LOL_COMPILER_NODE_GET( LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO) );
            if ( !pLoLNode || pLoLNode->kind != N_PATH )
                return LoLCompileParsingError;

            return lol_compiler_module_add(pCtx->pCompiler, (LoLStr) pLoLNode->value) == LOL_OBJECT_NO_INDEX ? LoLCompileInternalError : LoLCompileSuccess;
        
        case N_FUNC_DEF:
            return lol_compiler_function_compile( pCtx, pAstNode );

        case N_RET:
            if ( LOL_COMPILER_NODE_CHILD_COUNT(pAstNode) ) {
                if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, LOL_ZERO))) != LoLCompileSuccess )
                    return s;
            }

            else {
                if ( (dwIdx = lol_compiler_constant_add(pCtx->pCompiler, LOL_CONST_NOTHING, LOL_NULL, LOL_ZERO)) == LOL_OBJECT_NO_INDEX )
                    return LoLCompileInternalError;

                if ( (s = lol_compiler_emit(pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_CONSTANT)) != LoLCompileSuccess )
                    return s;
            }

            return lol_compiler_emit( pCtx, LOL_OP_RETURN, LOL_ZERO, LOL_ZERO );

        case N_LIT_NOTHING:
        case N_LIT_BOOL:
        case N_LIT_INT:
        case N_LIT_FLOAT:
        case N_LIT_BYTES:
        case N_LIT_STRING:
            if ( (dwIdx = lol_compiler_constant_lit(pCtx->pCompiler, pAstNode)) == LOL_OBJECT_NO_INDEX ) {
                lol_compiler_raise( pCtx->pCompiler, pAstNode, "unable to add literal constant!" );
                return LoLCompileInternalError;
            }

            return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_CONSTANT );
            
        case N_LIT_LIST:
            if ( lol_compiler_constant_lit(pCtx->pCompiler, pAstNode) == LOL_OBJECT_NO_INDEX )
                return LoLCompileInternalError;

            if ( (s = lol_compiler_child_compile(pCtx, pAstNode)) != LoLCompileSuccess )
                return s;

            return lol_compiler_emit( pCtx, LOL_OP_BUILD_LIST, LOL_COMPILER_NODE_CHILD_COUNT(pAstNode), LOL_ZERO );
            
        case N_LIT_MAP:
            if ( lol_compiler_constant_lit(pCtx->pCompiler, pAstNode) == LOL_OBJECT_NO_INDEX )
                return LoLCompileInternalError;

            for ( unsigned i = LOL_ZERO; i < LOL_COMPILER_NODE_CHILD_COUNT(pAstNode); i++ )
                if ( (s = lol_compiler_child_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, i))) != LoLCompileSuccess )
                    return s;

            return lol_compiler_emit( pCtx, LOL_OP_BUILD_MAP, LOL_COMPILER_NODE_CHILD_COUNT(pAstNode), LOL_ZERO );

        case N_MAP_PAIR:
            return lol_compiler_child_compile( pCtx, pAstNode );

        case N_IDENT:
            pLoLNode = LOL_COMPILER_NODE_GET( pAstNode );
            
            if ( (dwIdx = lol_compiler_local_find(pCtx, (LoLStr) pLoLNode->value )) != LOL_OBJECT_NO_INDEX )
                return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_LOCAL );

            if ( (dwIdx = lol_compiler_global_find(pCtx->pCompiler, (LoLStr) pLoLNode->value )) != LOL_OBJECT_NO_INDEX )
                return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_GLOBAL );

            if ( (dwIdx = lol_compiler_class_find(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_ZERO )) != LOL_OBJECT_NO_INDEX )
                return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_CLASS );

            lol_compiler_raise( pCtx->pCompiler, pAstNode, "undefined identifier!" );
            return LoLCompileCodeGenerationError;

        case N_BINOP:
            pLoLNode = LOL_COMPILER_NODE_GET( pAstNode );
            code = lol_compiler_binary_opcode( pLoLNode->op_kind );
            if ( code == LOL_OP_HALT ) {
                lol_compiler_raise( pCtx->pCompiler, pAstNode, "unsupported binary operator!" );
                return LoLCompileCodeGenerationError;
            }

            return (
                lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0) ) == LoLCompileSuccess &&
                lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1) ) == LoLCompileSuccess &&
                lol_compiler_emit(pCtx, code, LOL_ZERO, LOL_ZERO) == LoLCompileSuccess
            ) ? LoLCompileSuccess : LoLCompileCodeGenerationError;

        case N_UNOP:
            if ( pLoLNode->op_kind == OP_PRE_INC || pLoLNode->op_kind == OP_PRE_DEC ||
                pLoLNode->op_kind == OP_POST_INC || pLoLNode->op_kind == OP_POST_DEC )
                return lol_compiler_compile_increment( pCtx, pAstNode );

            if ( (s = lol_compiler_node_compile(pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0))) != LoLCompileSuccess )
                return s;

            if (
                pLoLNode->op_kind != OP_NEG &&
                pLoLNode->op_kind != OP_NOT &&
                pLoLNode->op_kind != OP_BIT_NOT
            )
                return LoLCompileCodeGenerationError;

            return lol_compiler_emit(
                pCtx,
                pLoLNode->op_kind == OP_NEG ? LOL_OP_NEG : pLoLNode->op_kind == OP_NOT ? LOL_OP_NOT : LOL_OP_BIT_NOT,
                LOL_ZERO, LOL_ZERO
            );
            
        case N_CALL:
            return lol_compiler_call_compile( pCtx, pAstNode );

        case N_INDEX:
        return (
            lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0) ) == LoLCompileSuccess &&
            lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1) ) == LoLCompileSuccess &&
            lol_compiler_emit(pCtx, LOL_OP_GET_INDEX, LOL_ZERO, LOL_ZERO) == LoLCompileSuccess
        ) ? LoLCompileSuccess : LoLCompileCodeGenerationError;
        
        case N_MEMBER:
            pLoLNode = LOL_COMPILER_NODE_GET( LOL_COMPILER_NODE_CHILD_AT(pAstNode, 1) );
            if ( !pLoLNode || pLoLNode->kind != N_IDENT )
                return LoLCompileParsingError;

            if ( 
                (pLoLNode2 = LOL_COMPILER_NODE_GET(LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0))) &&
                pLoLNode2->kind == N_IDENT &&
                ( dwIdx = lol_compiler_module_find(pCtx->pCompiler, (LoLStr) pLoLNode2->value) ) != LOL_OBJECT_NO_INDEX
            ) {
                if ( (dwIdx = lol_compiler_import_add(pCtx->pCompiler, (LoLStr) pLoLNode->value, LOL_SYMBOL_UNKNOWN, dwIdx)) == LOL_OBJECT_NO_INDEX )
                    return LoLCompileInternalError;

                return lol_compiler_emit( pCtx, LOL_OP_LOAD, dwIdx, LOL_OPERAND_IMPORT );
            }
            
            if ( (dwIdx = lol_compiler_str_intern(pCtx->pCompiler, (LoLStr) pLoLNode->value)) == LOL_OBJECT_NO_INDEX )
                return LoLCompileInternalError;

            /* TODO: `base` is a special case needs to be handled */

            return (
                lol_compiler_node_compile( pCtx, LOL_COMPILER_NODE_CHILD_AT(pAstNode, 0) ) == LoLCompileSuccess &&
                lol_compiler_emit(pCtx, LOL_OP_GET_MEMBER, dwIdx, LOL_ZERO) == LoLCompileSuccess
            ) ? LoLCompileSuccess : LoLCompileCodeGenerationError;

        case N_CLASS:
            return lol_compiler_class_compile( pCtx, pAstNode );

        case N_IFACE:
            return lol_compiler_iface_compile( pCtx, pAstNode );

        case N_PATH:
            return LoLCompileSuccess;

        case N_FIELD:
        case N_METHOD:
        case N_BASE_CLASS:
        case N_IFACE_REF:

        default:
            return LoLCompileCodeGenerationError;
    }
}

static LoLBool lol_compiler_reinit(LoLCompiler *pCompiler, LoLCompilerFlags flags) {
    pCompiler->szSrcFile = LOL_NULL;
    pCompiler->pAst = LOL_NULL;
    pCompiler->bOwnsAst = LOL_FALSE;

    LOL_COMPILER_LIST_NEW( pCompiler->pCode );
    LOL_COMPILER_LIST_NEW( pCompiler->pMainCode );
    LOL_COMPILER_LIST_NEW( pCompiler->pImports );
    LOL_COMPILER_LIST_NEW( pCompiler->pExports );
    LOL_COMPILER_LIST_NEW( pCompiler->pSymbols );
    LOL_COMPILER_LIST_NEW( pCompiler->pStrings );
    LOL_COMPILER_LIST_NEW( pCompiler->pModules );
    LOL_COMPILER_LIST_NEW( pCompiler->pConstants );
    LOL_COMPILER_LIST_NEW( pCompiler->pFunctions );
    LOL_COMPILER_LIST_NEW( pCompiler->pGlobals );
    LOL_COMPILER_LIST_NEW( pCompiler->pClasses );
    LOL_COMPILER_LIST_NEW( pCompiler->pClassFields );
    LOL_COMPILER_LIST_NEW( pCompiler->pClassMethods );
    LOL_COMPILER_LIST_NEW( pCompiler->pClassBases );
    LOL_COMPILER_LIST_NEW( pCompiler->pInterfaces );
    LOL_COMPILER_LIST_NEW( pCompiler->pInterfaceMethods );
    LOL_COMPILER_LIST_NEW( pCompiler->pClassInterfaces );
    LOL_COMPILER_LIST_NEW( pCompiler->pErrs );

    pCompiler->flags = flags;
    pCompiler->bHasErr = LOL_FALSE;
    return LOL_TRUE;
}

LoLCompiler *lol_compiler_new(LoLCompilerFlags flags) {
    LoLCompiler *pCompiler;

    if ( pCompiler = (LoLCompiler *) malloc(sizeof(LoLCompiler)) )
        if ( !lol_compiler_reinit(pCompiler, flags) )
            lol_compiler_done( &pCompiler );

    return pCompiler;
}

LoLCompileStatus lol_compiler_compile_src(LoLCompiler *pCompiler, LoLStr szSrcFile) {
    LoLParser *pParser = LOL_NULL;
    Tree *pLoLAst = LOL_NULL;
    LoLCompileStatus status = LoLCompileParsingError;

    pCompiler->szSrcFile = szSrcFile;
    if ( !(pParser = lol_parser(pCompiler->szSrcFile)) )
        goto COMPILE_SRC_FAIL;

    if ( !(pLoLAst = lol_parser_launch(pParser)) ) 
        goto COMPILE_SRC_FAIL;

    if ( pParser->bErr )
        goto COMPILE_SRC_FAIL;

    pCompiler->bOwnsAst = LOL_TRUE;
    lol_parser_done( &pParser );
    return lol_compiler_compile_ast( pCompiler, pLoLAst );

COMPILE_SRC_FAIL:
    lol_compiler_raise( pCompiler, LOL_NULL, "source parsing failed!" );

    if ( pParser ) {
        lol_parser_done( &pParser );
    }

    if ( pLoLAst ) {
        tree_cleanup( &pLoLAst );
    }

    return status;
}

LoLCompileStatus lol_compiler_compile_ast(LoLCompiler *pCompiler, Tree *pAst) {
    LoLPtr pPtr;
    LoLStr szMainModule;
    LoLDWord dwIdx;
    LoLDWord dwVal;
    LoLCompileContext ctx = { LOL_ZERO };
    LoLCompileStatus status = LoLCompileInternalError;
    
    if ( !pCompiler || !pAst || !pAst->pRoot )
        return LoLCompileInternalError;

    pCompiler->pAst = pAst;

    ctx.pCompiler = pCompiler;
    ctx.pCode = pCompiler->pMainCode;
    ctx.pLocals = llist_init();
    ctx.pLoops = lstack_init();
    ctx.dwFunctionIdx = 0;
    ctx.bMain = LOL_TRUE;

    if ( !(ctx.pLocals && ctx.pLoops) ) {
        lol_compiler_raise( pCompiler, LOL_NULL, "Failed to initialize main context!" );
        goto COMPILE_AST_END;
    }

    szMainModule = LOL_NULL;
    if ( pCompiler->szSrcFile ) {
        if ( szMainModule = lol_strdup(pCompiler->szSrcFile, strlen(pCompiler->szSrcFile)) )
            szMainModule = strtok( szMainModule, "." );
    }

    if ( (dwIdx = lol_compiler_module_add(pCompiler, szMainModule ? szMainModule : "__MASTER__")) == LOL_OBJECT_NO_INDEX )
        goto COMPILE_AST_END;

    if ( lol_compiler_function_add(pCompiler, "lol_main", dwIdx) == LOL_OBJECT_NO_INDEX )
        goto COMPILE_AST_END;

    if (
        lol_compiler_node_compile( &ctx, pCompiler->pAst->pRoot ) != LoLCompileSuccess || 
        lol_compiler_emit( &ctx, LOL_OP_HALT, LOL_ZERO, LOL_ZERO ) != LoLCompileSuccess
    ) 
        goto COMPILE_AST_END;

    if ( ctx.dwNextLocal > UINT16_MAX ) {
        lol_compiler_raise( ctx.pCompiler, pCompiler->pAst->pRoot, "Main local count exceeds the object format limit" );
        goto COMPILE_AST_END;
    }

    pPtr = llist_getitem( pCompiler->pFunctions );

    ( (LoLObjFunc *) pPtr )->wLocalCount = ctx.dwNextLocal;
    ( (LoLObjFunc *) pPtr )->dwCodeSize = (LoLDWord) llist_size( pCompiler->pMainCode ) * LOL_BYTECODE_INSTRUCTION_SIZE ;

    /* Main code size in bytes */
    dwVal = LOL_COMPILER_CODE_OFFSET( llist_size(pCompiler->pMainCode) );

    /* Since the main code resides at the beginning of the section, we need to fix up the jump offsets. */
    for ( LoLObjInst *p = (LoLObjInst *) llist_getitem(pCompiler->pCode); p; p = (LoLObjInst *) llist_next(pCompiler->pCode) )
        if ( p->code == LOL_OP_JUMP || p->code == LOL_OP_JUMP_IF_NOT )
            p->dwOperandA += dwVal;
        else if ( p->code == LOL_OP_ITER_NEXT )
            p->dwOperandB += dwVal;

    /* Fixup functions */
    while ( pPtr = llist_next(pCompiler->pFunctions) ) {
        if ( ((LoLObjFunc *) pPtr)->dwCodeSize )
            ( (LoLObjFunc *) pPtr )->dwCodeOff += LOL_COMPILER_CODE_OFFSET( llist_size(pCompiler->pMainCode) );

        if ( !(((LoLObjFunc *) pPtr)->dwFlags & LOL_FUNC_FLAG_DEFINED) ) {
            if (pCompiler->flags & LOL_COMPILER_STRICT) {
                lol_compiler_raise( pCompiler, NULL, "Function was called but has no definition in this module" );
                goto COMPILE_AST_END;
            }

            ( (LoLObjFunc *) pPtr )->dwFlags |= LOL_FUNC_FLAG_EXTERNAL;
            ( (LoLObjFunc *) pPtr )->dwCodeOff = LOL_ZERO;
            ( (LoLObjFunc *) pPtr )->dwCodeSize = LOL_ZERO;
        }
    }

    /*
    - Fixup & Validating Classes and Interfaces
    */

    for ( LoLObjClass *pCls = (LoLObjClass *) llist_getitem(pCompiler->pClasses); pCls; pCls = (LoLObjClass *) llist_next(pCompiler->pClasses) )
        if ( !(pCls->dwFlags & LOL_CLASS_FLAG_DEFINED) && pCls->dwModuleIdx == LOL_ZERO ) {
            lol_compiler_raise(  pCompiler, LOL_NULL, "referenced base class has no definition" );
            goto COMPILE_AST_END;
        }

    for ( LoLObjInterface *pIFace = (LoLObjInterface *) llist_getitem(pCompiler->pInterfaces); pIFace; pIFace = (LoLObjInterface *) llist_next(pCompiler->pInterfaces) )
        if ( !(pIFace->dwFlags & LOL_INTERFACE_FLAG_DEFINED) ) {
            pPtr = llist_getitemAt( pCompiler->pSymbols, pIFace->dwSymIdx );
            if ( !pPtr || ((LoLObjSym *) pPtr)->dwModuleIdx == LOL_ZERO ) {
                lol_compiler_raise(  pCompiler, LOL_NULL, "referenced interface has no definition" );
                goto COMPILE_AST_END;
            }
        }

    if ( !lol_compiler_oop_validate(pCompiler) )
        goto COMPILE_AST_END;

    /* HACK: There's no need to create a new temp list, copy main and code lists, then clean everything up
        Instead, we can simply insert instructions into the code list in reverse order at the beginning of the code list */
    dwIdx = (LoLDWord) llist_size( pCompiler->pMainCode );
    while ( dwIdx-- )
        if ( !llist_insertAtFirst(pCompiler->pCode, llist_getitemAt(pCompiler->pMainCode, dwIdx), sizeof(LoLObjInst), malloc, free, LOL_NULL, LOL_NULL) )
            goto COMPILE_AST_END;

    status = LoLCompileSuccess;
COMPILE_AST_END:
    lol_compiler_context_done( &ctx );
    return status;
}

LoLVoid lol_compiler_done(LoLCompiler **ppCompiler) {

    if ( !ppCompiler || !(*ppCompiler) )
        return;

    for (
        LoLObjConstant **p = (LoLObjConstant **) llist_getitem( (*ppCompiler)->pConstants );
        p;
        p = (LoLObjConstant **) llist_next( (*ppCompiler)->pConstants )
    )
        free( *p );

    for (
        LoLStr *s = (LoLStr *) llist_getitem( (*ppCompiler)->pStrings );
        s;
        s = (LoLStr *) llist_next( (*ppCompiler)->pStrings )
    )
        free( *s );

    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pCode );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pMainCode );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pImports );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pExports );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pSymbols );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pStrings );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pModules );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pConstants );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pFunctions );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pGlobals );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pClasses );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pClassFields );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pClassMethods );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pClassBases );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pInterfaces );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pInterfaceMethods );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pClassInterfaces );
    LOL_COMPILER_LIST_DONE( (*ppCompiler)->pErrs );

    if ( (*ppCompiler)->pAst && (*ppCompiler)->bOwnsAst )
        tree_cleanup( &(*ppCompiler)->pAst );

    free( *ppCompiler );
    ( *ppCompiler ) = LOL_NULL;
}