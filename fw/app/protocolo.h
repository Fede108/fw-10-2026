#pragma once

#include <stdint.h>
#include "cmd_protocol_defs.h"

/* registra la funcion que implementa command_execute */
void  set_cmd_executor(command_execute_fn cmd_exec);

/**
 * avanza fsm de recepcion
 *  0  byte procesado
 * -1  hay una trama lista sin procesar (no se consume el byte)
 */
int req_put_byte(uint8_t b); 

/* descarta una trama en curso */
void req_reset();

/* retorna 1 si hay una trama en curso */
uint8_t req_a_medias();

/* retorna 1 si hay una trama (valida o invalida) lista para procesar
   mientras sea 1, req_put_byte() rechaza bytes */
uint8_t req_ready();

/**
 * valida la trama, ejecuta el comando y arma la respuesta
 *  0  si se consumio la trama 
 * -1  si : 
 *     - no hay trama lista 
 *     - hay una respuesta pendiente sin enviar
 *     - no hay ejecutor registrado
 */
int process_and_execute();

/* retorna 1 mientras queden bytes de respuesta por enviar */
uint8_t resp_pending();

/*
 * entrega en *c el siguiente byte de la respuesta
 *   0 *c es valido
 *  -1 no hay respuesta pendiente 
 */
int resp_get_byte(uint8_t *c);
