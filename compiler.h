#ifndef LOL_COMPILER_H
#define LOL_COMPILER_H


#include "lolang.h"

/* Shit for initializing shit quickly (Sorry!) */
#define LOL_COMPILER_LIST_NEW(x) \
    do { \
        if ( !(x = llist_init()) ) \
            return LOL_FALSE; \
    } while ( LOL_ZERO )

#define LOL_COMPILER_LIST_DONE(x) \
    do { \
        if ( x ) \
            llist_cleanup( &x ); \
    } while ( LOL_ZERO )

#define LOL_COMPILER_LIST_PUSH(l, i) ( llist_insert(l, (LoLPtr) &i, sizeof(i), malloc, free, NULL, NULL) )

#define LOL_COMPILER_NODE_GET(n) ( *(LoLNode **) n->data )
#define LOL_COMPILER_NODE_CHILD_COUNT(n) ( treenode_numofchild(n) )
#define LOL_COMPILER_NODE_CHILD_AT(n, at) ( treenode_childat(n, at) )

#define LOL_COMPILER_INST_AT(c, at) ( (LoLObjInst *) llist_getitemAt(c->pCode, at) )

#define LOL_COMPILER_CODE_OFFSET( idx ) ( (LoLDWord) idx * LOL_BYTECODE_INSTRUCTION_SIZE )
#define LOL_COMPILER_JUMP_PATCH(c, at, patch, operand) { \
        LoLObjInst *pJumpInst; \
        if ( \
            (pJumpInst = LOL_COMPILER_INST_AT(c, at)) && \
            ( \
                pJumpInst->code == LOL_OP_JUMP || \
                pJumpInst->code == LOL_OP_JUMP_IF_NOT || \
                pJumpInst->code == LOL_OP_ITER_NEXT \
            ) \
        ) \
            pJumpInst->operand = LOL_COMPILER_CODE_OFFSET( patch ); \
    } \


#define LOL_COMPILER_CALL(c, n, x, a, b, s) do { \
        s = LoLCompileSuccess; \
        for ( unsigned i = 1; i <= x; i++ ) \
            if ( (s = lol_compiler_node_compile(c, LOL_COMPILER_NODE_CHILD_AT(n, i))) != LoLCompileSuccess ) \
                break; \
        if ( s == LoLCompileSuccess ) \
            s = lol_compiler_emit( c, LOL_OP_CALL, a, b ); \
    } while ( LOL_FALSE )

typedef enum {
    LOL_COMPILER_NONE          = 0,
    LOL_COMPILER_DEBUG         = 1 << 0,
    LOL_COMPILER_OPTIMIZE      = 1 << 1,
    LOL_COMPILER_STRICT        = 1 << 2,
    LOL_COMPILER_EMIT_SYMBOLS  = 1 << 3
} LoLCompilerFlags;

typedef enum {
    LoLCompileSuccess,
    LoLCompileParsingError,
    LoLCompileCodeGenerationError,
    LoLCompileInternalError       /* Unexpected compiler failure */
} LoLCompileStatus;

typedef struct {
    TreeNode *pNode;
    LoLStr szErr;
} LoLCompilerErr;

typedef struct {
    LoLStr szSrcFile;
    Tree *pAst;
    LoLBool bOwnsAst; 
    List *pCode;      /* Complete instruction stream after successful compile. */
    List *pMainCode;  /* Module-entry instructions used during compilation. */
    List *pImports;
    List *pExports;
    List *pSymbols;
    List *pStrings;
    List *pModules;
    List *pConstants;
    List *pFunctions;
    List *pGlobals;
    List *pClasses;
    List *pClassFields;
    List *pClassMethods;
    List *pClassBases;
    List *pInterfaces;
    List *pInterfaceMethods;
    List *pClassInterfaces;
    LoLCompilerFlags flags;
    LoLBool bHasErr;
    List *pErrs;
} LoLCompiler;

typedef struct {
    LoLStr szName;
    LoLDWord dwSlot;
} LoLocal;

typedef struct {
    LoLDWord dwStartOff;
    List *pBreaks;
} LoLoop;

typedef struct {
    LoLCompiler *pCompiler;
    List *pCode;
    List *pLocals;
    Stack *pLoops;
    LoLDWord dwFunctionIdx;
    LoLDWord dwClassIdx;
    LoLDWord dwNextLocal;
    LoLBool bMain;
    LoLBool bMethod;
    LoLBool bStaticMethod;
} LoLCompileContext;

LoLCompiler *lol_compiler_new(LoLCompilerFlags flags);
LoLCompileStatus lol_compiler_compile_src(LoLCompiler *pCompiler, LoLStr szSrcFile);
LoLCompileStatus lol_compiler_compile_ast(LoLCompiler *pCompiler, Tree *pAst);
LoLVoid lol_compiler_done(LoLCompiler **ppCompiler);

#endif