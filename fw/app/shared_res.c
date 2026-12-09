#include "shared_res.h"

static uint32_t arr[N];

void write_word(uint32_t word, uint8_t idx)
{
    if(idx >= N) return;
    arr[idx] = word;
}

void read_word(uint32_t* word, uint8_t idx)
{
    if(idx >= N) return;
    *word = arr[idx];
}
