
#include "lolang.h"

static TreeNode *lol_expr_primary(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode = NULL;
    TreeNode *pChild;
    LoLNode *pLoLNode;
    LoLTokenType t;

    t = pParser->pCur->type;

    if ( t == TOK_ERROR ) {
        lol_err_register( pParser, pParser->pCur, pParser->pCur->value );
        return LOL_NULL;
    }

    if ( t == TOK_NOTHING ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_NOTHING, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );
        return pNode;
    }

    if ( t == TOK_STRING ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_STRING, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );
        return pNode;
    }

    if ( t == TOK_BYTES ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_BYTES, OP_NOTHING );
        return tree_node_create( pLoLAst, &pLoLNode );
    }

    if ( t == TOK_INT || t == TOK_FLOAT ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, t == TOK_INT ? N_LIT_INT : N_LIT_FLOAT, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );
        return pNode;
    }

    if ( t == TOK_IDENT ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_IDENT, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );
        return pNode;
    }

    if ( t == TOK_TRUE || t == TOK_FALSE ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_BOOL, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );
        return pNode;
    }

    if ( t == TOK_LPAREN ) {  
        PARSER_NEXT( pParser );      
        if ( !(pNode = lol_parser_expr(pParser, pLoLAst, NULL)) )
            return LOL_NULL;
        if ( pParser->pCur->type != TOK_RPAREN ) {
            lol_err_register( pParser, pParser->pCur, "expressions must closed with ')'" );
            goto EXPR_PRIMARY_FAIL;
        }
        PARSER_NEXT( pParser );
        return pNode;
    }

    if ( t == TOK_LBRACKET ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_LIST, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );

        if ( pParser->pCur->type != TOK_RBRACKET )
            while ( LOL_TRUE ) {
                lol_parser_skip( pParser );
                if ( !lol_parser_expr(pParser, pLoLAst, pNode) ) {
                    tree_free( (LoLPtr) pNode );
                    return LOL_NULL;
                }
                if ( pParser->pCur->type != TOK_COMMA )
                    break;
                PARSER_NEXT( pParser );
            }

        lol_parser_skip( pParser );
        if ( pParser->pCur->type != TOK_RBRACKET ) {
            lol_err_register( pParser, pParser->pCur, "lists must closed with ']'" );
            goto EXPR_PRIMARY_FAIL;
        }
        
        PARSER_NEXT( pParser );
        return pNode;
    }

    if ( t == TOK_LBRACE ) {
        PARSER_NEXT( pParser );
        pLoLNode = lol_parser_newnode( pParser->pPrev, N_LIT_MAP, OP_NOTHING );
        pNode = tree_node_create( pLoLAst, &pLoLNode );

        if ( pParser->pCur->type != TOK_RBRACE )
            while ( LOL_TRUE ) {
                lol_parser_skip( pParser );

                pLoLNode = lol_parser_newnode( pParser->pCur, N_MAP_PAIR, OP_NOTHING );
                pChild = tree_node_create( pLoLAst, &pLoLNode );
                if ( !lol_parser_expr(pParser, pLoLAst, pChild) ) {
                    tree_free( (LoLPtr) pChild );
                    goto EXPR_PRIMARY_FAIL;
                }
                
                if ( pParser->pCur->type != TOK_COLON ) {
                    tree_free( (LoLPtr) pChild );
                    lol_err_register( pParser, pParser->pCur, "':' expected after key" );
                    goto EXPR_PRIMARY_FAIL;
                }

                PARSER_NEXT( pParser );
                if ( !lol_parser_expr(pParser, pLoLAst, pChild) ) {
                    tree_free( (LoLPtr) pChild );
                    goto EXPR_PRIMARY_FAIL;
                }
                tree_insert2( pLoLAst, pNode, pChild );
                if ( pParser->pCur->type != TOK_COMMA )
                    break;
                    
                PARSER_NEXT( pParser );
            }

        lol_parser_skip( pParser );
        if ( pParser->pCur->type != TOK_RBRACE ) {
            lol_err_register( pParser, pParser->pCur, "'}' expected to close map" );
            goto EXPR_PRIMARY_FAIL;
        }

        PARSER_NEXT( pParser );
        return pNode;
    }

    PARSER_NEXT( pParser );
    lol_err_register( pParser, pParser->pPrev, "Invalid expression!" );

EXPR_PRIMARY_FAIL:
    if ( pNode )
        tree_free( (LoLPtr) pNode );
    return LOL_NULL;
}

static TreeNode *lol_expr_postfix(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pChild;
    TreeNode *pNode;
    LoLNode *pLoLNode;

    if ( pChild = lol_expr_primary(pParser, pLoLAst) )
        while ( LOL_TRUE ) {

            if ( pParser->pCur->type == TOK_LPAREN ) {
                /* function call: ident(args...) */
                pLoLNode = *(LoLNode **) pChild->data;

                /* Is callable expr!? */
                if ( pLoLNode->kind == N_IDENT || pLoLNode->kind == N_MEMBER ||
                    pLoLNode->kind == N_INDEX || pLoLNode->kind == N_CALL ) {

                    pLoLNode = lol_parser_newnode( pParser->pCur, N_CALL, OP_NOTHING );
                    pNode = tree_node_create( pLoLAst, &pLoLNode );
                    pChild = tree_insert2( pLoLAst, pNode, pChild );
                    PARSER_NEXT( pParser );

                    /* Args */
                    if ( pParser->pCur->type != TOK_RPAREN )
                        while ( LOL_TRUE ) {
                            lol_parser_skip( pParser );
                            if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
                                return LOL_NULL;
                            if ( pParser->pCur->type != TOK_COMMA )
                                break;
                            PARSER_NEXT( pParser );
                        }
                    
                    lol_parser_skip( pParser );
                    if ( pParser->pCur->type != TOK_RPAREN ) {
                        /* Err: function calls must end with ) */
                        lol_err_register( pParser, pParser->pCur, "function calls must end with ')'" );
                        return LOL_NULL;
                    }

                    pChild = pNode;
                    PARSER_NEXT( pParser );

                } else {
                    /* implicit multiplication: <expr> (<expr>)  e.g. 4 (a + b) */
                    PARSER_NEXT( pParser );
                    pLoLNode = lol_parser_newnode( pParser->pPrev, N_BINOP, OP_MUL );
                    pNode = tree_node_create( pLoLAst, &pLoLNode );
                    tree_insert2( pLoLAst, pNode, pChild );
                    if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
                        return LOL_NULL;
                    if ( pParser->pCur->type != TOK_RPAREN ) {
                        lol_err_register( pParser, pParser->pCur, "expected ')' to close parenthesized factor" );   
                        return LOL_NULL;                     
                    }
                    pChild = pNode;
                    PARSER_NEXT( pParser );
                } 
            }

            /* Index */
            else if ( pParser->pCur->type == TOK_LBRACKET ) {
                PARSER_NEXT( pParser );
                pLoLNode = lol_parser_newnode( pParser->pPrev, N_INDEX, OP_NOTHING );
                pNode = tree_node_create( pLoLAst, &pLoLNode );
                tree_insert2( pLoLAst, pNode, pChild );
                if ( !lol_parser_expr(pParser, pLoLAst, pNode) )
                    return LOL_NULL;
                if ( pParser->pCur->type != TOK_RBRACKET ) {
                    lol_err_register( pParser, pParser->pCur, "expected ']' to close index" ); 
                    return LOL_NULL;                   
                }
                pChild = pNode;
                PARSER_NEXT( pParser );
            }

            /* Member: obj.member */
            else if ( pParser->pCur->type == TOK_DOT ) {
                PARSER_NEXT( pParser );
                if ( pParser->pCur->type != TOK_IDENT ) {
                    /* Err: WTF!? */
                    lol_err_register( pParser, pParser->pCur, "member identifier expected!" );
                    return LOL_NULL;
                }

                /* Member Object */
                pLoLNode = lol_parser_newnode( pParser->pPrev, N_MEMBER, OP_NOTHING );
                pNode = tree_node_create( pLoLAst, &pLoLNode );
                tree_insert2( pLoLAst, pNode, pChild );
                /* Member */
                pLoLNode = lol_parser_newnode( pParser->pCur, N_IDENT, OP_NOTHING );
                pChild = tree_node_create( pLoLAst, &pLoLNode );
                tree_insert2( pLoLAst, pNode, pChild );
                pChild = pNode;
                PARSER_NEXT( pParser );
            }

            else if ( pParser->pCur->type == TOK_INC || pParser->pCur->type == TOK_DEC ) {
                pLoLNode = *(LoLNode **) pChild->data;
                if ( pLoLNode->kind != N_IDENT && pLoLNode->kind != N_MEMBER && pLoLNode->kind != N_INDEX ) {        
                    lol_err_register( pParser, pParser->pCur, "++/-- requires something assignable!" );
                    return LOL_NULL;
                }

                pLoLNode = lol_parser_newnode( pParser->pCur, N_UNOP, (pParser->pCur->type == TOK_INC) ? OP_POST_INC : OP_POST_DEC ); 
                pNode = tree_node_create( pLoLAst, &pLoLNode );
                tree_insert2( pLoLAst, pNode, pChild );
                pChild = pNode;
                PARSER_NEXT( pParser );
            }

            else 
                break;
        }

    return pChild;
}

static TreeNode *lol_expr_unary(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pChild;
    TreeNode *pNode;
    LoLNode *pLoLNode;
    LoLTokenType t;
    LoLOpKind op;

    t = pParser->pCur->type;

    if ( t == TOK_MINUS || t == TOK_NOT || t == TOK_BIT_NOT || t == TOK_DEC || t == TOK_INC ) {
        if ( t == TOK_DEC || t == TOK_INC )
            op = ( t == TOK_DEC ) ? OP_PRE_DEC : OP_PRE_INC;
        else
            op = ( t == TOK_MINUS ) ? OP_NEG : t == TOK_NOT ? OP_NOT : OP_BIT_NOT;
        pLoLNode = lol_parser_newnode( pParser->pCur, N_UNOP, op );
        PARSER_NEXT( pParser );
        
        if ( !(pNode = lol_expr_unary(pParser, pLoLAst)) ) {
            free( pLoLNode );
            return LOL_NULL;
        }

        pChild = tree_node_create(pLoLAst, &pLoLNode);
        tree_insert2( pLoLAst, pChild, pNode );
        return pChild;
    }

    return lol_expr_postfix( pParser, pLoLAst );
}

static TreeNode *lol_expr_pow(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;

    if ( pLeft = lol_expr_unary(pParser, pLoLAst) )
        if ( pParser->pCur->type == TOK_POW ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, OP_POW );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_pow(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
        }

    return pLeft;
}

static TreeNode *lol_expr_term(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;

    if ( pLeft = lol_expr_pow(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_STAR || t == TOK_SLASH || t == TOK_PERCENT ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, (t == TOK_STAR) ? OP_MUL : (t == TOK_SLASH) ? OP_DIV : OP_MOD );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_pow(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;
        }
    }

    return pLeft;
}

static TreeNode *lol_expr_arithmetic(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;

    if ( pLeft = lol_expr_term(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_MINUS || t == TOK_PLUS ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, (t == TOK_PLUS) ? OP_ADD : OP_SUB );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_term(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;
        }
    }

    return pLeft;
}

static TreeNode *lol_expr_b_shift(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;

    if ( pLeft = lol_expr_arithmetic(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_BIT_SHL || t == TOK_BIT_SHR ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, (t == TOK_BIT_SHL) ? OP_BIT_SHL : OP_BIT_SHR );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_arithmetic(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;
        }
    }

    return pLeft;
}

static TreeNode *lol_expr_b_and(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;

    if ( pLeft = lol_expr_b_shift(pParser, pLoLAst) )
        while ( pParser->pCur->type == TOK_BIT_AND ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, OP_BIT_AND );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_b_shift(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
        }

    return pLeft;
}

static TreeNode *lol_expr_b_orxor(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;

    if ( pLeft = lol_expr_b_and(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_BIT_OR || t == TOK_BIT_XOR ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, (t == TOK_BIT_OR) ? OP_BIT_OR : OP_BIT_XOR );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_b_and(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;
        }
    }

    return pLeft;
}

static TreeNode *lol_expr_relational(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;
    LoLOpKind k;

    if ( pLeft = lol_expr_b_orxor(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_LT || t == TOK_LE || t == TOK_GT || t == TOK_GE ||
                t == TOK_KW_LT || t == TOK_KW_LE || t == TOK_KW_GT || t == TOK_KW_GE ) {

            if ( t == TOK_LT || t == TOK_KW_LT )
                k = OP_LT;
            else if ( t == TOK_LE || t == TOK_KW_LE )
                k = OP_LE;
            else if ( t == TOK_GT || t == TOK_KW_GT )
                k = OP_GT;
            else
                k = OP_GE;

            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, k );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_b_orxor(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;
        }
    }

    return pLeft;
}

static TreeNode *lol_expr_eq(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;
    LoLTokenType t;

    if ( pLeft = lol_expr_relational(pParser, pLoLAst) ) {
        t = pParser->pCur->type;

        while ( t == TOK_EQ || t == TOK_NEQ || t == TOK_KW_EQ || t == TOK_KW_NE || t == TOK_IN ) {
            if ( t == TOK_IN )
                pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, OP_IN );
            else
                pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, (t == TOK_EQ || t == TOK_KW_EQ) ? OP_EQ : OP_NE );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_relational(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
            t = pParser->pCur->type;

        }
    }

    return pLeft;
}

static TreeNode *lol_expr_and(LoLParser *pParser, Tree *pLoLAst) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;

    if ( pLeft = lol_expr_eq(pParser, pLoLAst) )
        while ( pParser->pCur->type == TOK_AND ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, OP_AND );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_eq(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
        }

    return pLeft;
}

static TreeNode *lol_expr_or(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    TreeNode *pLeft;
    TreeNode *pRight;
    LoLNode *pLoLNode;

    if ( pLeft = lol_expr_and(pParser, pLoLAst) )
        while ( pParser->pCur->type == TOK_OR ) {
            pLoLNode = lol_parser_newnode( pParser->pCur, N_BINOP, OP_OR );
            PARSER_NEXT( pParser );
            pNode = tree_node_create( pLoLAst, &pLoLNode );
            tree_insert2( pLoLAst, pNode, pLeft );
            if ( !(pRight = lol_expr_and(pParser, pLoLAst)) ) {
                tree_free( (LoLPtr) pNode );
                return LOL_NULL;
            }
            tree_insert2( pLoLAst, pNode, pRight );
            pLeft = pNode;
        }

    return pLeft;
}

static TreeNode *lol_expr_conditional(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pNode;
    LoLNode *pLoLNode;
    TreeNode *pValue;
    TreeNode *pCond;
    TreeNode *pAlter;

    if ( !(pValue = lol_expr_or(pParser, pLoLAst, pAstNode)) )
        return LOL_NULL;

    if ( pParser->pCur->type != TOK_IF )
        return pValue;

    pLoLNode = lol_parser_newnode( pParser->pCur, N_TERNARY_COND, OP_NOTHING );

    PARSER_NEXT( pParser );

    /* Parse the condition. */
    if ( !(pCond = lol_expr_or(pParser, pLoLAst, pAstNode)) ) {
        free( pLoLNode );
        return LOL_NULL;
    }

    if ( pParser->pCur->type != TOK_ELSE ) {
        lol_err_register( pParser, pParser->pCur, "'else' expected in conditional expression" );
        free( pLoLNode );
        return LOL_NULL;
    }

    PARSER_NEXT( pParser );

    /* Recursively parse the alternative. */
    if ( pParser->dwExprDepth >= LOL_MAX_EXPR_DEPTH ) {
        lol_err_register( pParser, pParser->pCur, "maximum expression nesting depth exceeded" );
        free( pLoLNode );
        return LOL_NULL;
    }

    pParser->dwExprDepth++;
    pAlter = lol_expr_conditional( pParser, pLoLAst, pAstNode );
    pParser->dwExprDepth--;

    if ( !pAlter ) {
        free( pLoLNode );
        return LOL_NULL;
    }

    pNode = tree_node_create( pLoLAst, &pLoLNode );
    tree_insert2( pLoLAst, pNode, pCond );
    tree_insert2( pLoLAst, pNode, pValue );
    tree_insert2( pLoLAst, pNode, pAlter );
    return pNode;
}

TreeNode *lol_parser_expr(LoLParser *pParser, Tree *pLoLAst, TreeNode *pAstNode) {
    TreeNode *pLeft;

    if ( pParser->dwExprDepth++ >= LOL_MAX_EXPR_DEPTH ) {
        lol_err_register( pParser, pParser->pCur, "maximum expression nesting depth exceeded" );
        return LOL_NULL;
    }

    pLeft = lol_expr_conditional( pParser, pLoLAst, pAstNode );

    if ( pLeft && pAstNode )
        pLeft = tree_insert2( pLoLAst, pAstNode, pLeft );

    pParser->dwExprDepth--;

    return pLeft;
}