// unit tests for the chess engine headers
//
// build and run:
//   g++ -std=c++17 -O2 -I.. -Istubs test_main.cpp -o chess_tests -pthread && ./chess_tests
// or use the Makefile in this folder
//
// usage: chess_tests [filter] [--list]
//   filter   run only tests whose "suite.name" contains the text, e.g. "perft" or "castling.rights"
//
// the project headers define globals, so everything is compiled as a single translation unit

#include "test_helpers.h"

#include "test_bitboards.h"
#include "test_movegen.h"
#include "test_position.h"
#include "test_notations.h"
#include "test_engine.h"

int main(int argc, char** argv){
    const char* filter = NULL;
    bool list_only = false;
    for(int i = 1; i < argc; i++){
        if(strcmp(argv[i], "--list") == 0) list_only = true;
        else filter = argv[i];
    }

    init_chess();
    init_engine();

    int result = test_run_all(filter, list_only);

    clean_engine();
    return result;
}
