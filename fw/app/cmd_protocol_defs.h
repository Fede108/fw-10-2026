#ifndef CMD_PROTOCOL_DEFS_H
#define CMD_PROTOCOL_DEFS_H

#include <stdint.h>

/* Constantes del protocolo del hito 2 (ver la consigna, secciones de protocolo y comandos).
 * Solo constantes: la logica (sincronizacion, CRC, validaciones, comandos) la escribe cada grupo. */
#define PKT_HEADER_0        0xA5
#define PKT_HEADER_1        0x5A
#define PKT_FOOTER_0        0xC3
#define PKT_FOOTER_1        0x3C

#define OP_ADC              0x01
#define OP_DMA              0x02
#define OP_MEM_READ         0x03
#define OP_MEM_WRITE        0x04
#define OP_LED              0x05
#define OP_RESPONSE_FLAG    0x80    /* OPCODE_RESP = OPCODE_REQUEST | 0x80 */

#define N_OP                (OP_LED + 1)

#define LED_OP_SET          0x00
#define LED_OP_GET          0x01

#define STATUS_OK                   0x00
#define STATUS_ERROR_CRC            0x01
#define STATUS_ERROR_LENGTH         0x02
#define STATUS_ERROR_UNKNOWN_OPCODE 0x03
#define STATUS_ERROR_INVALID_PARAM  0x04
#define STATUS_ERROR_HW             0x05

#define MAX_REQUEST     1030
#define MAX_RESPONSE    (256*4)

/**
 * se debe:
 *   -  retornar el status del comando recien ejecutado
 *   -  respetar el buffer de escritura con el limite maximo de la respuesta (resp_max_bytes)
 *   -  comprobar que el length del request particular sea el mismo que el req_len_bytes   
 */
typedef uint8_t command_execute_fn(uint8_t op, const uint32_t *req, uint16_t req_len_bytes,
                                uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes);


// los campos se envian en formato little-endian 
// usarlas en lugar de castear req a uint16_t* / uint32_t*, que es comportamiento indefinido (la direccion puede no estar alineada a 2 o 4 bytes)
static inline uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t read_le32(const uint8_t *p)
{
    return  (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

#endif /* CMD_PROTOCOL_DEFS_H */
