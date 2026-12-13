#include "shared_res.h"

static uint32_t arr[N];

static int owner = -1;   // -1 = libre 

int res_try_lock(int id) {
    if (owner == -1) { 
        owner = id; 
        return 0; 
    }
    return (owner == id) ? 0 : -1;
}

int res_unlock(int id) {
    if (owner != id) return -1;
    owner = -1;
    return 0;
}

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
