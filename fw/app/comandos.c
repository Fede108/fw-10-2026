#include "comandos.h"
#include "adc.h"
#include "dma.h"
#include "led.h"
#include "shared_res.h"
#include <stddef.h>

#define REG_MCU_RESET 0x40014u

typedef uint8_t (*cmd_fn)(const uint8_t *req, uint16_t req_len,  uint32_t *resp,
                            uint16_t *resp_len, uint16_t resp_max_bytes);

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

static uint8_t adc_acquisition(const uint8_t *d, uint16_t req_len,
                               uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{
    if (req_len != ADC_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t clk_divider = read_le32(d + ADC_OFF_CLK_DIVIDER);
    uint16_t n           = read_le16(d + ADC_OFF_NUM_SAMPLES);

    *resp_len = 0;
    if (n < 1 || n > ADC_MAX_SAMPLES)  return STATUS_ERROR_INVALID_PARAM;
    if (n * 4 > resp_max)    return STATUS_ERROR_INVALID_PARAM;

    adc_init(clk_divider);
    adc_read(resp, n);
    *resp_len = n*4;
    return STATUS_OK;
}

static uint8_t in_region(uint32_t addr, uint32_t size, uint32_t start, uint32_t rsize)
{
    return addr >= start && addr <= start+rsize && size <= rsize &&
           addr + size <= start + rsize;
}

static uint8_t mcu_reset_region(uint32_t addr, uint32_t size)
{
    if(addr <= REG_MCU_RESET && addr+size > REG_MCU_RESET)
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

static uint8_t dma_transfer(const uint8_t *d, uint16_t req_len, uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{
    if (req_len != DMA_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t src_addr   = read_le32(d + DMA_OFF_SRC);
    uint32_t dst_addr   = read_le32(d + DMA_OFF_DST);
    uint32_t size_words = read_le32(d + DMA_OFF_SIZE_WORDS);

    *resp_len = 0;

    if (src_addr & 0x3 || dst_addr & 0x3)
        return STATUS_ERROR_INVALID_PARAM;

    if (size_words == 0 || size_words > (0xFFFFFFFFu >> 2))
        return STATUS_ERROR_INVALID_PARAM;

    uint32_t bytes = size_words << 2;
    if (!valid_addr(src_addr, bytes) || !valid_addr(dst_addr, bytes))
        return STATUS_ERROR_INVALID_PARAM;
 
   // if(mcu_reset_region(dst_addr, bytes))
     //   return STATUS_ERROR_INVALID_PARAM;
   
    dma_copy((uint32_t *)src_addr, (uint32_t *)dst_addr, size_words);
    
    return STATUS_OK;
}

static uint8_t mem_read(const uint8_t *d, uint16_t req_len,
                        uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{
    if (req_len != MEMR_LENGTH) return STATUS_ERROR_LENGTH;

    uint32_t addr         = read_le32(d + MEM_OFF_ADDR);
    uint16_t length_words = read_le16(d + MEM_OFF_NWORDS);

    *resp_len = 0;

    if (length_words < MEMR_MIN_WORDS || length_words > MEMR_MAX_WORDS)
        return STATUS_ERROR_INVALID_PARAM;
    
    if (length_words * 4 > resp_max)
        return STATUS_ERROR_INVALID_PARAM;
    
    if (addr & 0x3)
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, length_words<<2))
        return STATUS_ERROR_INVALID_PARAM;

    const volatile uint32_t *src = (const volatile uint32_t *)addr;
    for (uint16_t i = 0; i < length_words; i++){
//        if((src + i)==REG_MCU_RESET) return STATUS_ERROR_INVALID_PARAM;
        resp[i] = src[i];
    }

    *resp_len = length_words << 2;
    return STATUS_OK;
}

static uint8_t mem_write(const uint8_t *d, uint16_t req_len, uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{
    if (req_len < MEMW_OFF_DATA) return STATUS_ERROR_LENGTH;  

    uint32_t addr = read_le32(d + MEM_OFF_ADDR);
    uint16_t n    = read_le16(d + MEM_OFF_NWORDS);

    if (n < MEMW_MIN_WORDS || n > MEMW_MAX_WORDS) 
        return STATUS_ERROR_INVALID_PARAM;

    if (req_len != (MEMW_OFF_DATA + n*4))    
        return STATUS_ERROR_LENGTH;

    if (addr & 0x3)
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, n<<2))
        return STATUS_ERROR_INVALID_PARAM;

    if(mcu_reset_region(addr, n<<2))
        return STATUS_ERROR_INVALID_PARAM;

    for(uint16_t i = 0; i<n; i++)
        *((volatile uint32_t*)addr + i) = read_le32(d + MEMW_OFF_DATA + i*4);

    *resp_len = 0;
    return STATUS_OK;
}

static uint8_t led_command(const uint8_t *d, uint16_t req_len,
                           uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{

    if (d[LED_OFF_OP] == LED_OP_SET) {
        if (req_len != LED_LENGTH_SET) return STATUS_ERROR_LENGTH;
        led_write(d[LED_OFF_VALUE]);
        *resp_len = 0;
        return STATUS_OK;
    }
    else if(d[LED_OFF_OP] == LED_OP_GET) {
        if (req_len != LED_LENGTH_GET) return STATUS_ERROR_LENGTH;
        resp[0] = led_get_mask();
        *resp_len = 1;
        return STATUS_OK;
    }
    else {
        *resp_len = 0;
        return STATUS_ERROR_INVALID_PARAM;
    }
}

static uint8_t res_read(const uint8_t *d, uint16_t req_len,
                           uint32_t *resp, uint16_t *resp_len, uint16_t resp_max)
{
    if(res_try_lock(ID_RES_READ) == 0){
        for(int i = 0; i < N; i++){
            read_word(resp + i, i);
        }
        *resp_len = N*4;
        res_unlock(ID_RES_READ);
        return STATUS_OK;
    } else
        return STATUS_PENDING;
    
}

static const cmd_fn handlers[N_OP] = {
    [OP_ADC]  = adc_acquisition,
    [OP_DMA]  = dma_transfer,
    [OP_MEM_READ] = mem_read,
    [OP_MEM_WRITE] = mem_write,
    [OP_LED]  = led_command,
    [OP_RES_READ] = res_read,
};

uint8_t cmd_execute(uint8_t op, const uint8_t *req, uint16_t req_len,  uint32_t *resp, 
                        uint16_t *resp_len, uint16_t resp_max_bytes)
{
    if (op >= N_OP || handlers[op] == NULL)
        return STATUS_ERROR_UNKNOWN_OPCODE;

    return handlers[op](req, req_len, resp, resp_len, resp_max_bytes);
}

