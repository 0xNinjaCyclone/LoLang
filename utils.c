
#include "lolang.h"

LoLBytes lol_readfile(LoLCStr szFName, LoLQWord *pqwSize) {
    LoLBytes pBuff;
    FILE *fp;
    LoLQWord qwSize;

    if ( !(fp = fopen(szFName, "rb")) )
        return LOL_NULL;

    pBuff = LOL_NULL;

    if ( fseek(fp, 0L, SEEK_END) != LOL_ZERO )
        goto READFILE_CLEANUP;

    qwSize = ftell( fp );

    if ( ((LoLSQWord) qwSize) <= LOL_ZERO || fseek(fp, 0L, SEEK_SET) != LOL_ZERO )
        goto READFILE_CLEANUP;;

    if ( pBuff = (LoLBytes) malloc(qwSize) )
        fread( pBuff, qwSize, 1, fp );
    
READFILE_CLEANUP:
    fclose( fp );

    if ( pqwSize )
        ( *pqwSize ) = qwSize;

    return pBuff;
}

LoLCStr lol_op_name(LoLOpKind op) {
    switch (op) {
        case OP_ASSIGN: return "=";
        case OP_ADD_ASSIGN: return "+=";
        case OP_SUB_ASSIGN: return "-=";
        case OP_MUL_ASSIGN: return "*=";
        case OP_DIV_ASSIGN: return "/=";
        case OP_MOD_ASSIGN: return "%=";
        case OP_SHR_ASSIGN: return ">>=";
        case OP_SHL_ASSIGN: return "<<=";
        case OP_AND_ASSIGN: return "&=";
        case OP_XOR_ASSIGN: return "^=";
        case OP_OR_ASSIGN: return "|=";
        case OP_ADD: return "+";
        case OP_SUB: return "-";
        case OP_MUL: return "*";
        case OP_DIV: return "/";
        case OP_MOD: return "%";
        case OP_POW: return "**";
        case OP_EQ:  return "==";
        case OP_NE:  return "!=";
        case OP_LT:  return "<";
        case OP_LE:  return "<=";
        case OP_GT:  return ">";
        case OP_GE:  return ">=";
        case OP_AND: return "and";
        case OP_OR:  return "or";
        case OP_NEG: return "unary-";
        case OP_NOT: return "not";
        case OP_IN: return "in";
        case OP_POST_INC: return "()++";
        case OP_POST_DEC: return "()--";
        case OP_PRE_INC: return "++()";
        case OP_PRE_DEC: return "--()";
        case OP_BIT_AND: return "&";
        case OP_BIT_NOT: return "~";
        case OP_BIT_OR: return "|";
        case OP_BIT_SHL: return "<<";
        case OP_BIT_SHR: return ">>";
        case OP_BIT_XOR: return "^";
    }
    return "?";
}

LoLCStr
lol_opcode_name(LoLOpcode code)
{
    switch ( code ) {
        case LOL_OP_HALT:           return "HALT";
        case LOL_OP_POP:            return "POP";

        case LOL_OP_LOAD:           return "LOAD";
        case LOL_OP_STORE:          return "STORE";

        case LOL_OP_ADD:            return "ADD";
        case LOL_OP_SUB:            return "SUB";
        case LOL_OP_MUL:            return "MUL";
        case LOL_OP_DIV:            return "DIV";
        case LOL_OP_MOD:            return "MOD";
        case LOL_OP_POW:            return "POW";

        case LOL_OP_NEG:            return "NEG";
        case LOL_OP_NOT:            return "NOT";
        case LOL_OP_BIT_NOT:        return "B_NOT";

        case LOL_OP_EQ:             return "EQ";
        case LOL_OP_NE:             return "NE";
        case LOL_OP_LT:             return "LT";
        case LOL_OP_LE:             return "LE";
        case LOL_OP_GT:             return "GT";
        case LOL_OP_GE:             return "GE";

        case LOL_OP_AND:            return "AND";
        case LOL_OP_OR:             return "OR";
        case LOL_OP_BIT_AND:        return "B_AND";
        case LOL_OP_BIT_OR:         return "B_OR";
        case LOL_OP_BIT_XOR:        return "B_XOR";

        case LOL_OP_SHL:            return "SHL";
        case LOL_OP_SHR:            return "SHR";
        case LOL_OP_IN:             return "IN";

        case LOL_OP_JUMP:           return "JUMP";
        case LOL_OP_JUMP_IF_NOT:    return "JUMP_NOT";

        case LOL_OP_CALL:           return "CALL";
        case LOL_OP_RETURN:         return "RETURN";

        case LOL_OP_NEW_CLASS:           return "NEW_CLASS";

        case LOL_OP_BUILD_LIST:     return "BUILD_LIST";
        case LOL_OP_BUILD_MAP:      return "BUILD_MAP";

        case LOL_OP_GET_INDEX:      return "GET_INDEX";
        case LOL_OP_SET_INDEX:      return "SET_INDEX";

        case LOL_OP_GET_MEMBER:     return "GET_MEMBER";
        case LOL_OP_SET_MEMBER:     return "SET_MEMBER";

        case LOL_OP_ITER_INIT:      return "ITER_INIT";
        case LOL_OP_ITER_NEXT:      return "ITER_NEXT";
        case LOL_OP_ITER_EXIT:      return "ITER_EXIT";

        case LOL_OP_INC:            return "INC";
        case LOL_OP_DEC:            return "DEC";

        case LOL_OP_DUP:            return "DUP";
        case LOL_OP_DUP2:           return "DUP2";

        default:                   return "UNKNOWN";
    }
}

LoLStr lol_strdup(LoLStr sSrc, LoLQWord qwSize) {
    LoLStr s, p;

    if ( p = s = (LoLStr) malloc( qwSize + 1 ) ) {
        while ( qwSize-- )
            *s++ = *sSrc++;
            
        *s++ = LEXER_NUL;
    }

    return p;
}

LoLBytes lol_memdup(LoLBytes pSrc, LoLQWord qwSize) {
    LoLBytes p, t;

    if ( t = p = (LoLBytes) malloc(qwSize) )
        while ( qwSize-- )
            *t++ = *pSrc++;

    return p;
}

LoLDWord lol_read_u32_le(const LoLBytes p)
{
    return
        ( (LoLDWord)p[0] )       |
        ( (LoLDWord)p[1] <<  8 ) |
        ( (LoLDWord)p[2] << 16 ) |
        ( (LoLDWord)p[3] << 24 );
}

LoLVoid lol_write_u32_le(LoLBytes p, LoLDWord dwValue)
{
    p[ 0 ] = (LoLByte)( dwValue );
    p[ 1 ] = (LoLByte)( dwValue >> 8  );
    p[ 2 ] = (LoLByte)( dwValue >> 16 );
    p[ 3 ] = (LoLByte)( dwValue >> 24 );
}

LoLByte lol_hex_value(LoLChr c) {
    if ( c >= '0' && c <= '9' ) 
        return c - '0';
    if ( c >= 'a' && c <= 'f' ) 
        return c - 'a' + 10;
    if ( c >= 'A' && c <= 'F' ) 
        return c - 'A' + 10;

    return 0xFF;
}

LoLBuffer *lol_buffer_new(LoLQWord qwInitialCapacity) {
    LoLBuffer *pBuf = LOL_NULL;

    if ( qwInitialCapacity && (pBuf = (LoLBuffer *) malloc(sizeof(LoLBuffer))) ) {
        pBuf->c = qwInitialCapacity;
        pBuf->s = LOL_ZERO;

        if ( !(pBuf->p = (LoLBytes) malloc(pBuf->c)) ) {
            free( pBuf );
            pBuf = LOL_NULL;
        }
    }

    return pBuf;
}

LoLBool lol_buffer_append(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize) {
    return lol_buffer_appendat( pBuf, pData, qwSize, pBuf->s );
}

LoLBool lol_buffer_appendat(LoLBuffer *pBuf, LoLBytes pData, LoLQWord qwSize, LoLQWord qwIdx) {
    LoLPtr pPtr;
    LoLQWord qwNewSize, qwNewCapacity ;

    if (
        !pBuf ||
        !pData ||
        qwIdx > pBuf->s ||
        ( pBuf->s && !pBuf->p ) ||
        qwSize > UINT64_MAX - pBuf->s
    )
        return LOL_FALSE;

    qwNewSize = pBuf->s + qwSize;
    qwNewCapacity = pBuf->c;
    if ( qwNewCapacity < qwNewSize ) {
        qwNewCapacity = ( qwNewCapacity ) ? qwNewCapacity : BUFSIZ;
        while ( qwNewCapacity < qwNewSize ) {
            if ( qwNewCapacity > UINT64_MAX / 2 ) {
                qwNewCapacity = qwNewSize;
                break;
            }
    
            qwNewCapacity *= 2;
        }

        if ( !(pPtr = (LoLBytes) realloc(pBuf->p, qwNewCapacity)) )
            return LOL_FALSE;

        pBuf->p = pPtr;
        pBuf->c = qwNewCapacity;
    }

    if ( qwIdx == pBuf->s ) // Insert at the end
        memcpy( pBuf->p + pBuf->s, pData, qwSize );

    else {
        /* Shifting data to the right to make room in memory for new data */
        memmove( pBuf->p + qwSize + qwIdx, pBuf->p + qwIdx, pBuf->s - qwIdx );

        /* Insert new data */
        memcpy( pBuf->p + qwIdx, pData, qwSize );
    }

    pBuf->s = qwNewSize;

    return LOL_TRUE;
}

LoLBuffer *lol_buffer_dup(LoLBuffer *pBuf) {
    LoLBuffer *pNew;

    if ( pNew = lol_buffer_new(pBuf->s ? pBuf->s : 64) ) 
        if ( pBuf->s && !lol_buffer_append(pNew, pBuf->p, pBuf->s) )
            lol_buffer_done( &pNew );

    return pNew;
}

LoLQWord lol_buffer_size(LoLBuffer *pBuf) {
    return pBuf->s;
}

LoLVoid lol_buffer_done(LoLBuffer **ppBuf) {
    if ( ppBuf && *ppBuf ) {
        free( (*ppBuf)->p );
        free( *ppBuf );
        ( *ppBuf ) = LOL_NULL;
    }
}