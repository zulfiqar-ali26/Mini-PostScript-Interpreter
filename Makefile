#----------------------------------------------------------------------------------------
# Makefile for Unified Mini PostScript Interpreter (Standard C99)
# Architecture: single translation unit containing OperandStack, HashTable,
#                all 16 operators, evaluator, Windows viewer, and tests
# Targets:
#   make       -> builds GUI binary (interpreter.exe / interpreter)
#   make test  -> builds headless binary (GRAPHICS_HEADLESS) and runs --test, demo.ps
#                 (must exit 0), and error_demo.ps (stops at line 8, exits 1 on purpose)
#   make clean -> removes build artifacts
#----------------------------------------------------------------------------------------

CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra -Wpedantic -Werror
SRCS    = unified_interpreter.c

ifeq ($(OS),Windows_NT)
    TARGET   = interpreter.exe
    TEST_BIN = interpreter_test.exe
    GUI_LIBS = -lgdi32 -luser32
    RM       = del /Q
else
    TARGET   = interpreter
    TEST_BIN = interpreter_test
    GUI_LIBS = -lm
    RM       = rm -f
endif

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(GUI_LIBS)

test: $(SRCS)
	$(CC) $(CFLAGS) -DGRAPHICS_HEADLESS $(SRCS) -o $(TEST_BIN)
	./$(TEST_BIN) --test
	./$(TEST_BIN) tests/demo.ps
	-./$(TEST_BIN) tests/error_demo.ps

clean:
	$(RM) $(TARGET) $(TEST_BIN) 2>nul || true
