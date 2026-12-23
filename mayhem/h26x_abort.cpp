// Compiles upstream's src/utility/H26xParsers.cpp unchanged, except that its one error exit, `exit(30)` in
// readGE() on a truncated exp-Golomb code, becomes abort(). libFuzzer reports exit() as an uncategorized
// "fuzz target exited" and it ends the input early; abort() is a crash with a stack that Mayhem can triage.
// The headers are included first so the macro only rewrites the call in the parser's own code.
#include <cmath>
#include <cstdlib>
#include <tuple>
#include <vector>

#include "utility/H26xParsers.hpp"
#include "depthai/utility/Memory.hpp"

#define exit(code) abort()
#include "../src/utility/H26xParsers.cpp"
