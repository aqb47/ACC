#ifndef SEM_H
#define SEM_H

#include "parser.h"
#include "hm.h"

#include <stdlib.h>
#include <stdio.h>

// Variable resolution stage of semantic analysis for returning program AST with unique identifier names
Program* resolve_variables(Program* c_program, HashMap* map);

#endif