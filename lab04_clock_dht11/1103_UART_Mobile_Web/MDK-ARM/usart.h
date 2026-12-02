#ifndef __USART_H
#define __USART_H
#include "stm32f4xx_hal.h"

#define QUEUE_LEN 128
typedef struct
{
    uint8_t buf[QUEUE_LEN];
    uint16_t wr;
    uint16_t rd;
}RxQueue_t;

extern RxQueue_t rx_q;
extern uint8_t ack_cnt; //应答计数 0~255回绕

void App_RxIRQ(uint8_t ch);
void App_UartTask(void);
#endif
