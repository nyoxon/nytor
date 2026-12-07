#ifndef PARSER_H
#define PARSER_H

#include "terminal/input.h"

struct event parser_read_key(void);
int parser_has_pending_input(void);
void parser_reset_input(void);

#endif
