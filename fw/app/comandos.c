#include "comandos.h"
#include "protocolo.h"
#include "adc.h"
#include "dma.h"
#include "led.h"

uint8_t adc_acquisition()
{
    if (req_data_len() != ADC_LENGTH) return STATUS_ERROR_LENGTH;

    const uint8_t *d     = req_data();
    uint32_t clk_divider = read_le32(d + ADC_OFF_CLK_DIVIDER);
    uint16_t n           = read_le16(d + ADC_OFF_NUM_SAMPLES);

    if (n < 1 || n > MAX_SAMPLES)  return STATUS_ERROR_INVALID_PARAM;

    adc_init(clk_divider);
    adc_read((uint32_t *)resp_data(), n);
    resp_set_len(n*4);
    return STATUS_OK;
}

static uint8_t in_region(uint32_t addr, uint32_t size, uint32_t start, uint32_t rsize)
{
    return addr >= start && addr <= start+rsize && size <= rsize &&
           addr + size <= start + rsize;
}

static uint8_t mcu_reset_region(uint32_t addr, uint32_t size)
{
    if(addr <= 0x40014 && addr+size >= 0x40014)
        return 1; 
}

static uint8_t valid_addr(uint32_t addr, uint32_t size)
{
    return in_region(addr, size, ADDR_START_INST,     ADDR_SIZE_INST)
        || in_region(addr, size, ADDR_START_DATA,     ADDR_SIZE_DATA)
        || in_region(addr, size, ADDR_START_REG_FILE, ADDR_SIZE_REG_FILE);
}

uint8_t dma_transfer()
{
    if (req_data_len() != DMA_LENGTH) return STATUS_ERROR_LENGTH;

    const uint8_t *d    = req_data();
    uint32_t src_addr   = read_le32(d + DMA_OFF_SRC);
    uint32_t dst_addr   = read_le32(d + DMA_OFF_DST);
    uint32_t size_words = read_le32(d + DMA_OFF_SIZE_WORDS);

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

uint8_t mem_read()
{
    if (req_data_len() != MEMR_LENGTH) return STATUS_ERROR_LENGTH;

    const uint8_t *d      = req_data();
    uint32_t addr         = read_le32(d + MEM_OFF_ADDR);
    uint16_t length_words = read_le16(d + MEM_OFF_NWORDS);

    if(length_words < MEM_MIN_WORDS || length_words > MEM_MAX_WORDS) 
        return STATUS_ERROR_INVALID_PARAM;
    
    if (addr & 0x3)
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, length_words<<2))
        return STATUS_ERROR_INVALID_PARAM;

    const volatile uint32_t *src = (const volatile uint32_t *)addr;
    uint32_t *out = (uint32_t *)resp_data();
    for (uint16_t i = 0; i < length_words; i++){
//        if((src + i)==REG_MCU_RESET) return STATUS_ERROR_INVALID_PARAM;
        out[i] = src[i];
    }

    resp_set_len(length_words << 2);
    return STATUS_OK;
}

uint8_t mem_write()
{
    if (req_data_len() < MEMW_OFF_DATA) return STATUS_ERROR_LENGTH;   /* new guard */

    const uint8_t *d = req_data();
    uint32_t addr    = read_le32(d + MEM_OFF_ADDR);
    uint16_t n       = read_le16(d + MEM_OFF_NWORDS);

    if (n < MEM_MIN_WORDS || n > MEM_MAX_WORDS) return STATUS_ERROR_INVALID_PARAM;
    if (req_data_len() != MEMW_LENGTH(n))     return STATUS_ERROR_LENGTH;

    if (addr & 0x3)
        return STATUS_ERROR_INVALID_PARAM;

    if(!valid_addr(addr, n<<2))
        return STATUS_ERROR_INVALID_PARAM;

   // if(mcu_reset_region(addr, n<<2))
     //   return STATUS_ERROR_INVALID_PARAM;
 /*   print_hex(rx->payload[0], 2);
    print_hex(rx->payload[1], 2);
    print_hex(rx->payload[2], 2);
    print_hex(rx->payload[3], 2);
    print_hex(rx->payload[4], 2);
    print_hex(addr, 8);*/

    for(uint16_t i = 0; i<n; i++){
        if(addr + i*4 == 0x40014)
            return STATUS_ERROR_INVALID_PARAM;
        else
            *((volatile uint32_t*)addr + i) = read_le32(d + MEMW_OFF_DATA + i*4);
    }

    return STATUS_OK;
}

uint8_t led_command()
{
    const uint8_t *d = req_data();

    if (d[LED_OFF_OP] == LED_OP_SET) {
        if (req_data_len() != LED_LENGTH_SET) return STATUS_ERROR_LENGTH;
        led_write(d[LED_OFF_VALUE]);
        return STATUS_OK;
    }
    else if(d[LED_OFF_OP] == LED_OP_GET){
        if (req_data_len() != LED_LENGTH_GET) return STATUS_ERROR_LENGTH;
        resp_data()[0] = (uint8_t)(led_get_mask() & 0xFF);
        resp_set_len(1);
        return STATUS_OK;
    }
    else
        return STATUS_ERROR_INVALID_PARAM;
}

