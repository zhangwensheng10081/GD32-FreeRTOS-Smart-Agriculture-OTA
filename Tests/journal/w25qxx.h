#ifndef TEST_W25QXX_H
#define TEST_W25QXX_H
#include <stdint.h>
void W25Qxx_Read(uint8_t *data,uint32_t addr,uint32_t len);
int W25Qxx_IsReady(void);
#endif
