#pragma once

#include <stdint.h>
#include "comandos.h"

#define MAX_LENGTH  1032
#define MIN_LENGTH   2

void init_protocol(void);

// rx functions
void procesar_trama(uint8_t b);
void hdr_payload(uint8_t b);
uint8_t trama_a_medias(void);
uint8_t trama_ready(void);
uint8_t validar_trama(void);
uint8_t get_opcode(void);
const uint8_t *req_data();
uint16_t       req_data_len();

// tx functions
uint8_t tx_in_progess(void);
void send_resp();
void armar_resp(uint8_t status);
uint8_t *resp_data();
void resp_set_len(uint16_t len); 

