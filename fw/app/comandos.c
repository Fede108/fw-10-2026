#include "shared_res.h"
#include "comandos.h"
#include "adc.h"
#include "dma.h"
#include "led.h"
#include <stddef.h>

#define MCU_RESET_ADDR 0x40014u
#define WORDS_TO_BYTES(w) ((uint32_t)(w) * 4u)

static uint8_t is_word_aligned(uint32_t addr)
{
    return (addr & 0x3) == 0;
}

static uint8_t adc_acquisition(const uint32_t *req, uint16_t req_len_bytes,
                               uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    if (req_len_bytes != ADC_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t clk_divider = req[ADC_OFF_CLK_DIVIDER / 4];
    uint16_t num_samples = (uint16_t)(req[ADC_OFF_NUM_SAMPLES / 4] >> ADC_NUM_SAMPLES_SHIFT);

    if (num_samples < ADC_MIN_SAMPLES || num_samples > ADC_MAX_SAMPLES)  
        return STATUS_ERROR_INVALID_PARAM;
    
    if (WORDS_TO_BYTES(num_samples) > resp_max_bytes)    
        return STATUS_ERROR_INVALID_PARAM;

    adc_init(clk_divider);
    adc_read(resp, num_samples);
    
    *resp_len_bytes = WORDS_TO_BYTES(num_samples);
    
    return STATUS_OK;
}

static uint8_t in_region(uint32_t addr, uint32_t size, uint32_t start, uint32_t rsize)
{
    return addr >= start && size <= rsize && addr - start <= rsize - size;
}

static uint8_t mcu_reset_region(uint32_t addr, uint32_t size)
{
    if(addr <= MCU_RESET_ADDR && addr+size > MCU_RESET_ADDR)
        return 1;
    else 
        return 0;
}

static uint8_t valid_addr(uint32_t addr, uint32_t size)
{
    return in_region(addr, size, ADDR_START_INST,     ADDR_SIZE_INST)
        || in_region(addr, size, ADDR_START_DATA,     ADDR_SIZE_DATA)
        || in_region(addr, size, ADDR_START_REG_FILE, ADDR_SIZE_REG_FILE);
}

static uint8_t dma_transfer(const uint32_t *req, uint16_t req_len_bytes, uint32_t *resp,
                            uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    if (req_len_bytes != DMA_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t src_addr   = req[DMA_OFF_SRC / 4];
    uint32_t dst_addr   = req[DMA_OFF_DST / 4];
    uint32_t size_words = req[DMA_OFF_SIZE_WORDS / 4];

    if (!is_word_aligned(src_addr) || !is_word_aligned(dst_addr))
        return STATUS_ERROR_INVALID_PARAM;

    if (size_words == 0 || size_words > (UINT32_MAX >> 2))
        return STATUS_ERROR_INVALID_PARAM;

    // comparamos en bytes ya que las definiciones de las regiones de memoria estan en bytes
    uint32_t size_bytes = WORDS_TO_BYTES(size_words);
    if (!valid_addr(src_addr, size_bytes) || !valid_addr(dst_addr, size_bytes))
        return STATUS_ERROR_INVALID_PARAM;

    if(mcu_reset_region(dst_addr, size_bytes))
        return STATUS_ERROR_INVALID_PARAM;

    dma_copy((uint32_t *)src_addr, (uint32_t *)dst_addr, size_words);

    return STATUS_OK;
}

static uint8_t mem_read(const uint32_t *req, uint16_t req_len_bytes,
                        uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    if (req_len_bytes != MEMR_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t addr         = req[MEM_OFF_ADDR / 4];
    uint16_t length_words = (uint16_t)req[MEM_OFF_NWORDS / 4];

    if (length_words < MEMR_MIN_WORDS || length_words > MEMR_MAX_WORDS)
        return STATUS_ERROR_INVALID_PARAM;

    if (WORDS_TO_BYTES(length_words) > resp_max_bytes)
        return STATUS_ERROR_INVALID_PARAM;

    if (!is_word_aligned(addr))
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, WORDS_TO_BYTES(length_words)))
        return STATUS_ERROR_INVALID_PARAM;

    const volatile uint32_t *src = (const volatile uint32_t *)addr;
    for (uint16_t i = 0; i < length_words; i++){
        resp[i] = src[i];
    }

    *resp_len_bytes = WORDS_TO_BYTES(length_words);
    return STATUS_OK;
}

static uint8_t mem_write(const uint32_t *req, uint16_t req_len_bytes, uint32_t *resp,
                         uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    if (req_len_bytes < MEMW_OFF_DATA) return STATUS_ERROR_LENGTH;

    uint32_t addr         = req[MEM_OFF_ADDR / 4];
    uint16_t length_words = req[MEM_OFF_NWORDS / 4];

    if (length_words < MEMW_MIN_WORDS || length_words > MEMW_MAX_WORDS)
        return STATUS_ERROR_INVALID_PARAM;

    if (req_len_bytes != (MEMW_OFF_DATA + WORDS_TO_BYTES(length_words)))
        return STATUS_ERROR_LENGTH;

    if (!is_word_aligned(addr))
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, WORDS_TO_BYTES(length_words)))
        return STATUS_ERROR_INVALID_PARAM;

    if(mcu_reset_region(addr, WORDS_TO_BYTES(length_words)))
        return STATUS_ERROR_INVALID_PARAM;

    // data empieza en el byte 6 (little-endian)
    const uint32_t *src = &req[MEMW_OFF_DATA / 4];
    volatile uint32_t *dst = (volatile uint32_t *)addr;
    
    for (uint16_t i = 0; i < length_words; i++) {
        dst[i] = (src[i + 1] << MEMW_LEFT_SHIFT) | (src[i] >> MEMW_RIGHT_SHIFT);
    }

    return STATUS_OK;
}

static uint8_t led_command(const uint32_t *req, uint16_t req_len_bytes,
                           uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    const uint8_t *d = (const uint8_t *)req;    

    if (d[LED_OFF_OP] == LED_OP_SET) {
        if (req_len_bytes != LED_LENGTH_SET) return STATUS_ERROR_LENGTH;
        led_write(d[LED_OFF_VALUE]);
        return STATUS_OK;
    }
    else if(d[LED_OFF_OP] == LED_OP_GET) {
        if (req_len_bytes != LED_LENGTH_GET) return STATUS_ERROR_LENGTH;
        resp[0] = led_get_mask();
        *resp_len_bytes = 1;
        return STATUS_OK;
    }
    else {
        return STATUS_ERROR_INVALID_PARAM;
    }
}

static uint8_t res_read(const uint32_t *req, uint16_t req_len_bytes,
                           uint32_t *resp, uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{

    if(res_try_lock(ID_RES_READ) == 0){
         for(int i = 0; i < N; i++){
             read_word(resp + i, i);
         }
        *resp_len_bytes = WORDS_TO_BYTES(N);
        res_unlock(ID_RES_READ);
         return STATUS_OK;
    } else
        return STATUS_PENDING;
}    

typedef uint8_t (*cmd_fn)(const uint32_t *req, uint16_t req_len_bytes,  uint32_t *resp,
                          uint16_t *resp_len_bytes, uint16_t resp_max_bytes);

static const cmd_fn handlers[N_OP] = {
    [OP_ADC]  = adc_acquisition,
    [OP_DMA]  = dma_transfer,
    [OP_MEM_READ] = mem_read,
    [OP_MEM_WRITE] = mem_write,
    [OP_LED]  = led_command,
    [OP_RES_READ] = res_read,
};

uint8_t cmd_execute(uint8_t op, const uint32_t *req, uint16_t req_len_bytes,  uint32_t *resp,
                    uint16_t *resp_len_bytes, uint16_t resp_max_bytes)
{
    *resp_len_bytes = 0;

    if (op >= N_OP || handlers[op] == NULL)
        return STATUS_ERROR_UNKNOWN_OPCODE;

    return handlers[op](req, req_len_bytes, resp, resp_len_bytes, resp_max_bytes);
}
