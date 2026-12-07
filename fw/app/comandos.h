#pragma once

#include "includes.h"
#include "cmd_protocol_defs.h"
#include <stdint.h>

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

#define MAX_SAMPLES        256
#define MEM_MIN_WORDS      1
#define MEM_MAX_WORDS      256

/* ADC: clk_divider(4) mode(1) num_samples(2) */
#define ADC_OFF_CLK_DIVIDER 0
#define ADC_OFF_MODE        4
#define ADC_OFF_NUM_SAMPLES 5
#define ADC_LENGTH          (4 + 1 + 2)

/* DMA: src(4) dst(4) size_words(4) */
#define DMA_OFF_SRC         0
#define DMA_OFF_DST         4
#define DMA_OFF_SIZE_WORDS  8
#define DMA_LENGTH          (4 + 4 + 4)
#define IS_WORD_ALIGNED(a)  (((a) & 0x3) == 0)

/* Memory read: addr(4) length_words(2) */
#define MEM_OFF_ADDR        0
#define MEM_OFF_NWORDS      4
#define MEMR_LENGTH         (4 + 2)

/* Memory write: addr(4) length_words(2) data(length_words*4) */
#define MEMW_OFF_DATA       6
#define MEMW_LENGTH(n)      (MEMW_OFF_DATA + 4u * (n))   /* max 6 + 1024 = 1030 */

/* LED: op(1) [value(1) only if SET] */
#define LED_OFF_OP          0
#define LED_OFF_VALUE       1
#define LED_OP_SET          0x00
#define LED_OP_GET          0x01
#define LED_LENGTH_SET      (1 + 1)
#define LED_LENGTH_GET      (1)

uint8_t adc_acquisition();
uint8_t dma_transfer();
uint8_t mem_read();
uint8_t mem_write();
uint8_t led_command();
