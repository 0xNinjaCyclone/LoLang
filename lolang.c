/*
    Author  => Abdallah Mohamed ( @0xNinjaCyclone )
    Email   => elsharifabdallah53@gmail.com
    Date    => August 27, 2026 - 03:28PM
    Why     => Just to revive my burnt-out mind and reclaim the skills that were all but killed off
                due to artificial intelligence and brain rot.
    Compile => gcc *.c -o lolang -DUSE_DALGO_STRUCTURES
*/

#include "lolang.h"

LoLInt main(LoLInt nArgs, LoLStrArr aArgs) {
    LoLParser *pParser;
    LoLCompiler *pCompiler;
    Tree *pLoLAst;
    LoLBuffer *pBuffer;
    LoLInt nSuccess = LOL_FAILURE;

    if ( nArgs <= 1 ) {
        fprintf( stderr, "\tUsage: %s <source_file.lol>", aArgs[0] );
        return LOL_FAILURE;
    }

    pParser = lol_parser( aArgs[1] );
    if ( pParser ) {
        puts( "Parsing ..." );
        if ( (pLoLAst = lol_parser_launch(pParser)) && !pParser->bErr ) {
            tree_print( pLoLAst );
            puts( "Parsing Don3 successfully -_-" );
            puts( "\nCompiling ..." );
            if ( pCompiler = lol_compiler_new(LOL_COMPILER_NONE) ) {
                LoLCompileStatus s;
                if ( (s = lol_compiler_compile_ast(pCompiler, pLoLAst)) == LoLCompileSuccess ) {
                    if ( pBuffer = lol_object_build(pCompiler) ) {
                        lol_object_check( pBuffer ) ? lol_object_print( pBuffer ) : puts( "Invalid object!" );
                        lol_buffer_done( &pBuffer );
                    }
                    puts( "Compiling Don3 successfully -_-" );
                } else {
                    switch ( s ) {
                    case LoLCompileCodeGenerationError:
                        puts( "Code Generation error" );
                        break;
                    case LoLCompileInternalError:
                        puts( "Compiler error" );
                        break;
                    case LoLCompileParsingError:
                        puts( "Parsing error!" );
                        break;
                    default:
                        puts( "Unknown reason!" );
                    }
                }

                if ( pCompiler->bHasErr )
                    for (
                        LoLCompilerErr *pErr = (LoLCompilerErr *) llist_getitem( pCompiler->pErrs );
                        pErr;
                        pErr = (LoLCompilerErr *) llist_next( pCompiler->pErrs )
                    ) {
                        puts( pErr->szErr );
                        if ( pErr->pNode )
                            printf( "Code at line %d\n", LOL_COMPILER_NODE_GET(pErr->pNode)->dwLine );
                    }
                lol_compiler_done( &pCompiler );
            }
            
            nSuccess = LOL_SUCCESS;
        } 

        if ( pLoLAst )
            tree_cleanup( &pLoLAst );
        
        if ( pParser->bErr && pParser->pErrs ) {
            llist_print( pParser->pErrs );
        }

        lol_parser_done( &pParser );
    }

    return nSuccess;
}