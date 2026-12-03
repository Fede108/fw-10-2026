#pragma once

#include "includes.h"
#include "cmd_protocol_defs.h"
#include <stdint.h>

#define MAX_PAYLOAD  1032
#define MIN_LENGTH   2
#define MAX_SAMPLES  256
#define SILENCE_CLOCKS  40000u

typedef enum {
    RX_HDR0, RX_HDR1, RX_LEN_LSB, RX_LEN_MSB, RX_PAYLOAD, RX_CRC, RX_FOOTER0, RX_FOOTER1
} rx_state_t;

typedef struct {
    rx_state_t state;
    uint16_t   length;
    uint16_t   idx;
    uint8_t    crc;
    uint8_t    status;
    uint8_t    ready;
    uint8_t    payload[MAX_PAYLOAD];
} rx_packet;

typedef enum {
    TX_HDR, TX_PAYLOAD, TX_CRC
} tx_state_t;

typedef struct {
    tx_state_t state;
    uint16_t size;
    uint16_t idx;
    uint8_t  flag;
    uint8_t  status;
    uint8_t  opcode;
    uint8_t  crc;
    uint8_t  payload[MAX_PAYLOAD] __attribute__((aligned(4)));
} tx_packet;


// los campos se envian en formato little-endian y se guardan
// en payload[] en el orden en el que llegan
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

#define OFF_OPCODE          0

#define MEM_MIN_WORDS      1
#define MEM_MAX_WORDS      256

/* ADC: clk_divider(4) mode(1) num_samples(2) */
#define ADC_OFF_CLK_DIVIDER 1
#define ADC_OFF_MODE        5
#define ADC_OFF_NUM_SAMPLES 6
#define ADC_LENGTH          8+1    

/* DMA: src(4) dst(4) size_words(4) */
#define DMA_OFF_SRC         1
#define DMA_OFF_DST         5
#define DMA_OFF_SIZE_WORDS  9
#define DMA_LENGTH         13 + 1
#define IS_WORD_ALIGNED(a)  (((a) & 0x3) == 0)

/* Memory read: addr(4) length_words(2) */
#define MEM_OFF_ADDR        1
#define MEM_OFF_NWORDS      5
#define MEMR_LENGTH         7 + 1

/* Memory write: addr(4) length_words(2) data(length_words*4) */
#define MEMW_OFF_DATA       7
#define MEMW_LENGTH(n)  (MEMW_OFF_DATA + 1 + 4u * (n))   /* max 7 + 1024 = 1031 */

/* LED: op(1) [value(1) only if SET] */
#define LED_OFF_OP          1
#define LED_OFF_VALUE       2
#define LED_OP_SET          0x00
#define LED_OP_GET          0x01
#define LED_LENGTH_SET  3 + 1
#define LED_LENGTH_GET  2 + 1

uint8_t adc_acquisition(const rx_packet *rx, tx_packet *tx);
uint8_t dma_transfer(const rx_packet *rx, tx_packet *tx);
uint8_t mem_read(const rx_packet *rx, tx_packet *tx);
uint8_t mem_write(const rx_packet *rx, tx_packet *tx);
uint8_t led_command(const rx_packet *rx, tx_packet *tx);

