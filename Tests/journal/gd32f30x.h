#pragma once
#include <stdint.h>
#define FWDGT_PSC_DIV256 6
#define SUCCESS 1
static inline int fwdgt_config(unsigned x,unsigned y){return 1;}
static inline void fwdgt_counter_reload(void){}
static inline void fwdgt_enable(void){}
static inline void NVIC_SystemReset(void){}
