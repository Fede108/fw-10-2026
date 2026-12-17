#pragma once

#include <stdint.h>
#include "cmd_protocol_defs.h"

void  set_cmd_executor(command_execute_fn cmd_exec);

// rx
int     req_put_byte(uint8_t b);
void    req_reset();
uint8_t req_a_medias();
uint8_t req_ready();

// valida la trama, ejecuta el comando y arma la respuesta
int    process_and_execute();

// tx
uint8_t resp_pending();
int     resp_get_byte(uint8_t *c);
