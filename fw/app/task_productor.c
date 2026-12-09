#include "shared_res.h"

static uint32_t word = 1;
static int idx = 0;

void prod_task()
{
    write_word(word, idx);
    idx = (idx + 1) % N;
    word++;
}
