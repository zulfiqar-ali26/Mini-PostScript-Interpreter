#include "interpreter.h"

#include <stdio.h>
#include <string.h>

static void printUsage(const char *program)
{
    fprintf(stderr,
            "Usage: %s [--help | --test | <script.ps>]\n"
            "Run without arguments for the interactive interpreter.\n",
            program);
}

int main(int argc, char *argv[])
{
    if (argc == 1) {
        return runInteractive();
    }

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        printUsage(argv[0]);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--test") == 0) {
        return runSelfTests() == OK ? 0 : 1;
    }
    if (argc == 2) {
        return runFile(argv[1]) == OK ? 0 : 1;
    }

    printUsage(argv[0]);
    return 2;
}
