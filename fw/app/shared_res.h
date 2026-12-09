#pragma once
#include <stdint.h>
#define N 8

int res_try_lock(int id);
int res_unlock(int id);
void write_word(uint32_t word, uint8_t idx);
void read_word(uint32_t* word, uint8_t idx);
