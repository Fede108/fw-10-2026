#pragma once

#include "includes.h"
#include "cmd_protocol_defs.h"
#include <stdint.h>

#define ADC_OFF_CLK_DIVIDER 0
#define ADC_OFF_MODE        4
#define ADC_OFF_NUM_SAMPLES 5
#define ADC_LENGTH          (ADC_OFF_NUM_SAMPLES + 2)
#define ADC_MAX_SAMPLES     256
#define ADC_MIN_SAMPLES     1
_Static_assert(4u * ADC_MAX_SAMPLES <= MAX_RESPONSE, "adc response exceeds limit");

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

_Static_assert(4u * MEMR_MAX_WORDS <= MAX_RESPONSE, "mem_read response exceeds limit");
_Static_assert(MEMW_LENGTH(MEMW_MAX_WORDS) <= MAX_REQUEST, "mem_write request exceeds limit");

#define LED_OFF_OP          0
#define LED_OFF_VALUE       1
#define LED_LENGTH_SET      (LED_OFF_VALUE + 1)
#define LED_LENGTH_GET      1

command_execute_fn cmd_execute;
