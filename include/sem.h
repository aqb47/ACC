#ifndef SEM_H
#define SEM_H

#define MAX_VAR_EXTRA_IDENT_LENGTH 14

#include "parser.h"
#include "hm.h"

#include <stdlib.h>
#include <stdio.h>

// Variable resolution stage of semantic analysis for returning program AST with unique identifier names
Program* resolve_variables(Program* c_program, HashMap* unresolved_map, HashMap* resolved_map);

#endif