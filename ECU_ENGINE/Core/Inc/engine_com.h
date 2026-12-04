#ifndef INC_ENGINE_COM_H_
#define INC_ENGINE_COM_H_

#include <stdint.h>

/* 1u: Tự test Loopback trên 1 board STM32 (chưa cần nối dây S32)
 * 0u: Chạy chế độ Normal nối CAN thật với S32K144 Master */
#define ENGINE_SELFTEST         0u

void EngineCom_Init(void);
void EngineCom_MainFunction(void);

#endif /* INC_ENGINE_COM_H_ */
