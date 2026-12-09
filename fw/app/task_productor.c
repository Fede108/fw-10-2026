#include "shared_res.h"

static uint32_t word = 1;
static int idx = 0;

void prod_task()
{
    if(res_try_lock(1) == 0){
        write_word(word, idx);
        idx = (idx + 1) % N;
        if(idx == 0){
            res_unlock(1);
            word++;
        }
    }
}
