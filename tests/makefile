# unit tests
#   make test                 build and run everything
#   make test FILTER=perft    run only tests whose "suite.name" contains FILTER
#   make clean
#

CXX      ?= g++
SRC_DIR  ?= ..
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wno-unused-function -Wno-unused-variable
CXXFLAGS += -I$(SRC_DIR) -I$(SRC_DIR)/include

ifeq ($(OS),Windows_NT)
    EXE = chess_tests.exe
    RUN = $(EXE)
else
    EXE = chess_tests
    RUN = ./$(EXE)
endif

# cmd.exe has no rm, but sh does, decide by the shell
ifeq ($(findstring sh,$(notdir $(SHELL))),sh)
    CLEAN = rm -f $(EXE)
else
    CLEAN = if exist $(EXE) del /Q $(EXE)
endif

HEADERS = test_framework.h test_helpers.h test_bitboards.h test_movegen.h \
          test_position.h test_notations.h test_engine.h

$(EXE): test_main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) test_main.cpp -o $(EXE)

test: $(EXE)
	$(RUN) $(FILTER)

clean:
	$(CLEAN)

.PHONY: test clean