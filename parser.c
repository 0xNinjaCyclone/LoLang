
#include "lolang.h"


static LoLVoid lol_parser_printnode(LoLPtr ppNode) {
    LoLNode *pLoLNode;
    LoLChr cBuff[32];

    pLoLNode = *(LoLNode **) ppNode;
    
    // printf( "kind = %d, op = %d, line = %d, pos = %lu, val = %s", 
    //     pLoLNode->kind, pLoLNode->op_kind, pLoLNode->dwLine, pLoLNode->qwPos,
    //     pLoLNode->value ? (LoLStr) pLoLNode->value : "" // A fuckin bad thing, just for test
    // );
    snprintf( cBuff, sizeof(cBuff), "L%d:P%lld", pLoLNode->dwLine, pLoLNode->qwPos );
    printf( "%-15s", cBuff );

    switch ( pLoLNode->kind ) {
        case N_PROGRAM:
            printf( "Program" );
            break;
        case N_BLOCK:
            printf( "Block" );
            break;
        case N_ASSIGN:
            printf( "Assign (%s)", lol_op_name(pLoLNode->op_kind) );
            break;
        case N_EXPR_STMT:
            printf( "ExprStmt" );
            break;
        case N_IF:
            printf( "If" );
            break;
        case N_NEXT:
            printf( "Next" );
            break;
        case N_STOP:
            printf( "Stop" );
            break;
        case N_FOR:
            printf( "For" );
            break;
        case N_WHILE:
            printf( "While" );
            break;
        case N_TERNARY_COND:
            printf("Ternary Condition");
            break;
        case N_NEED:
            printf( "Need" );
            break;
        case N_FUNC_DEF:
            printf( "FuncDef" );
            break;
        case N_RET:
            printf( "RET" );
            break;
        case N_LIT_NOTHING:
            printf( "Nothing" );
            break;
        case N_LIT_BOOL:
            printf( "Bool %s", (*(LoLBool *) pLoLNode->value) ? "True" : "False" );
            break;
        case N_LIT_INT:
            printf( "Int %lld", *(LoLQWord *) pLoLNode->value );
            break;
        case N_LIT_FLOAT:
            printf( "Float %0.2f", *(LoLFloat *) pLoLNode->value );
            break;
        case N_LIT_STRING:
            printf( "String \"%s\"", (LoLStr) pLoLNode->value );
            break;
        case N_LIT_BYTES:
            printf( "Bytes => " );
            for ( unsigned i = 0; i < lol_buffer_size((LoLBuffer *) pLoLNode->value) && i < 8; i++ )
                printf( "\\x%X", *((LoLByte *)((LoLBuffer *) pLoLNode->value)->p + i) );
            if ( lol_buffer_size((LoLBuffer *) pLoLNode->value) >= 8 )
                printf( "..." );
            break;
        case N_LIT_LIST:
            printf( "List" );
            break;
        case N_LIT_MAP:
            printf( "Map" );
            break;
        case N_MAP_PAIR:
            printf( "Pair" );
            break;
        case N_IDENT:
            printf( "Ident %s", (LoLStr) pLoLNode->value );
            break;
        case N_BINOP:
            printf( "BinOp %s", lol_op_name(pLoLNode->op_kind) );
            break;
        case N_UNOP:
            printf( "UnOp %s", lol_op_name(pLoLNode->op_kind) );
            break;
        case N_CALL:
            printf( "Call" );
            break;
        case N_INDEX:
            printf( "Index" );
            break;
        case N_PATH:
            printf( "Path %s", (LoLStr) pLoLNode->value );
            break;
        case N_MEMBER:
            printf( "Member" );
            break;
        case N_CLASS:
            printf( "Class %s", (LoLStr) pLoLNode->value );
            break;
        case N_IFACE:
            printf( "Interface %s", (LoLStr) pLoLNode->value );
            break;
        case N_FIELD:
            printf(
                "Field %s [flags=0x%x]",
                (LoLStr) pLoLNode->value,
                (LoLDWord) pLoLNode->op_kind
            );
            break;
        case N_METHOD:
            printf(
                "Method %s [flags=0x%x]",
                (LoLStr) pLoLNode->value,
                (LoLDWord) pLoLNode->op_kind
            );
            break;
        case N_BASE_CLASS:
            printf( "BaseClass %s", (LoLStr) pLoLNode->value );
            break;
        case N_IFACE_REF:
            printf( "InterfaceRef %s", (LoLStr)pLoLNode->value );
            break;
        default:
            printf( "<Unknown node %d>", pLoLNode->kind );
    }
}

static LoLVoid lol_parser_freenode(LoLPtr ppNode) {
    if ( (*(LoLNode **) ppNode)->value ) {
        if ( (*(LoLNode **) ppNode)->kind == N_LIT_BYTES )
            lol_buffer_done( (LoLBuffer **) &(*(LoLNode **) ppNode)->value );

        else
            free( (*(LoLNode **) ppNode)->value );
    }
        
    free( *(LoLPtr **) ppNode );
    free( ppNode );
}

static LoLBool lol_parser_expect(LoLParser *pParser, LoLTokenType t, LoLCStr szErr) {
    if ( pParser->pCur->type != t ) {
        lol_err_register( pParser, pParser->pCur, szErr );
        return LOL_FALSE;
    }

    PARSER_NEXT( pParser );
    return LOL_TRUE;
}

static TreeNode *lol_parser_block(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;

    if ( !lol_parser_expect(pParser, TOK_LBRACE, "expected '{' to start a block") )
        return LOL_NULL;

    pLoLNode = lol_parser_newnode( pParser->pPrev, N_BLOCK, OP_NOTHING );
    pNode = tree_insert( pLoLAst, pAstNode, &pLoLNode );

    while ( pParser->pCur->type != TOK_RBRACE && pParser->pCur->type != TOK_EOF ) {
        lol_parser_skip( pParser );
        if ( pParser->pCur->type == TOK_RBRACE || pParser->pCur->type == TOK_EOF )
            break;

        if ( !lol_parser_stmt(pParser, pLoLAst, pNode) )
            return LOL_NULL;
    }

    return lol_parser_expect( pParser, TOK_RBRACE, "expected '}' to close block" ) ? pNode : LOL_NULL;
}

static TreeNode *lol_parser_loopctrl(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    LoLNode *pLoLNode;

    PARSER_NEXT( pParser );
    pLoLNode = lol_parser_newnode( pParser->pPrev, pParser->pPrev->type == TOK_NEXT ? N_NEXT : N_STOP, OP_NOTHING );
    lol_parser_skip( pParser );

    if ( pParser->pCur->type != TOK_RBRACE ) {
        lol_err_register( pParser, pParser->pPrev, "control statements should ends the block" );
        return LOL_NULL;
    }

    return tree_insert( pLoLAst, pAstNode, &pLoLNode );
}

static TreeNode *lol_parser_if(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;

    PARSER_NEXT( pParser );
    pLoLNode = lol_parser_newnode( pParser->pPrev, N_IF, OP_NOTHING );
    pNode = tree_node_create( pLoLAst, &pLoLNode );
    lol_parser_expect( pParser, TOK_LPAREN, "'(' expected after if keyword" ); 
    if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
        return LOL_NULL;
    if ( !lol_parser_expect(pParser, TOK_RPAREN, "')' expected before if block") )
        return LOL_NULL;
    if ( !lol_parser_block(pParser, pLoLAst, pNode) )
        return LOL_NULL;
    lol_parser_skip( pParser );
    /* Check else and else if */
    if ( pParser->pCur->type == TOK_ELSE ) {
        PARSER_NEXT( pParser );
        if ( pParser->pCur->type == TOK_LBRACE ) {
            if ( !lol_parser_block(pParser, pLoLAst, pNode) )
                return LOL_NULL;
        }

        else if ( pParser->pCur->type == TOK_IF ) {
            if ( !lol_parser_if(pParser, pLoLAst, pNode) )
                return LOL_NULL;
        }

        else {
            /* ?? */
            lol_err_register( pParser, pParser->pCur, "branch expected!" );
            return LOL_NULL;
        }
    }

    return tree_insert2( pLoLAst, pAstNode, pNode );
}

static TreeNode *lol_parser_for(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;

    PARSER_NEXT( pParser );

    lol_parser_expect( pParser, TOK_LPAREN, "'(' expected after for keyword" ); 
    if ( pParser->pCur->type != TOK_IDENT ) {
        lol_err_register( pParser, pParser->pCur, "loop variable is missing!" );
        return LOL_NULL;
    }
    pLoLNode = lol_parser_newnode( pParser->pPrev, N_FOR, OP_NOTHING );
    pNode = tree_node_create( pLoLAst, &pLoLNode );
    pLoLNode = lol_parser_newnode( pParser->pCur, N_IDENT, OP_NOTHING );
    tree_insert( pLoLAst, pNode, &pLoLNode );
    PARSER_NEXT( pParser );

    if ( !lol_parser_expect(pParser, TOK_IN, "in keyword expected!") )
        goto PARSER_FOR_FAIL;

    if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
        goto PARSER_FOR_FAIL;

    if ( !lol_parser_expect(pParser, TOK_RPAREN, "')' expected before for block") )
        goto PARSER_FOR_FAIL;

    if ( pParser->pCur->type != TOK_LBRACE ) {
        lol_err_register( pParser, pParser->pCur, "block expected for loop" );
        goto PARSER_FOR_FAIL;
    }

    pParser->dwLoopDepth++;
    if ( !lol_parser_block(pParser, pLoLAst, pNode) )
        goto PARSER_FOR_FAIL;
    pParser->dwLoopDepth--;
    return tree_insert2( pLoLAst, pAstNode, pNode );

PARSER_FOR_FAIL:
    tree_free( (LoLPtr) pNode );
    return LOL_NULL;
}

static TreeNode *lol_parser_while(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;

    PARSER_NEXT( pParser );

    if ( pParser->pCur->type != TOK_LPAREN ) {
        lol_err_register( pParser, pParser->pCur, "'(' expected after while keyword" );
        return LOL_NULL;
    }

    pLoLNode = lol_parser_newnode( pParser->pPrev, N_WHILE, OP_NOTHING );
    pNode = tree_node_create( pLoLAst, &pLoLNode );
    if ( !lol_parser_expr( pParser, pLoLAst, pNode) ) 
        goto PARSER_WHILE_FAIL;

    if ( pParser->pCur->type != TOK_LBRACE ) {
        lol_err_register( pParser, pParser->pCur, "block expected for loop" );
        goto PARSER_WHILE_FAIL;
    }

    pParser->dwLoopDepth++;
    if ( !lol_parser_block( pParser, pLoLAst, pNode) ) 
        goto PARSER_WHILE_FAIL;
    pParser->dwLoopDepth--;
    return tree_insert2( pLoLAst, pAstNode, pNode );

PARSER_WHILE_FAIL:
    tree_free( (LoLPtr) pNode );
    return LOL_NULL;
}

static TreeNode *lol_parser_need(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pChild;
    LoLNode *pNode;

    PARSER_NEXT_PATH( pParser );

    if ( pParser->pCur->type != TOK_PATH ) { // WTF??
        lol_err_register( pParser, pParser->pCur, "path expcted after need keyword!" );
        return LOL_NULL;
    }

    pNode = lol_parser_newnode( pParser->pPrev, N_NEED, OP_NOTHING );
    if ( !(pChild = tree_insert(pLoLAst, pAstNode, &pNode)) )
        return LOL_NULL;

    pNode = lol_parser_newnode( pParser->pCur, N_PATH, OP_NOTHING );
    if ( !tree_insert(pLoLAst, pChild, &pNode) )
        return LOL_NULL;

    PARSER_NEXT( pParser );
    return pChild;
}

static TreeNode *lol_parser_ret(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;

    pLoLNode = lol_parser_newnode( pParser->pCur, N_RET, OP_NOTHING );
    pNode = tree_insert( pLoLAst, pAstNode, &pLoLNode );
    PARSER_NEXT( pParser );
    if ( !(pParser->pCur->type == TOK_EOF || pParser->pCur->type == TOK_NEWLINE || pParser->pCur->type == TOK_RBRACE) )
        if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
            return LOL_NULL;
    return pNode;
}

static TreeNode *lol_parser_define(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    TreeNode *pChild;
    LoLNode *pLoLNode;

    PARSER_NEXT( pParser );
    if ( pParser->pCur->type != TOK_IDENT ) {
        /* ????? */
        lol_err_register( pParser, pParser->pCur, "identifier expected after define keyword!" );
        return LOL_NULL;
    }

    pLoLNode = lol_parser_newnode( pParser->pPrev, N_FUNC_DEF, OP_NOTHING );
    pChild = tree_insert( pLoLAst, pAstNode, &pLoLNode );
    pLoLNode = lol_parser_newnode( pParser->pCur, N_IDENT, OP_NOTHING );
    tree_insert( pLoLAst, pChild, &pLoLNode );
    PARSER_NEXT( pParser );
    if ( !lol_parser_expect(pParser, TOK_LPAREN, "Func should has (), even if takes no params") )
        return LOL_NULL;

    if ( pParser->pCur->type != TOK_RPAREN )
        while ( LOL_TRUE ) {
            if ( pParser->pCur->type != TOK_IDENT ) {
                /* Err: expect param name */
                lol_err_register( pParser, pParser->pCur, "expected param identifiers!" );
                return LOL_NULL;
            }
            pLoLNode = lol_parser_newnode( pParser->pCur, N_IDENT, OP_NOTHING );
            tree_insert( pLoLAst, pChild, &pLoLNode );
            PARSER_NEXT( pParser );
            if ( pParser->pCur->type != TOK_COMMA )
                break;
            PARSER_NEXT( pParser );
        }
    
    if ( !lol_parser_expect(pParser, TOK_RPAREN, "expected ')' after params") )
        return LOL_NULL;

    pParser->dwFuncDepth++;
    if ( !lol_parser_block(pParser, pLoLAst, pChild) )
        return LOL_NULL;
    pParser->dwFuncDepth--;
    return pChild;
}

static LoLDWord lol_parser_oop_modifiers(LoLParser *pParser) {
    LoLDWord fFlags = 0;
    LoLDWord fVisibility = 0;
    LoLDWord fBit;

    while ( LOL_TRUE ) {

        switch ( pParser->pCur->type ) {
        case TOK_HIDDEN:
            fBit = LOL_MOD_HIDDEN;
            break;
        case TOK_GUARDED:
            fBit = LOL_MOD_GUARDED;
            break;
        case TOK_EXPOSED:
            fBit = LOL_MOD_EXPOSED;
            break;
        case TOK_STATIC:
            fBit = LOL_MOD_STATIC;
            break;
        case TOK_ABSTRACT:
            fBit = LOL_MOD_ABSTRACT;
            break;
        default:
            return fFlags;
        }

        if ( fBit == LOL_MOD_HIDDEN || fBit == LOL_MOD_GUARDED || fBit == LOL_MOD_EXPOSED ) {
            if ( fVisibility ) {
                lol_err_register(
                    pParser, pParser->pCur,
                    "only one access modifier is allowed"
                );
                return -1;
            }
            fVisibility = fBit;
        }

        if ( fFlags & fBit ) {
            lol_err_register(
                pParser, pParser->pCur,
                "duplicate declaration modifier"
            );
            return -1;
        }

        fFlags |= fBit;
        PARSER_NEXT( pParser );
    }
}

static TreeNode *lol_parser_oop_method_decl(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode, LoLDWord fModifiers) {
    LoLNode *pLoLNode;
    TreeNode *pNode;

    if ( !lol_parser_expect( pParser, TOK_DEFINE, "'define' expected before method name!" ) )
        return LOL_NULL;

    if ( pParser->pCur->type != TOK_IDENT ) {
        lol_err_register(
            pParser, pParser->pCur,
            "method name expected after define"
        );
        return LOL_NULL;
    }

    pLoLNode = lol_parser_newnode( pParser->pCur, N_METHOD, (LoLOpKind) fModifiers );
    pNode = tree_insert( pLoLAst, pAstNode, &pLoLNode );
    PARSER_NEXT( pParser );

    if ( !lol_parser_expect(pParser, TOK_LPAREN, "'(' expected after method name!") )
        return LOL_NULL;

    while( pParser->pCur->type != TOK_RPAREN && pParser->pCur->type != TOK_EOF ) {
        if ( pParser->pCur->type != TOK_IDENT ) {
            lol_err_register( pParser, pParser->pCur, "expected param identifiers!" );
            return LOL_NULL;
        }
        pLoLNode = lol_parser_newnode( pParser->pCur, N_IDENT, OP_NOTHING );
        tree_insert( pLoLAst, pNode, &pLoLNode );
        PARSER_NEXT( pParser );
        if ( pParser->pCur->type != TOK_COMMA )
            break;
        PARSER_NEXT( pParser );
    }

    if ( !lol_parser_expect(pParser, TOK_RPAREN, "')' expected after method params!") )
        return LOL_NULL;

    return pNode;
}

static TreeNode *lol_parser_oop_iface(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    LoLNode *pLoLNode;
    TreeNode *pNode;
    LoLDWord fModifiers;

    PARSER_NEXT( pParser );

    if ( !lol_parser_expect( pParser, TOK_IDENT, "interface name expected!" ) )
        return LOL_NULL;

    if ( !(pLoLNode = lol_parser_newnode(pParser->pPrev, N_IFACE, OP_NOTHING)) )
        return LOL_NULL;

    if ( !(pNode = tree_insert(pLoLAst, pAstNode, &pLoLNode)) )
        return LOL_NULL;

    if ( !lol_parser_expect(pParser, TOK_LBRACE, "'{' expected to start interface body") )
        return LOL_NULL;

    if ( pParser->pCur->type != TOK_RBRACE && pParser->pCur->type != TOK_EOF )
        while ( LOL_TRUE ) {
            lol_parser_skip( pParser );
            if ( !(pParser->pCur->type != TOK_RBRACE && pParser->pCur->type != TOK_EOF) )
                break;
            
            fModifiers = lol_parser_oop_modifiers( pParser );
            if ( (LoLBool) ~(fModifiers) == LOL_FALSE )
                return LOL_NULL;

            if ( pParser->pCur->type != TOK_DEFINE ) {
                lol_err_register( pParser, pParser->pCur, "interface members must be method declarations" );
                return LOL_NULL;
            }
            
            if ( !lol_parser_oop_method_decl(pParser, pLoLAst, pNode, fModifiers) )
                return LOL_NULL;

            if ( pParser->pCur->type == TOK_LBRACE ) {
                lol_err_register( pParser, pParser->pCur, "interface methods are just declarations, no method body expected!" );
                return LOL_NULL;
            }
        }

    if ( pParser->pCur->type != TOK_RBRACE ) {
        lol_err_register( pParser, pParser->pCur, "expected '}' to close interface body" );
        return LOL_NULL;
    }

    PARSER_NEXT( pParser );
    return pNode;
}

static TreeNode *lol_parser_oop_ident(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode, LoLNodeKind kind) {
    LoLNode *pLoLNode;
    LoLNode *pPathNode;
    LoLToken pathTok;

    LoLStr szModule = LOL_NULL;
    LoLStr szLast = LOL_NULL;

    LoLQWord qwModuleLen = 0;
    LoLQWord qwLastLen;

    TreeNode *pTreeNode;

    if ( pParser->pCur->type != TOK_IDENT ) {
        lol_err_register(
            pParser, pParser->pCur,
            "identifier expected in declaration"
        );
        return LOL_NULL;
    }

    /* Keep the most recently read identifier as the possible type name.
        Every identifier before it becomes part of the module path. */
    if (!(
        szLast = lol_strdup(
            (LoLStr) pParser->pCur->value,
            strlen( (LoLStr) pParser->pCur->value )
        )
    ))
        return LOL_NULL;

    PARSER_NEXT( pParser );

    while ( pParser->pCur->type == TOK_DOT ) {
        PARSER_NEXT( pParser );

        if (pParser->pCur->type != TOK_IDENT) {
            lol_err_register( pParser, pParser->pCur, "identifier expected after module path separator" );

            free( szLast );
            free(  szModule);
            return LOL_NULL;
        }

        /* Move the previous identifier into the module path. */
        qwLastLen = strlen( szLast );

        {
            LoLStr szNew = (LoLStr)realloc( szModule, qwModuleLen + qwLastLen + 2 );

            if ( !szNew ) {
                free( szLast );
                free( szModule );
                return LOL_NULL;
            }

            szModule = szNew;

            if ( qwModuleLen ) 
                szModule[ qwModuleLen++ ] = LEXER_DOT;

            memcpy(
                szModule + qwModuleLen,
                szLast,
                qwLastLen
            );

            qwModuleLen += qwLastLen;
            szModule[ qwModuleLen ] = LEXER_NUL;
        }

        free( szLast );

        if (!(
            szLast = lol_strdup(
                (LoLStr) pParser->pCur->value,
                strlen( (LoLStr) pParser->pCur->value )
            )
        )) {
            free( szModule );
            return LOL_NULL;
        }

        PARSER_NEXT( pParser );
    }

    pLoLNode = lol_parser_newnode(
        pParser->pPrev,
        kind,
        OP_NOTHING
    );

    if ( !pLoLNode ) {
        free( szLast );
        free( szModule );
        return LOL_NULL;
    }

    /* Replace the copied value with our preserved type name. */
    if ( pLoLNode->value )
        free( pLoLNode->value );

    pLoLNode->value = szLast;

    if ( !(pTreeNode = tree_insert(pLoLAst, pAstNode, &pLoLNode)) ) {
        free( szModule );
        return LOL_NULL;
    }

    if ( szModule ) { /* Create the module-path child. */
        memset( &pathTok, LOL_ZERO, sizeof(pathTok) );

        pathTok.type = TOK_PATH;
        pathTok.value = (LoLValue) szModule ;
        pathTok.dwLine = pParser->pPrev->dwLine;
        pathTok.qwPos = pParser->pPrev->qwPos;

        pPathNode = lol_parser_newnode(
            &pathTok,
            N_PATH,
            OP_NOTHING
        );

        free( szModule );

        if ( !pPathNode )
            return LOL_NULL;

        if ( !tree_insert(pLoLAst, pTreeNode, &pPathNode) ) {
            free( pPathNode->value );
            free( pPathNode );
            return LOL_NULL;
        }
    }

    return pTreeNode;
}

static TreeNode *lol_parser_oop_class(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    LoLNode *pLoLNode;
    TreeNode *pNode;
    TreeNode *pChild;
    LoLDWord fModifiers;

    PARSER_NEXT( pParser );

    if ( pParser->pCur->type != TOK_IDENT ) {
        lol_err_register( pParser, pParser->pCur, "class name expected after 'class' keyword!" );
        return LOL_NULL;
    }

    pLoLNode = lol_parser_newnode( pParser->pCur, N_CLASS, OP_NOTHING );
    pNode = tree_insert( pLoLAst, pAstNode, &pLoLNode );
    PARSER_NEXT( pParser );

    /* Handle Inheritance */
    if ( pParser->pCur->type == TOK_RIGHT_ARROW ) {
        PARSER_NEXT( pParser );

        do {
            if ( !lol_parser_oop_ident(pParser, pLoLAst, pNode, N_BASE_CLASS) )
                return LOL_NULL;
            
            if ( pParser->pCur->type != TOK_BIT_AND )
                break;

            PARSER_NEXT( pParser );
        } while ( LOL_TRUE );
    }

    /* Handle Implementing Interfaces */
    if ( pParser->pCur->type == TOK_LEFT_ARROW ) {
        PARSER_NEXT( pParser );

        do {
            if ( !lol_parser_oop_ident(pParser, pLoLAst, pNode, N_IFACE_REF) )
                return LOL_NULL;
            
            if ( pParser->pCur->type != TOK_BIT_AND )
                break;

            PARSER_NEXT( pParser );
        } while ( LOL_TRUE );
    }

    if ( !lol_parser_expect(pParser, TOK_LBRACE, "'{' expected to start the class body!") )
        return LOL_NULL;

    if ( pParser->pCur->type != TOK_RBRACE && pParser->pCur->type != TOK_EOF )
        while ( LOL_TRUE ) {
            lol_parser_skip( pParser );
            if ( !(pParser->pCur->type != TOK_RBRACE && pParser->pCur->type != TOK_EOF) )
                break;
            
            fModifiers = lol_parser_oop_modifiers( pParser );
            if ( (LoLBool) ~(fModifiers) == LOL_FALSE )
                return LOL_NULL;

            if ( pParser->pCur->type == TOK_DEFINE ) {
                if ( !(pChild = lol_parser_oop_method_decl(pParser, pLoLAst, pNode, fModifiers)) )
                    return LOL_NULL;

                
                if ( pParser->pCur->type != TOK_LBRACE ) {
                    if ( !(fModifiers & LOL_MOD_ABSTRACT) ) {
                        lol_err_register( pParser, pParser->pCur, "method body expected; use abstract for declarations" );
                        return LOL_NULL;
                    }
                }

                else {
                    if ( fModifiers & LOL_MOD_ABSTRACT ) {
                        lol_err_register( pParser, pParser->pCur, "abstract methods cannot have a body" );
                        return LOL_NULL;
                    }

                    pParser->dwFuncDepth++;
                    if ( !lol_parser_block(pParser, pLoLAst, pChild) )
                        return LOL_NULL;
                    pParser->dwFuncDepth--;
                }
            }
            
            else if ( pParser->pCur->type == TOK_IDENT ) {
                pLoLNode = lol_parser_newnode( pParser->pCur, N_FIELD, (LoLOpKind) fModifiers );
                pChild = tree_insert( pLoLAst, pNode, &pLoLNode );
                PARSER_NEXT( pParser );
                if ( pParser->pCur->type == TOK_ASSIGN ) {
                    PARSER_NEXT( pParser );
                    if ( !lol_parser_expr(pParser, pLoLAst, pChild) )
                        return LOL_NULL;
                }
            }

            else {
                lol_err_register( pParser, pParser->pCur, "expected a field or method declaration!" );
                return LOL_NULL;
            }
        }

    if ( pParser->pCur->type != TOK_RBRACE ) {
        lol_err_register( pParser, pParser->pCur, "expected '}' to close class body" );
        return LOL_NULL;
    }

    PARSER_NEXT( pParser );
    return pNode;
}

static LoLBool lol_parser_stmt_end(LoLParser *pParser) {
    if ( pParser->pCur->type == TOK_NEWLINE ) {
        lol_parser_skip( pParser );
        return LOL_TRUE;
    }

    if ( pParser->pCur->type == TOK_RBRACE ||
        pParser->pCur->type == TOK_EOF )
        return LOL_TRUE;

    lol_err_register( pParser, pParser->pCur, "unexpected token after statement" );
    return LOL_FALSE;
}

static TreeNode *lol_parser_stmt(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {

    TreeNode *pNode;
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLOpKind op;
    
    switch ( pParser->pCur->type ) {
    case TOK_STOP:
    case TOK_NEXT:
        if ( !pParser->dwLoopDepth ) {
            /* stop/next outside a loop!? */

            lol_err_register( pParser, pParser->pCur, "loop control instructions can't be used outside loops" );
            return LOL_NULL;
        }
        return lol_parser_loopctrl( pParser, pLoLAst, pAstNode );

    case TOK_IF:
        return lol_parser_if( pParser, pLoLAst, pAstNode );
    
    case TOK_FOR:
        return lol_parser_for( pParser, pLoLAst, pAstNode );

    case TOK_WHILE:
        return lol_parser_while( pParser, pLoLAst, pAstNode );

    case TOK_NEED:
        return lol_parser_need( pParser, pLoLAst, pAstNode );

    case TOK_DEFINE:
        return lol_parser_define( pParser, pLoLAst, pAstNode );

    case TOK_RET:
        if ( !pParser->dwFuncDepth ) {
            /* ret outside a func!? */

            lol_err_register( pParser, pParser->pCur, "return instruction outside a function/method!" );
            return LOL_NULL;
        }

        return lol_parser_ret( pParser, pLoLAst, pAstNode );

    case TOK_IFACE:
        return lol_parser_oop_iface( pParser, pLoLAst, pAstNode );

    case TOK_CLASS:
        return lol_parser_oop_class( pParser, pLoLAst, pAstNode );

    case TOK_ERROR:
        lol_err_register( pParser, pParser->pCur, pParser->pCur->value );
        return LOL_NULL;

    default:
        break;
    }

    if ( !(pNode = lol_parser_expr(pParser, pLoLAst, NULL)) )
        return LOL_NULL;
        
    // if ( pParser->pCur->type == TOK_ASSIGN ) {
    //     PARSER_NEXT( pParser );

    //     if ( (*(LoLNode **) pNode->data)->kind != N_IDENT )
    //         return LOL_NULL;

    //     pLoLNode = lol_parser_newnode( pParser->pPrev, N_ASSIGN, OP_NOTHING );
    //     pChild = tree_node_create( pLoLAst, &pLoLNode );
    //     tree_insert2( pLoLAst, pChild, pNode );
    //     lol_parser_expr( pParser, pLoLAst, pChild );
    //     pNode = pChild;
    // }

    switch (pParser->pCur->type) {

    case TOK_ASSIGN:
        op = OP_ASSIGN;
        break;

    case TOK_ADD_ASSIGN:
        op = OP_ADD_ASSIGN;
        break;

    case TOK_SUB_ASSIGN:
        op = OP_SUB_ASSIGN;
        break;

    case TOK_MUL_ASSIGN:
        op = OP_MUL_ASSIGN;
        break;

    case TOK_DIV_ASSIGN:
        op = OP_DIV_ASSIGN;
        break;

    case TOK_MOD_ASSIGN:
        op = OP_MOD_ASSIGN;
        break;

    case TOK_SHL_ASSIGN:
        op = OP_SHL_ASSIGN;
        break;

    case TOK_SHR_ASSIGN:
        op = OP_SHR_ASSIGN;
        break;

    case TOK_AND_ASSIGN:
        op = OP_AND_ASSIGN;
        break;

    case TOK_OR_ASSIGN:
        op = OP_OR_ASSIGN;
        break;

    case TOK_XOR_ASSIGN:
        op = OP_XOR_ASSIGN;
        break;

    default:
        if ( !lol_parser_stmt_end(pParser) )
            return LOL_NULL;

        return pAstNode ? tree_insert2(pLoLAst, pAstNode, pNode) : pNode;
    }

    pLoLNode = *(LoLNode **) pNode->data;

    if (pLoLNode->kind != N_IDENT &&
        pLoLNode->kind != N_MEMBER &&
        pLoLNode->kind != N_INDEX) {

        return LOL_NULL;
    }

    /*
     * Consume assignment operator.
     */
    PARSER_NEXT(pParser);

    pLoLNode = lol_parser_newnode(
        pParser->pPrev,
        N_ASSIGN,
        op
    );

    pChild = tree_node_create(pLoLAst, &pLoLNode);

    if (!pChild) {
        free( pLoLNode );
        return LOL_NULL;
    }

    tree_insert2(pLoLAst, pChild, pNode);

    if ( !(lol_parser_expr(pParser, pLoLAst, pChild) && lol_parser_stmt_end(pParser)) ) {
        tree_free( (LoLPtr) pChild );
        return LOL_NULL;
    }

    return tree_insert2( pLoLAst, pAstNode, pChild );
}

LoLParser *lol_parser(LoLStr szFName) {
    LoLParser *pParser;

    if ( pParser = (LoLParser *) malloc(sizeof(LoLParser)) ) {
        pParser->dwLoopDepth = 0;
        pParser->dwFuncDepth = 0;
        pParser->dwExprDepth = 0;
        pParser->pPrev = LOL_NULL;
        pParser->bErr = LOL_FALSE;
        pParser->pErrs = LOL_NULL;
        pParser->szFName = szFName;

        do {
            if ( !(pParser->sSrc = lol_readfile(pParser->szFName, &pParser->qwSize)) )
                break;

            if ( !(pParser->pLex = lol_lexer(pParser->sSrc, pParser->qwSize)) )
                break;

            if ( !(pParser->pCur = lol_lexer_scan(pParser->pLex)) )
                break;

            return pParser;
        } while ( LOL_FALSE );

        lol_parser_done( &pParser );
    }

    return pParser;
}

Tree *lol_parser_launch(LoLParser *pParser) {
    Tree *pLoLAst;
    LoLNode *pLoLNode;
    TreeNode *pNode;
    LoLToken *pProg;

    if ( !(pLoLAst = tree_init(sizeof(LoLNode *), malloc, lol_parser_freenode, lol_parser_printnode, LOL_NULL)) )
        return LOL_NULL;

    if ( !(pProg = lol_lexer_mktok(pParser->pLex, TOK_PROG, (LoLValue) lol_strdup("LoLProgram", 10), 0, 0)) ) {
        tree_cleanup( &pLoLAst );
        return LOL_NULL;
    }

    pLoLNode = lol_parser_newnode( pProg, N_PROGRAM, OP_NOTHING );
    pNode = tree_insert( pLoLAst, LOL_NULL, &pLoLNode );
    lol_lexer_dntok( &pProg );

    while ( pParser->pCur->type != TOK_EOF ) {
        lol_parser_skip( pParser );
        if ( pParser->pCur->type == TOK_EOF )
            break;
        
        if ( !lol_parser_stmt(pParser, pLoLAst, pNode) ) {
            tree_cleanup( &pLoLAst );
            break;
        }
        
    }

    return pLoLAst;
}

LoLNode *lol_parser_newnode(LoLToken *pTok, LoLNodeKind kind, LoLOpKind op_kind) {
    LoLNode *pNode; 

    if ( pNode = (LoLNode *) malloc(sizeof(LoLNode)) ) {
        pNode->kind = kind;
        pNode->op_kind = op_kind;
        pNode->dwLine = pTok->dwLine;
        pNode->qwPos = pTok->qwPos;

        switch ( pTok->type ) {
        case TOK_PROG:
        case TOK_IDENT:
        case TOK_STRING:
        case TOK_ERROR:
        case TOK_PATH:
            pNode->value = (LoLValue) lol_strdup( (LoLStr) pTok->value, strlen((LoLStr) pTok->value) );
            break;

        case TOK_INT:
        case TOK_FLOAT:
            pNode->value = (LoLValue) lol_memdup( (LoLBytes) pTok->value, sizeof(LoLQWord) );
            break;
        
        case TOK_TRUE:
        case TOK_FALSE:
            pNode->value = (LoLValue) malloc( sizeof(LoLBool) );
            if ( pNode->value )
                *( (LoLBool *) pNode->value ) = (LoLBool) ( pTok->type == TOK_TRUE );
            break;

        case TOK_BYTES:
            /* Steal ownership of the buffer. */
            pNode->value = pTok->value;
            pTok->value = LOL_NULL; /* Don't f**king free what ain't yours. */
            break;

        default:
            pNode->value = LOL_NULL;
        }
        
    }

    return pNode;
}

LoLVoid lol_parser_next(LoLParser *pParser, LoLToken *(*scan)(LoLexer*)) {
    lol_lexer_dntok( &pParser->pPrev );
    pParser->pPrev = pParser->pCur;
    pParser->pCur = scan( pParser->pLex );
}

LoLVoid lol_parser_skip(LoLParser *pParser) {
    while ( pParser->pCur->type == TOK_NEWLINE )
        PARSER_NEXT( pParser );
}

LoLVoid lol_parser_done(LoLParser **ppParser) {
    if ( *ppParser ) {
        lol_lexer_done( (LoLexer **) (*ppParser) );
        lol_lexer_dntok( &(*ppParser)->pPrev );
        lol_lexer_dntok( &(*ppParser)->pCur );
        if ( (*ppParser)->bErr && (*ppParser)->pErrs )
            llist_cleanup( &(*ppParser)->pErrs );
        if ( (*ppParser)->sSrc )
            free( (*ppParser)->sSrc );
        free( *ppParser );
        ( *ppParser ) = LOL_NULL;
    }
}

LoLVoid lol_err_register(LoLParser *pParser, LoLToken *pTok, LoLStr szErrMsg) {
    LoLErr err;

    if ( !(pParser->bErr && pParser->pErrs) ) {
        pParser->pErrs = llist_init();
        pParser->bErr = LOL_TRUE;
    }

    err.pTok = (LoLToken *) lol_memdup( (LoLBytes) pTok, sizeof(LoLToken) );
    err.szErr = lol_strdup( szErrMsg, strlen(szErrMsg) );
    llist_insert( pParser->pErrs, &err, sizeof(LoLErr), malloc, lol_err_free, lol_err_print, NULL );
}

LoLVoid lol_err_print(LoLPtr pErr) {
    printf( "\n\tErr: '%s' at Line %d\n", ((LoLErr *) pErr)->szErr, ((LoLErr *) pErr)->pTok->dwLine );
}

LoLVoid lol_err_free(LoLPtr pErr) {
    free( ((LoLErr *) pErr)->pTok );
    free( ((LoLErr *) pErr)->szErr );
    free( pErr );
}