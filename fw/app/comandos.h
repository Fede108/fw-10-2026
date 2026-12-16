#pragma once

#include "includes.h"
#include "cmd_protocol_defs.h"
#include <stdint.h>

#define OFF_SHIFT_BITS(off)     (((off) % 4u) * 8u)

#define ADC_OFF_CLK_DIVIDER 0
#define ADC_OFF_MODE        4
#define ADC_OFF_NUM_SAMPLES 5
#define ADC_LENGTH          (ADC_OFF_NUM_SAMPLES + 2)
#define ADC_MAX_SAMPLES     256
#define ADC_MIN_SAMPLES     1

#define ADC_NUM_SAMPLES_SHIFT   OFF_SHIFT_BITS(ADC_OFF_NUM_SAMPLES)

#define DMA_OFF_SRC         0
#define DMA_OFF_DST         4
#define DMA_OFF_SIZE_WORDS  8
#define DMA_LENGTH          (DMA_OFF_SIZE_WORDS + 4)

#define MEM_OFF_ADDR        0
#define MEM_OFF_NWORDS      4
#define MEMR_LENGTH         (MEM_OFF_NWORDS + 2)
#define MEMR_MIN_WORDS       1
#define MEMR_MAX_WORDS      256
#define MEMW_OFF_DATA       (MEM_OFF_NWORDS + 2)
#define MEMW_LENGTH(n)      (MEMW_OFF_DATA + 4u * (n))
#define MEMW_MIN_WORDS       1
#define MEMW_MAX_WORDS      256

#define MEMW_RIGHT_SHIFT         OFF_SHIFT_BITS(MEMW_OFF_DATA)
#define MEMW_LEFT_SHIFT          (32u - OFF_SHIFT_BITS(MEMW_OFF_DATA))

#define LED_OFF_OP          0
#define LED_OFF_VALUE       1
#define LED_LENGTH_SET      (LED_OFF_VALUE + 1)
#define LED_LENGTH_GET      1

uint8_t cmd_execute(uint8_t op, const uint32_t *req, uint16_t req_len_bytes,
                    uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes);
